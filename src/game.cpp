#include "game.h"
#include "playa.h"
#include "circuito.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *EVENT_NAMES[EV_COUNT] = { "", "¡SE FUE LA LUZ!", "¡CAFÉ DERRAMADO!", "¡AIRE ACONDICIONADO AL MÁXIMO!", "¡HORA DEL CAFÉ!", "¡GRAVEDAD DE LUNES!" };
const char *EVENT_SUBS[EV_COUNT] = { "", "Juega a oscuras", "El piso resbala", "El viento empuja todo", "Todos van más rápido", "El balón flota" };
static const float EVENT_LEN[EV_COUNT] = { 0, 11, 12, 11, 12, 12 };
static const float CD_BASE[SK_COUNT] = { 7.5f, 9.0f, 11.0f };

static float Frand( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }

float Game::CdMax( int skill ) const { return CD_BASE[skill] * ( cfg.rules == RULES_CHAOS ? 0.5f : 1.0f ); }
float Game::SpeedMul() const { return event == EV_CAFFEINE ? 1.3f : 1.0f; }

const char *Game::StageLabel() const
{
	if ( stage == 1 ) return "DESEMPATE 2 VS 2";
	if ( stage == 2 ) return "MUERTE SÚBITA · GOL DE ORO";
	return "";
}

void Game::SetBanner( const char *text, float t, int team )
{
	snprintf( banner, sizeof( banner ), "%s", text );
	bannerT = t;
	bannerTeam = team;
}

void Game::Start( const MatchConfig &c )
{
	cfg = c;
	if ( c.sport == SPORT_FLAG ) cfg.arena = ARENA_PLAYA_ID;   // Bandera siempre en el mapa grande de la playa
	if ( c.sport == SPORT_RACE ) cfg.arena = ARENA_CIRCUITO_ID; // Carrera siempre en el circuito urbano
	score[0] = score[1] = 0;
	clock = c.minutes * 60.0f;
	stage = 0;
	winner = -1;
	time = 0;
	target = Target();
	static const float BALL_RADIUS[SPORT_COUNT] = { 0.33f, 0.22f, 0.24f, 0.3f, 0.22f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f };
	ballR = BALL_RADIUS[c.sport];
	holder = -1;
	stealCd = 0;
	serving = false;
	cart = Cart();
	event = EV_NONE;
	nextEvent = Frand( 22, 38 );
	human = c.demo ? -1 : c.humanTeam * PLAYERS_PER_TEAM;
	human2 = -1;
	charge2 = 0;
	if ( !c.demo && c.human2Team >= 0 ) human2 = c.human2Team * PLAYERS_PER_TEAM + ( c.human2Team == c.humanTeam ? 1 : 0 );
	for ( int s = 0; s < PLAYER_COUNT; s++ ) { netHuman[s] = -1; netCharge[s] = 0; }
	if ( c.online )
	{
		// connection k plays player k: red 0, blue 3, red 1, blue 4...
		human = human2 = -1;
		for ( int s = 0; s < PLAYER_COUNT; s++ )
			if ( c.netChar[s] >= 0 ) netHuman[s] = s;
	}
	m_pendingKickoff = -1;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		p[i] = Player();
		p[i].team = i < PLAYERS_PER_TEAM ? TEAM_RED : TEAM_BLUE;
		p[i].human = i == human || i == human2 || ( c.online && netHuman[i] == i );
		// 1 vs 1 without bots: everybody else stays on the bench
		if ( c.noBots && !c.demo && human2 >= 0 && !p[i].human ) { p[i].active = false; p[i].benched = true; p[i].pos = Vec3( 0, -50, 0 ); }
	}
	Kickoff( Frand( 0, 1 ) < 0.5f ? TEAM_RED : TEAM_BLUE );
	phase = PH_COUNTDOWN;
	phaseTimer = c.demo ? 0.5f : 3.0f;
	SetBanner( "", 0 );
}

void Game::Kickoff( int receivingTeam )
{
	for ( int i = 0; i < PLAYER_COUNT; i++ ) if ( !p[i].benched && !p[i].active ) p[i].active = true;
	static const Vec3 spots[PLAYERS_PER_TEAM] = { Vec3( -2.5f, 0, 0 ), Vec3( -7.0f, 0, -3.5f ), Vec3( -7.0f, 0, 3.5f ) };
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		Vec3 s = spots[i % PLAYERS_PER_TEAM];
		float side = pl.team == TEAM_RED ? 1.0f : -1.0f;
		pl.home = Vec3( s.x * side, 0, s.z * side );
		if ( !pl.active ) continue;
		pl.pos = pl.home;
		if ( i % PLAYERS_PER_TEAM == 0 && pl.team == receivingTeam ) pl.pos.x = -1.1f * side;
		pl.vel = Vec3();
		pl.heading = pl.team == TEAM_RED ? 0.0f : 3.14159265f;
		pl.kickCooldown = 0.4f;
		pl.fallen = false;
		pl.stab = MAX_STAB;
		pl.boostT = pl.turboT = pl.magnetT = 0;
	}
	ball = Ball();
	ball.pos = Vec3( 0, ballR, 0 );
	charge = 0;
	specialFrom = -1;
	passFrom = -1;
	holder = -1;
	shooter = -1;
	if ( HeldSport() )
	{
		int h = receivingTeam * PLAYERS_PER_TEAM;
		holder = p[h].active ? h : h + 1;
		holdT = 0;
	}
	if ( Volley() ) PlaceVolley( receivingTeam );
	ModeKickoff( receivingTeam );
}

void Game::MovePlayer( Player &pl, Vec3 wish, bool turbo, float dt )
{
	static const float BOT_SPEED[DIFF_COUNT] = { 5.0f, 5.6f, 6.1f };
	float maxSpeed = pl.human ? ( turbo ? 8.6f : 6.2f ) : BOT_SPEED[cfg.difficulty];
	if ( pl.boostT > 0 ) maxSpeed *= 1.25f;
	if ( pl.turboT > 0 ) maxSpeed *= 1.45f;
	maxSpeed *= SpeedMul();
	if ( pl.Stunned() )
	{
		// congelado, atrapado en la red o volando: no se controla
		pl.vel *= Clampf( 1.0f - 6.0f * dt, 0, 1 );
		return;
	}
	if ( pl.spinT > 0 )
	{
		// pisó la cáscara: gira sin control y sigue resbalando
		pl.heading = WrapAngle( pl.heading + 13.0f * dt );
		pl.vel *= Clampf( 1.0f - 0.6f * dt, 0, 1 );
		return;
	}
	if ( pl.slowT > 0 ) maxSpeed *= 0.5f;
	if ( BigMap() && Playa::InWater( pl.pos ) ) maxSpeed *= 0.6f;
	float wl = Len2D( wish );
	if ( wl > 1.0f ) wish = wish * ( 1.0f / wl );
	Vec3 target = wish * maxSpeed;
	float accel = wl > 0.05f ? 7.0f : 3.5f;          // office chairs glide a little when you let go
	if ( cfg.sport == SPORT_HOCKEY ) accel *= 0.6f;  // ice
	if ( event == EV_COFFEE ) accel *= 0.35f;        // spilled coffee
	float k = Clampf( accel * dt, 0, 1 );
	pl.vel.x += ( target.x - pl.vel.x ) * k;
	pl.vel.z += ( target.z - pl.vel.z ) * k;
	float sp = Len2D( pl.vel );
	if ( sp > 0.4f )
	{
		float want = atan2f( pl.vel.z, pl.vel.x );
		float d = WrapAngle( want - pl.heading );
		pl.heading = WrapAngle( pl.heading + Clampf( d, -9.0f * dt, 9.0f * dt ) );
	}
}

void Game::Touch( int idx )
{
	Player &pl = p[idx];
	// steal: a rival had the ball under control (kept it a while and touched it just now)
	if ( ball.lastTouch >= 0 && ball.lastTouch != idx && p[ball.lastTouch].team != pl.team &&
		 time - ball.lastTouchTime < 0.6f && ball.lastTouchTime - ball.ownerSince > 0.8f )
		pl.st.steals++;
	if ( ball.lastTouch != idx ) ball.ownerSince = time;
	if ( passFrom >= 0 && passFrom != idx && p[passFrom].team == pl.team && time - passAt < 3.5f )
	{
		p[passFrom].st.passes++;
		passFrom = -1;
	}
	else if ( passFrom >= 0 && passFrom != idx )
		passFrom = -1;
	ball.lastTouch = idx;
	ball.lastTouchTime = time;
}

bool Game::TryKick( Player &pl, float power, float lift, Vec3 dir, GameEvents &ev )
{
	if ( pl.kickCooldown > 0 || pl.fallen ) return false;
	Vec3 d = ball.pos - pl.pos;
	d.y = 0;
	if ( Len2D( d ) > CHAIR_R + ballR + 0.65f || ball.pos.y > 1.3f ) return false;
	dir.y = 0;
	dir = Norm( dir );
	if ( cfg.sport == SPORT_HOCKEY ) { power *= 1.1f; lift = 0; }
	ball.vel = dir * power + Vec3( 0, lift, 0 ) + pl.vel * 0.3f;
	pl.kickCooldown = 0.35f;
	int idx = (int)( &pl - p );
	Touch( idx );
	ev.kicked = true;
	ev.kicker = idx;
	return true;
}

bool Game::TryPass( Player &pl, Vec3 dir, GameEvents &ev )
{
	int idx = (int)( &pl - p );
	Vec3 d = ball.pos - pl.pos;
	d.y = 0;
	if ( pl.kickCooldown > 0 || pl.fallen || Len2D( d ) > CHAIR_R + ballR + 0.7f || ball.pos.y > 1.3f ) return false;
	if ( Len2D( dir ) < 0.2f ) dir = Vec3( cosf( pl.heading ), 0, sinf( pl.heading ) );
	dir = Norm( dir );
	int best = -1;
	float bestScore = -1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		if ( i == idx || !p[i].active || p[i].team != pl.team || p[i].fallen ) continue;
		Vec3 to = p[i].pos - pl.pos;
		to.y = 0;
		float s = Dot( Norm( to ), dir ) * 2.0f - Len2D( to ) * 0.05f;
		if ( s > bestScore ) { bestScore = s; best = i; }
	}
	if ( best < 0 ) return false;
	Vec3 aim = p[best].pos + p[best].vel * 0.4f - ball.pos;
	aim.y = 0;
	float speed = Clampf( Len2D( aim ) * 1.5f + 6.0f, 9.0f, 17.0f );
	ball.vel = Norm( aim ) * speed + Vec3( 0, cfg.sport == SPORT_HOCKEY ? 0.0f : 1.0f, 0 );
	pl.kickCooldown = 0.35f;
	Touch( idx );
	passFrom = idx;
	passAt = time;
	ev.kicked = true;
	ev.kicker = idx;
	return true;
}

void Game::Boost( Player &pl )
{
	if ( pl.fallen || pl.boostT > 0 || pl.boostCd > 0 ) return;
	pl.boostT = 5.0f;
	pl.boostCd = 10.0f * ( cfg.rules == RULES_CHAOS ? 0.5f : 1.0f );
}

void Game::Hit( int idx, float dmg, Vec3 dir, float force, int by, GameEvents &ev )
{
	Player &q = p[idx];
	if ( q.fallen || q.hitCd > 0 || !q.active || q.airT > 0 || q.blastT > 0 ) return;
	if ( q.frozenT > 0 ) dmg *= 2.0f;   // congelado: se rompe fácil
	q.stab = q.stab - dmg < 0 ? 0 : q.stab - dmg;
	q.sinceHit = 0;
	q.hitCd = 0.35f;
	q.lastHitBy = by;
	q.vel += Norm( dir ) * force * 0.5f;
	if ( q.stab <= 0 )
	{
		q.fallen = true;
		q.fallTimer = 1.55f;
		q.fallSpin = atan2f( dir.z, dir.x );
		q.vel += Norm( dir ) * force * 0.3f;
		ev.knocked = idx;
		ev.knockedBy = by;
		if ( by >= 0 && p[by].team != q.team ) p[by].st.knocks++;
	}
}

void Game::UseSkill( int idx, int skill, GameEvents &ev )
{
	Player &pl = p[idx];
	if ( pl.fallen || pl.cd[skill] > 0 || phase != PH_PLAYING ) return;
	pl.cd[skill] = CdMax( skill );
	ev.skillUser = idx;
	ev.skill = skill;
	if ( skill == SK_TURBO ) pl.turboT = 3.2f;
	else if ( skill == SK_MAGNET ) pl.magnetT = 3.8f;
	else
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			Player &q = p[i];
			if ( i == idx || !q.active || q.fallen || q.team == pl.team ) continue;
			Vec3 d = q.pos - pl.pos;
			d.y = 0;
			float l = Len2D( d );
			if ( l < 6.2f ) Hit( i, 100, l > 0.01f ? d : Vec3( 1, 0, 0 ), 11.5f, idx, ev );
		}
}

void Game::UpdateBot( int idx, float dt, GameEvents &ev )
{
	static const float AIM_SPREAD[DIFF_COUNT] = { 2.4f, 1.6f, 0.9f };
	Player &pl = p[idx];
	float side = pl.team == TEAM_RED ? 1.0f : -1.0f;
	Vec3 goal( side * ( FIELD_HALF_X + 0.5f ), 0, 0 );
	Vec3 ownGoal( -side * FIELD_HALF_X, 0, 0 );
	if ( cfg.sport == SPORT_BOWLING )
	{
		int rival = 1 - pl.team, n = 0;
		Vec3 c;
		for ( int k = 0; k < PINS; k++ ) if ( !pins[rival][k].down ) { c += pins[rival][k].pos; n++; }
		goal = n ? c * ( 1.0f / n ) : PinSpot( rival, 0 );
		ownGoal = PinSpot( pl.team, 0 );
		// the ball went past the bins (between them and the wall): first bring it back to the lane
		float pinsX = PinSpot( rival, 0 ).x;
		if ( side * ball.pos.x > side * pinsX + 1.9f ) goal = Vec3( pinsX - side * 7.0f, 0, 0 );
	}
	float rate = cfg.rules == RULES_CHAOS ? 2.0f : 1.0f;

	if ( phase == PH_PLAYING )
	{
		if ( pl.cd[SK_TURBO] <= 0 && Frand( 0, 1 ) < 0.004f * rate ) UseSkill( idx, SK_TURBO, ev );
		if ( pl.cd[SK_CHAOS] <= 0 && Frand( 0, 1 ) < 0.006f * rate )
			for ( int i = 0; i < PLAYER_COUNT; i++ )
				if ( p[i].active && p[i].team != pl.team && !p[i].fallen && Len2D( p[i].pos - pl.pos ) < 4.5f ) { UseSkill( idx, SK_CHAOS, ev ); break; }
		if ( pl.boostCd <= 0 && Frand( 0, 1 ) < 0.003f * rate ) Boost( pl );
	}
	if ( Volley() ) { UpdateVolleyBot( idx, dt, ev ); return; }
	if ( Dodge() || NoBall() ) { ModeBot( idx, dt, ev ); return; }
	if ( HeldSport() ) { UpdateHeldBot( idx, dt, ev ); return; }

	int closest = -1;
	float best = 1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
		if ( p[i].team == pl.team && p[i].active && !p[i].fallen )
		{
			float dd = Len2D( p[i].pos - ball.pos );
			if ( dd < best ) { best = dd; closest = i; }
		}

	Vec3 wish;
	if ( closest == idx )
	{
		Vec3 toGoal = Norm( goal - ball.pos );
		bool ice = cfg.sport == SPORT_HOCKEY;
		Vec3 behind = ball.pos - toGoal * ( CHAIR_R + ballR + ( ice ? 0.9f : 0.25f ) );
		Vec3 toBehind = behind - pl.pos;
		toBehind.y = 0;
		Vec3 toBall = ball.pos - pl.pos;
		toBall.y = 0;
		float aligned = Dot( Norm( toBall ), toGoal );
		// ball against the boards: there is no room to get behind it, just go and hit it out
		bool wallBall = fabsf( ball.pos.x ) > FIELD_HALF_X - 1.0f || fabsf( ball.pos.z ) > FIELD_HALF_Z - 0.9f;
		if ( wallBall && Len2D( toBall ) < 3.0f ) wish = Norm( toBall );
		else if ( Len2D( toBehind ) > 0.7f && aligned < 0.6f )
		{
			Vec3 sideStep( -toGoal.z, 0, toGoal.x );
			if ( Dot( sideStep, pl.pos - ball.pos ) < 0 ) sideStep = sideStep * -1.0f;
			// on the wrong side of the puck: go around it wide and slow, never through it
			bool wrongSide = Dot( pl.pos - ball.pos, toGoal ) > 0;
			float sideW = ice ? ( wrongSide ? 1.6f : 1.0f ) : 0.6f;
			wish = Norm( Norm( toBehind ) + sideStep * sideW );
			if ( ice && Len2D( toBall ) < 2.5f ) wish = wish * 0.6f;
		}
		else
			wish = Norm( toBall );
		if ( phase == PH_PLAYING && pl.cd[SK_MAGNET] <= 0 && Len2D( toBall ) < 2.5f && Frand( 0, 1 ) < 0.01f * rate ) UseSkill( idx, SK_MAGNET, ev );

		float distGoal = Len2D( goal - ball.pos );
		if ( Len2D( toBall ) < CHAIR_R + ballR + 0.55f && pl.kickCooldown <= 0 )
		{
			bool blocked = false;
			for ( int i = 0; i < PLAYER_COUNT; i++ )
				if ( p[i].active && p[i].team != pl.team && Len2D( p[i].pos - pl.pos ) < 2.2f && Dot( Norm( p[i].pos - pl.pos ), toGoal ) > 0.5f ) blocked = true;
			if ( blocked && distGoal > 7 && Frand( 0, 1 ) < 0.5f && TryPass( pl, toGoal, ev ) )
				pl.kickCooldown += Frand( 0.2f, 0.5f );
			else if ( aligned > 0.55f || ( wallBall && aligned > -0.4f ) )
			{
				float spread = AIM_SPREAD[cfg.difficulty] * ( cfg.sport == SPORT_BOWLING ? 0.6f : 1.0f );
				Vec3 aim = goal + Vec3( 0, 0, Frand( -spread, spread ) ) - ball.pos;
				float power = distGoal < 9.0f ? Frand( 13.0f, 17.0f ) : Frand( 9.0f, 13.0f );
				float lift = distGoal > 12.0f ? Frand( 1.0f, 4.0f ) : Frand( 0.0f, 1.5f );
				if ( cfg.sport == SPORT_BOWLING ) { power = Clampf( 10.0f + distGoal * 0.6f, 12.0f, 17.0f ); lift = 0; }
				if ( TryKick( pl, power, lift, aim, ev ) )
					pl.kickCooldown += Frand( 0.1f, cfg.difficulty == DIFF_EASY ? 0.8f : 0.5f );
			}
		}
	}
	else if ( cfg.sport == SPORT_BOWLING )
	{
		// bowling: the others wait calmly, one in front of our bins, one in the middle of the lane
		int role = idx % PLAYERS_PER_TEAM;
		Vec3 spot = role == 1 ? Vec3( -side * 7.8f, 0, Clampf( ball.pos.z * 0.6f, -3.5f, 3.5f ) ) : Vec3( side * 1.5f, 0, ( role == 2 ? 4.0f : -4.0f ) );
		Vec3 to = spot - pl.pos;
		to.y = 0;
		wish = Len2D( to ) > 0.5f ? Norm( to ) * Clampf( Len2D( to ) * 0.4f, 0.25f, 0.9f ) : Vec3();
	}
	else
	{
		int role = idx % PLAYERS_PER_TEAM;
		Vec3 spot = pl.home;
		spot.x += ball.pos.x * 0.55f;
		spot.z += ball.pos.z * 0.35f;
		if ( role != 0 )
		{
			Vec3 guard = LerpV( ownGoal, ball.pos, 0.35f );
			spot = LerpV( spot, guard, 0.5f );
		}
		spot.x = Clampf( spot.x, -FIELD_HALF_X + 1.0f, FIELD_HALF_X - 1.0f );
		spot.z = Clampf( spot.z, -FIELD_HALF_Z + 1.0f, FIELD_HALF_Z - 1.0f );
		Vec3 to = spot - pl.pos;
		to.y = 0;
		wish = Len2D( to ) > 0.4f ? Norm( to ) * Clampf( Len2D( to ) * 0.5f, 0.3f, 1.0f ) : Vec3();
	}
	MovePlayer( pl, wish, false, dt );
}

// the boards are walls for the ball too: it never leaves the court (only into the net of the goal)
void Game::ContainBall()
{
	if ( NoBall() ) return;
	if ( holder >= 0 && !Volley() ) return;
	Ball &b = ball;
	float r = ballR;
	if ( Volley() )
	{
		// volleyball: a ball that goes past the boards drops right there, still counted as out
		float ex = FIELD_HALF_X + 0.05f, ez = FIELD_HALF_Z + 0.05f;
		if ( fabsf( b.pos.z ) > ez ) { b.pos.z = b.pos.z > 0 ? ez : -ez; b.vel.z = 0; b.vel.x *= 0.3f; }
		if ( fabsf( b.pos.x ) > ex ) { b.pos.x = b.pos.x > 0 ? ex : -ex; b.vel.x = 0; b.vel.z *= 0.3f; }
		return;
	}
	float lz = FIELD_HALF_Z - r;
	if ( fabsf( b.pos.z ) > lz ) { b.pos.z = b.pos.z > 0 ? lz : -lz; b.vel.z = -b.vel.z * 0.6f; }
	float lx = FIELD_HALF_X - r;
	bool mouth = GoalSport() && fabsf( b.pos.z ) < GOAL_HALF_W - r * 0.5f;
	if ( mouth ) lx = FIELD_HALF_X + GOAL_DEPTH - r;
	if ( fabsf( b.pos.x ) > lx ) { b.pos.x = b.pos.x > 0 ? lx : -lx; b.vel.x = -b.vel.x * 0.6f; }
	if ( GoalSport() && fabsf( b.pos.x ) > FIELD_HALF_X )
	{
		float gz = GOAL_HALF_W - r;
		if ( fabsf( b.pos.z ) > gz ) { b.pos.z = b.pos.z > 0 ? gz : -gz; b.vel.z = -b.vel.z * 0.5f; }
	}
}

// R1 imán: atrae la pelota (o al rival en los modos sin pelota) con fuerza durante unos segundos
void Game::Magnet( float dt )
{
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		if ( pl.magnetT <= 0 || pl.fallen || !pl.active || pl.Stunned() ) continue;
		Vec3 fwd( cosf( pl.heading ), 0, sinf( pl.heading ) );
		if ( NoBall() )
		{
			// no ball: nearby rivals are dragged towards you (to bump them, or to keep the thief close)
			for ( int j = 0; j < PLAYER_COUNT; j++ )
			{
				Player &q = p[j];
				if ( !q.active || q.team == pl.team || q.fallen || q.airT > 0 || q.blastT > 0 ) continue;
				Vec3 d = pl.pos - q.pos;
				d.y = 0;
				float l = Len2D( d );
				if ( l < 7.5f && l > 1.4f ) q.vel += d * ( 1.0f / l ) * ( 9.0f * dt );
			}
			continue;
		}
		if ( HeldSport() && holder >= 0 && p[holder].team != pl.team && Len2D( p[holder].pos - pl.pos ) < 3.2f && stealCd <= 0 )
		{
			holder = i;   // the magnet pulls the ball out of the rival's hands
			holdT = 0;
			stealCd = 0.8f;
			pl.st.steals++;
			continue;
		}
		if ( holder >= 0 || ( Dodge() && dodgeLive ) ) continue;
		Vec3 front = pl.pos + fwd * ( CHAIR_R + ballR + 0.08f );
		Vec3 d = front - ball.pos;
		d.y = 0;
		float l = Len2D( d );
		float reach = Volley() ? 4.5f : 6.5f;
		if ( l < reach && ball.pos.y < ( Volley() ? 3.5f : 1.4f ) )
		{
			float k = Volley() ? 3.0f : 9.0f;
			ball.vel.x += ( pl.vel.x + d.x * k - ball.vel.x ) * Clampf( 6.0f * dt, 0, 1 );
			ball.vel.z += ( pl.vel.z + d.z * k - ball.vel.z ) * Clampf( 6.0f * dt, 0, 1 );
			if ( !Volley() && l < 1.2f && ball.lastTouch != i ) Touch( i );
			break;
		}
	}
}

void Game::Physics( float dt, GameEvents &ev )
{
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		if ( !pl.active ) continue;
		pl.kickCooldown -= dt;
		pl.hitCd -= dt;
		pl.boostT -= dt; pl.boostCd -= dt; pl.turboT -= dt; pl.magnetT -= dt;
		for ( int s = 0; s < SK_COUNT; s++ ) pl.cd[s] -= dt;
		pl.sinceHit += dt;
		if ( pl.fallen )
		{
			pl.fallTimer -= dt;
			pl.vel *= Clampf( 1.0f - 3.0f * dt, 0, 1 );
			if ( pl.fallTimer <= 0 ) { pl.fallen = false; pl.stab = MAX_STAB; pl.hitCd = 0.6f; }
		}
		else if ( pl.sinceHit >= 5 && pl.stab < MAX_STAB )
			pl.stab = Clampf( pl.stab + 26 * dt, 0, MAX_STAB );
		if ( event == EV_WIND ) pl.vel += wind * ( 0.25f * dt );
		if ( BigMap() )
		{
			if ( pl.airT > 0 || pl.blastT > 0 ) continue;   // volando: lo mueven las trampas
			pl.pos += pl.vel * dt;
			if ( Playa::InWater( pl.pos ) ) pl.vel *= Clampf( 1.0f - 1.2f * dt, 0, 1 );
			Playa::Collide( pl.pos, pl.vel, CHAIR_R );
			for ( const TrapObj &o : traps )
				if ( o.active && o.type == TR_BARRICADA )
					Playa::CollideBox( pl.pos, pl.vel, CHAIR_R, o.pos.x, o.pos.z, o.heading, 1.45f, 0.45f );
			continue;
		}
		pl.pos += pl.vel * dt;
		if ( RaceMap() ) { Circuito::Collide( pl.pos, pl.vel, CHAIR_R ); continue; }
		// the boards hold the chairs inside the court; only the goal mouth lets you into the net
		float lz = FIELD_HALF_Z - CHAIR_R + 0.04f;
		float lx = FIELD_HALF_X - CHAIR_R + 0.04f;
		if ( GoalSport() && fabsf( pl.pos.z ) < GOAL_HALF_W - CHAIR_R * 0.6f ) lx = FIELD_HALF_X + GOAL_DEPTH - CHAIR_R;
		if ( pl.pos.x < -lx ) { pl.pos.x = -lx; pl.vel.x *= -0.3f; }
		if ( pl.pos.x > lx ) { pl.pos.x = lx; pl.vel.x *= -0.3f; }
		if ( pl.pos.z < -lz ) { pl.pos.z = -lz; pl.vel.z *= -0.3f; }
		if ( pl.pos.z > lz ) { pl.pos.z = lz; pl.vel.z *= -0.3f; }
		if ( fabsf( pl.pos.x ) > FIELD_HALF_X - CHAIR_R + 0.1f ) { float gz = GOAL_HALF_W - CHAIR_R * 0.6f; pl.pos.z = Clampf( pl.pos.z, -gz, gz ); }   // inside the net
		if ( Volley() || Dodge() )
		{
			if ( pl.team == TEAM_RED && pl.pos.x > -0.75f ) { pl.pos.x = -0.75f; pl.vel.x = 0; }
			if ( pl.team == TEAM_BLUE && pl.pos.x < 0.75f ) { pl.pos.x = 0.75f; pl.vel.x = 0; }
		}
	}
	for ( int i = 0; i < PLAYER_COUNT; i++ )
		for ( int j = i + 1; j < PLAYER_COUNT; j++ )
		{
			if ( !p[i].active || !p[j].active ) continue;
			if ( p[i].airT > 0 || p[j].airT > 0 || p[i].blastT > 0 || p[j].blastT > 0 ) continue;
			Vec3 d = p[j].pos - p[i].pos;
			d.y = 0;
			float l = Len2D( d ), minD = CHAIR_R * 2;
			if ( l < minD && l > 1e-4f )
			{
				Vec3 n = d * ( 1.0f / l );
				float push = ( minD - l ) * 0.5f;
				p[i].pos -= n * push;
				p[j].pos += n * push;
				float vi = Dot( p[i].vel, n ), vj = -Dot( p[j].vel, n );
				float rel = Dot( p[j].vel - p[i].vel, n );
				if ( rel < 0 ) { p[i].vel += n * ( rel * 0.6f ); p[j].vel -= n * ( rel * 0.6f ); }
				if ( p[i].team != p[j].team && phase == PH_PLAYING && holder >= 0 && ( holder == i || holder == j ) && stealCd <= 0 && fabsf( rel ) > 1.5f && Frand( 0, 1 ) < 0.25f )
				{
					int thief = holder == i ? j : i;
					holder = thief;
					holdT = 0;
					stealCd = 0.85f;
					p[thief].st.steals++;
					ev.steal = true;
					ev.stealer = thief;
				}
				if ( p[i].team != p[j].team && phase == PH_PLAYING )
				{
					float mi = p[i].turboT > 0 ? 1.6f : 1.0f, mj = p[j].turboT > 0 ? 1.6f : 1.0f;
					if ( vi > 3.0f ) Hit( j, ( vi - 3.0f ) * 22.0f * mi, n, vi, i, ev );
					if ( vj > 3.0f ) Hit( i, ( vj - 3.0f ) * 22.0f * mj, n * -1.0f, vj, j, ev );
				}
			}
		}

	Magnet( dt );
	if ( Volley() ) { VolleyPhysics( dt, ev ); return; }
	if ( Dodge() || NoBall() ) { ModePhysics( dt, ev ); return; }
	if ( HeldSport() ) { HeldPhysics( dt, ev ); if ( holder >= 0 ) return; }
	prevBallY = ball.pos.y;
	Ball &b = ball;
	bool puck = cfg.sport == SPORT_HOCKEY;
	float baseG = cfg.sport == SPORT_BASKETBALL ? 16.5f : cfg.sport == SPORT_HANDBALL ? 14.0f : 18.0f;
	float gravity = puck ? 0.0f : ( event == EV_MONDAY ? baseG * 0.36f : baseG );
	b.vel.y -= gravity * dt;
	if ( event == EV_WIND ) b.vel += wind * dt;
	b.pos += b.vel * dt;
	if ( b.pos.y < ballR || puck )
	{
		if ( !puck && b.vel.y < -2.0f ) ev.bounced = true;
		b.pos.y = ballR;
		float rest = cfg.sport == SPORT_BASKETBALL ? 0.72f : 0.55f;
		b.vel.y = ( !puck && b.vel.y < -1.0f ) ? -b.vel.y * rest : 0.0f;
		float fr = puck ? 0.22f : ( event == EV_COFFEE ? 0.35f : 0.75f );
		float f = Clampf( 1.0f - fr * dt, 0, 1 );
		b.vel.x *= f; b.vel.z *= f;
	}
	else
	{
		float f = Clampf( 1.0f - 0.08f * dt, 0, 1 );
		b.vel.x *= f; b.vel.z *= f;
	}

	if ( b.pos.z > FIELD_HALF_Z - ballR ) { b.pos.z = FIELD_HALF_Z - ballR; b.vel.z = -fabsf( b.vel.z ) * 0.7f; ev.bounced = true; }
	if ( b.pos.z < -FIELD_HALF_Z + ballR ) { b.pos.z = -FIELD_HALF_Z + ballR; b.vel.z = fabsf( b.vel.z ) * 0.7f; ev.bounced = true; }

	for ( int s = -1; s <= 1; s += 2 )
	{
		float endX = s * FIELD_HALF_X;
		bool past = s > 0 ? b.pos.x > endX - ballR : b.pos.x < endX + ballR;
		if ( !past ) continue;
		bool insideGoal = GoalSport() && s * b.pos.x > FIELD_HALF_X + 0.05f;   // already behind the line: the net holds it
		bool inMouth = insideGoal || ( GoalSport() && fabsf( b.pos.z ) < GOAL_HALF_W - ballR && b.pos.y < GOAL_H - ballR );
		if ( !inMouth )
		{
			if ( !GoalSport() || fabsf( b.pos.x ) < FIELD_HALF_X + 0.1f )
			{
				b.pos.x = endX - s * ballR;
				b.vel.x = -s * fabsf( b.vel.x ) * 0.7f;
				ev.bounced = true;
			}
		}
		else
		{
			float back = s * ( FIELD_HALF_X + GOAL_DEPTH - ballR );
			if ( s * b.pos.x > s * back ) { b.pos.x = back; b.vel.x *= -0.15f; b.vel.z *= 0.5f; }
			if ( fabsf( b.pos.z ) > GOAL_HALF_W - ballR ) { b.pos.z = ( b.pos.z > 0 ? 1 : -1 ) * ( GOAL_HALF_W - ballR ); b.vel.z *= -0.2f; }
			if ( b.pos.y > GOAL_H - ballR ) { b.pos.y = GOAL_H - ballR; b.vel.y = -fabsf( b.vel.y ) * 0.2f; }
			if ( s * b.pos.x > FIELD_HALF_X + ballR && phase == PH_PLAYING )
			{
				int scorer = s > 0 ? TEAM_RED : TEAM_BLUE;
				int who = ball.lastTouch;
				Score( scorer, 1, who, ev, who >= 0 && p[who].team != scorer );
			}
		}
	}
	if ( cfg.sport == SPORT_BASKETBALL ) BasketPhysics( dt, ev );
	if ( cfg.sport == SPORT_BOWLING ) PinPhysics( dt, ev );
	if ( HeldSport() ) return;   // nobody kicks a ball that is carried by hand

	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		if ( !pl.active ) continue;
		Vec3 d = b.pos - pl.pos;
		d.y = 0;
		float l = Len2D( d ), minD = CHAIR_R + ballR;
		if ( l < minD && l > 1e-4f && b.pos.y < 1.1f )
		{
			Vec3 n = d * ( 1.0f / l );
			b.pos += n * ( minD - l );
			float rel = Dot( pl.vel - b.vel, n );
			if ( rel > 0 )
			{
				Vec3 ownDir( pl.team == TEAM_RED ? -1.0f : 1.0f, 0, 0 );
				float towardOwn = Dot( n, ownDir );
				if ( !pl.human && towardOwn > 0.25f )
				{
					// deflect to the side, much softer
					Vec3 side( 0, 0, n.z >= 0 ? 1.0f : -1.0f );
					b.vel.x *= 0.3f;
					b.vel += side * ( rel * 0.5f );
				}
				else b.vel += n * ( rel * 1.25f );
			}
			if ( ball.lastTouch != i || time - ball.lastTouchTime > 0.5f ) Touch( i );
		}
	}

	float sp = Len2D( b.vel );
	if ( sp > 0.05f )
	{
		b.rotAxis = Norm( Vec3( b.vel.z, 0, -b.vel.x ) );
		b.rotAngle += sp / ballR * dt;
	}
}

void Game::EndMatch( GameEvents &ev )
{
	phase = PH_END;
	winner = score[0] > score[1] ? TEAM_RED : score[1] > score[0] ? TEAM_BLUE : -1;
	ev.ended = true;
	ev.whistle = true;
}

void Game::Clock( float dt, GameEvents &ev )
{
	if ( cfg.demo || cfg.rules == RULES_POINTS || stage == 2 || phase != PH_PLAYING ) return;
	clock -= dt;
	if ( clock > 0 ) return;
	clock = 0;
	if ( score[0] != score[1] ) { EndMatch( ev ); return; }
	stage++;
	ev.whistle = true;
	if ( stage == 1 )
	{
		// tiebreak: one bot of each team leaves, never a real player
		clock = 60;
		for ( int t = 0; t < 2; t++ )
			for ( int k = PLAYERS_PER_TEAM - 1; k >= 0; k-- )
			{
				int i = t * PLAYERS_PER_TEAM + k;
				if ( !p[i].human && p[i].active ) { p[i].active = false; p[i].benched = true; p[i].pos = Vec3( 0, -50, 0 ); break; }
			}
		SetBanner( "¡EMPATE! DESEMPATE 2 VS 2 (1 MIN)", 2.4f );
	}
	else
		SetBanner( "¡EMPATE! MUERTE SÚBITA · GOL DE ORO", 2.4f );
	Kickoff( Frand( 0, 1 ) < 0.5f ? TEAM_RED : TEAM_BLUE );
	phase = PH_COUNTDOWN;
	phaseTimer = 2.0f;
}

void Game::Events( float dt, GameEvents &ev )
{
	if ( !cfg.events || phase != PH_PLAYING ) return;
	if ( event != EV_NONE )
	{
		eventT -= dt;
		if ( eventT <= 0 ) event = EV_NONE;
		return;
	}
	nextEvent -= dt * ( cfg.rules == RULES_CHAOS ? 1.8f : 1.0f );
	if ( nextEvent > 0 ) return;
	event = 1 + rand() % ( EV_COUNT - 1 );
	eventT = EVENT_LEN[event];
	nextEvent = Frand( 30, 50 );
	float a = Frand( 0, 6.283f );
	wind = Vec3( cosf( a ), 0, sinf( a ) ) * 3.5f;
	ev.eventStarted = event;
	SetBanner( EVENT_NAMES[event], 2.2f );
}

GameEvents Game::Update( const PadInput &in, float dt, float camYawForInput, const PadInput *in2 )
{
	GameEvents ev;
	time += dt;
	if ( bannerT > 0 ) bannerT -= dt;
	if ( phase == PH_END ) return ev;

	if ( phase == PH_COUNTDOWN )
	{
		phaseTimer -= dt;
		for ( int i = 0; i < PLAYER_COUNT; i++ ) p[i].vel *= 0.85f;
		if ( phaseTimer <= 0 ) { phase = PH_PLAYING; ev.whistle = true; }
		return ev;
	}
	if ( phase == PH_GOAL )
	{
		phaseTimer -= dt;
		if ( phaseTimer <= 0 )
		{
			bool reached = cfg.rules == RULES_POINTS && ( score[0] >= Target() || score[1] >= Target() );
			if ( !cfg.demo && ( stage == 2 || reached ) ) { EndMatch( ev ); return ev; }
			if ( cfg.demo && ( score[0] >= 9 || score[1] >= 9 ) ) score[0] = score[1] = 0;
			Kickoff( m_pendingKickoff );
			m_pendingKickoff = -1;
			phase = PH_COUNTDOWN;
			phaseTimer = 0.9f;
			return ev;
		}
	}

	if ( cfg.online && m_netIn )
	{
		// every connection uses the same code as the local player: swap who "the human" is for a moment
		int h1 = human, t1 = cfg.humanTeam;
		float c1 = charge;
		for ( int s = 0; s < PLAYER_COUNT; s++ )
		{
			if ( netHuman[s] < 0 ) continue;
			human = netHuman[s]; charge = netCharge[s]; cfg.humanTeam = p[human].team;
			HumanControl( m_netIn[s], dt, m_netYaw[s], ev );
			netHuman[s] = human; netCharge[s] = charge;
		}
		human = h1; charge = c1; cfg.humanTeam = t1;
	}
	else HumanControl( in, dt, camYawForInput, ev );
	if ( human2 >= 0 && in2 )
	{
		// the second controller uses the same code: swap who "the human" is for a moment
		int h1 = human, t1 = cfg.humanTeam;
		float c1 = charge;
		human = human2; charge = charge2; cfg.humanTeam = cfg.human2Team;
		HumanControl( *in2, dt, camYaw2 < 1e8f ? camYaw2 : camYawForInput, ev );
		human2 = human; charge2 = charge;
		human = h1; charge = c1; cfg.humanTeam = t1;
	}
	for ( int i = 0; i < PLAYER_COUNT; i++ )
		if ( !p[i].human && p[i].active && !p[i].fallen ) UpdateBot( i, dt, ev );

	Physics( dt, ev );
	ContainBall();
	CartPhysics( dt, ev );
	Clock( dt, ev );
	Events( dt, ev );
	return ev;
}

GameEvents Game::UpdateNet( const PadInput *ins, const float *yaws, float dt )
{
	m_netIn = ins;
	m_netYaw = yaws;
	PadInput none;
	GameEvents ev = Update( none, dt, 0 );
	m_netIn = nullptr;
	m_netYaw = nullptr;
	return ev;
}

void Game::NetLeave( int slot )
{
	// whoever left is replaced by a bot
	if ( slot < 0 || slot >= PLAYER_COUNT || netHuman[slot] < 0 ) return;
	p[netHuman[slot]].human = false;
	netHuman[slot] = -1;
	netCharge[slot] = 0;
}

void Game::HumanControl( const PadInput &in, float dt, float camYawForInput, GameEvents &ev )
{
	if ( human >= 0 && in.switchPlayer )
	{
		int base = cfg.humanTeam * PLAYERS_PER_TEAM, best = human;
		float bd = 1e9f;
		for ( int i = base; i < base + PLAYERS_PER_TEAM; i++ )
		{
			if ( p[i].human || !p[i].active ) continue;
			float d = Len2D( p[i].pos - ball.pos );
			if ( d < bd ) { bd = d; best = i; }
		}
		p[human].human = false;
		human = best;
		p[human].human = true;
	}

	if ( human >= 0 )
	{
		Player &me = p[human];
		Vec3 fwd( -sinf( camYawForInput ), 0, -cosf( camYawForInput ) );
		Vec3 right( -fwd.z, 0, fwd.x );
		Vec3 wish = right * in.lx + fwd * ( -in.ly );
		if ( BigMap() )
		{
			if ( in.left ) CycleTrap( human, -1 );
			if ( in.right ) CycleTrap( human, 1 );
			if ( me.netT > 0 )
			{
				// sacudir el stick para soltarse de la red
				float shake = fabsf( in.lx - me.wigX ) + fabsf( in.ly - me.wigY );
				me.netT -= shake * 0.22f;
			}
			me.wigX = in.lx; me.wigY = in.ly;
		}
		if ( !me.fallen && me.Stunned() ) { MovePlayer( me, Vec3(), false, dt ); charge = 0; }
		else if ( !me.fallen )
		{
			MovePlayer( me, wish, false, dt );
			Vec3 dir = Len2D( wish ) > 0.2f ? wish : Vec3( cosf( me.heading ), 0, sinf( me.heading ) );
			if ( in.kickHeld ) charge = Clampf( charge + dt * 1.25f, 0, 1 );
			bool release = !in.kickHeld && charge > 0;
			float shotCharge = charge;
			if ( release ) charge = 0;
			if ( Dodge() || NoBall() ) ModeHuman( release, shotCharge, in.pass, in.lob, wish, ev );
			else if ( Volley() )
			{
				if ( release ) VolleyHit( human, true, ev, 2.2f );
				if ( in.pass || in.lob ) VolleyHit( human, false, ev, 2.2f );
				// automatic bump so the ball does not fall right next to you
				Vec3 d = ball.pos - me.pos;
				d.y = 0;
				if ( !serving && Len2D( d ) < 1.2f && ball.pos.y < 1.1f && ball.vel.y < 0 && ball.pos.x * ( me.team == TEAM_RED ? -1.0f : 1.0f ) > 0 )
					VolleyHit( human, false, ev, 1.2f );
			}
			else if ( HeldSport() )
			{
				if ( release )
				{
					if ( holder == human ) ShootHeld( human, shotCharge, wish, ev );
					else Slap( human, ev );
				}
				if ( in.pass ) { if ( holder == human ) PassHeld( human, wish, false, ev ); else Slap( human, ev ); }
				if ( in.lob && holder == human ) PassHeld( human, wish, true, ev );
			}
			else
			{
				if ( release )
				{
					bool special = shotCharge >= 0.98f;
					float power = special ? 25.0f : 9.0f + shotCharge * 13.0f;
					if ( TryKick( me, power, special ? 1.5f : 0.6f + shotCharge * 2.0f, dir, ev ) && special )
					{
						me.st.specials++;
						specialFrom = human;
						specialAt = time;
						ev.special = true;
					}
				}
				if ( in.lob ) TryKick( me, 10.0f, 8.0f, dir, ev );
				if ( in.pass ) TryPass( me, wish, ev );
			}
			if ( in.boost ) Boost( me );
			for ( int s = 0; s < SK_COUNT; s++ ) if ( in.skill[s] ) UseSkill( human, s, ev );
		}
		else charge = 0;
	}
}
