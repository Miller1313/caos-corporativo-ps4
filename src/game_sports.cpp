// Basketball, handball (ball in the hand), volleyball (net, serve, 3 touches) and the runaway cart.
#include "game.h"
#include <stdlib.h>

static float Fr( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }
static const float BASKET_G = 16.5f, HAND_G = 14.0f, VOLLEY_G = 14.5f;

int Game::Target() const
{
	switch ( cfg.sport )
	{
	case SPORT_BASKETBALL: return 15;
	case SPORT_VOLLEYBALL: return 11;
	case SPORT_HANDBALL: return 7;
	case SPORT_DODGEBALL: return 9;
	case SPORT_RACE: return 12;
	case SPORT_FLAG: return 3;
	case SPORT_BOWLING: return 15;
	case SPORT_ROYALE: return 3;
	default: return 5;
	}
}

void Game::Score( int team, int pts, int scorer, GameEvents &ev, bool own )
{
	score[team] += pts;
	ev.goal = true;
	ev.goalTeam = team;
	ev.scorer = scorer;
	ev.points = pts;
	ev.ownGoal = own;
	if ( scorer >= 0 && !own && p[scorer].team == team )
	{
		p[scorer].st.goals++;
		if ( specialFrom == scorer && time - specialAt < 2.5f ) p[scorer].st.specialGoals++;
	}
	m_pendingKickoff = Volley() ? team : 1 - team;   // volleyball: who scores serves
	phase = PH_GOAL;
	phaseTimer = Volley() ? 1.8f : cfg.sport == SPORT_BASKETBALL ? 1.7f : 2.6f;
	holder = -1;
	serving = false;
}

// ---------------------------------------------------------------- ball in the hand
bool Game::ShootHeld( int idx, float charge, Vec3 dir, GameEvents &ev )
{
	if ( holder != idx ) return false;
	Player &pl = p[idx];
	float side = pl.team == TEAM_RED ? 1.0f : -1.0f;
	bool special = charge >= 0.98f;
	static const float SKILL[DIFF_COUNT] = { 0.8f, 1.0f, 1.2f };
	float skill = pl.human ? 1.0f : 1.25f / SKILL[cfg.difficulty];
	holder = -1;
	stealCd = 0.5f;
	shooter = idx;
	shotFrom = pl.pos;
	if ( ball.pos.y < 1.6f ) ball.pos.y = 1.6f;
	if ( cfg.sport == SPORT_BASKETBALL )
	{
		Vec3 hoop( side * HOOP_X, RIM_Y + 0.32f, 0 );
		float hx = hoop.x - ball.pos.x, hz = hoop.z - ball.pos.z, d = sqrtf( hx * hx + hz * hz );
		float ft = Clampf( 0.72f + d * 0.032f, 0.75f, 1.38f );
		float spread = special ? 0.0f : ( d > 15 ? 0.6f : d > 9 ? 0.34f : 0.2f ) * skill * ( 1.0f - charge * 0.5f );
		ball.vel = Vec3( ( hx + Fr( -0.5f, 0.5f ) * spread ) / ft, ( hoop.y - ball.pos.y ) / ft + 0.5f * BASKET_G * ft,
						 ( hz + Fr( -0.5f, 0.5f ) * spread ) / ft );
	}
	else
	{
		float gx = side * ( FIELD_HALF_X + 0.6f );
		float lateral = Len2D( dir ) > 0.2f ? Norm( dir ).z : 0.0f;
		float gz = special ? ( Fr( 0, 1 ) < 0.5f ? -1.6f : 1.6f ) : Clampf( lateral * 1.8f + Fr( -0.8f, 0.8f ) * skill, -1.8f, 1.8f );
		float m = 1.0f + 0.3f * charge;
		float dx = gx - ball.pos.x, dz = gz - ball.pos.z, d = sqrtf( dx * dx + dz * dz );
		float ft = Clampf( d / ( 19.0f * m ), 0.2f, 0.95f );
		float ty = special ? 1.35f : Fr( 0.5f, 1.4f );
		ball.vel = Vec3( dx / ft, ( ty - ball.pos.y ) / ft + 0.5f * HAND_G * ft, dz / ft );
	}
	if ( special ) { pl.st.specials++; specialFrom = idx; specialAt = time; ev.special = true; }
	ev.kicked = true;
	ev.kicker = idx;
	return true;
}

bool Game::PassHeld( int idx, Vec3 dir, bool high, GameEvents &ev )
{
	if ( holder != idx ) return false;
	Player &pl = p[idx];
	if ( Len2D( dir ) < 0.2f ) dir = Vec3( cosf( pl.heading ), 0, sinf( pl.heading ) );
	dir = Norm( dir );
	int best = -1;
	float bestScore = -1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		if ( i == idx || !p[i].active || p[i].team != pl.team || p[i].fallen ) continue;
		Vec3 to = p[i].pos - pl.pos;
		to.y = 0;
		float sc = Dot( Norm( to ), dir ) * 2.0f - Len2D( to ) * 0.05f;
		if ( sc > bestScore ) { bestScore = sc; best = i; }
	}
	if ( best < 0 ) return false;
	Vec3 aim = p[best].pos + p[best].vel * 0.45f;
	float g = cfg.sport == SPORT_BASKETBALL ? BASKET_G : cfg.sport == SPORT_DODGEBALL ? 9.0f : HAND_G;
	float dx = aim.x - ball.pos.x, dz = aim.z - ball.pos.z, d = sqrtf( dx * dx + dz * dz );
	float ft = Clampf( d / 16.0f, 0.35f, 0.9f ) * ( high ? 1.6f : 1.0f );
	ball.vel = Vec3( dx / ft, ( 1.3f - ball.pos.y ) / ft + 0.5f * g * ft, dz / ft );
	holder = -1;
	stealCd = 0;
	passFrom = idx;
	passAt = time;
	pl.kickCooldown = 0.5f;
	ev.kicked = true;
	ev.kicker = idx;
	return true;
}

bool Game::Slap( int idx, GameEvents &ev )
{
	Player &pl = p[idx];
	if ( holder < 0 || p[holder].team == pl.team || stealCd > 0 || pl.fallen ) return false;
	if ( Len2D( p[holder].pos - pl.pos ) > 2.05f ) return false;
	holder = idx;
	holdT = 0;
	stealCd = 0.85f;
	pl.st.steals++;
	ball.lastTouch = idx;
	ball.lastTouchTime = time;
	ev.steal = true;
	ev.stealer = idx;
	return true;
}

void Game::HeldPhysics( float dt, GameEvents &ev )
{
	stealCd -= dt;
	if ( holder >= 0 && ( !p[holder].active || p[holder].fallen ) )
	{
		holder = -1;
		ball.vel = Vec3( Fr( -2, 2 ), 3.5f, Fr( -2, 2 ) );
		stealCd = 0.3f;
	}
	if ( holder >= 0 )
	{
		Player &h = p[holder];
		holdT += dt;
		Vec3 f( cosf( h.heading ), 0, sinf( h.heading ) ), r( -f.z, 0, f.x );
		if ( cfg.sport == SPORT_BASKETBALL )
		{
			float bounce = fabsf( sinf( holdT * ( 7.0f + Len2D( h.vel ) * 1.2f ) ) );
			ball.pos = h.pos + f * 0.62f + r * 0.36f + Vec3( 0, 0.22f + bounce * 0.95f, 0 );
		}
		else ball.pos = h.pos + f * 0.5f + r * 0.45f + Vec3( 0, 1.45f + sinf( time * 6 ) * 0.04f, 0 );
		ball.vel = h.vel;
		ball.lastTouch = holder;
		ball.lastTouchTime = time;
		return;
	}
	// handball goalkeepers catch shots that come close
	if ( cfg.sport == SPORT_HANDBALL && phase == PH_PLAYING )
		for ( int t = 0; t < 2; t++ )
		{
			int k = t * PLAYERS_PER_TEAM + 2;
			if ( !p[k].active || p[k].fallen || p[k].human || ( ball.lastTouch >= 0 && p[ball.lastTouch].team == t ) ) continue;
			Vec3 d = ball.pos - p[k].pos;
			d.y = 0;
			static const float SAVE[DIFF_COUNT] = { 0.25f, 0.4f, 0.55f };
			if ( Len2D( d ) < 1.5f && ball.pos.y < 2.0f && Fr( 0, 1 ) < SAVE[cfg.difficulty] ) { Touch( k ); holder = k; holdT = 0; shooter = -1; return; }
		}
	// loose ball: whoever reaches it grabs it
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		if ( !pl.active || pl.fallen ) continue;
		if ( i == passFrom && time - passAt < 0.5f ) continue;
		if ( i == shooter && stealCd > 0 ) continue;
		Vec3 d = ball.pos - pl.pos;
		d.y = 0;
		if ( Len2D( d ) < 1.1f && ball.pos.y < 1.95f && stealCd <= 0 && ball.vel.y <= 1.8f )
		{
			Touch( i );
			holder = i;
			holdT = 0;
			shooter = -1;
			break;
		}
	}
	(void)ev;
}

void Game::BasketPhysics( float dt, GameEvents &ev )
{
	(void)dt;
	for ( int s = -1; s <= 1; s += 2 )
	{
		float bx = s * BOARD_X;
		// backboard
		if ( fabsf( ball.pos.z ) < 0.9f && ball.pos.y > RIM_Y - 0.15f && ball.pos.y < RIM_Y + 1.05f && s * ball.pos.x > s * bx - ballR && s * ball.vel.x > 0 && s * ball.pos.x < s * bx + 0.3f )
		{
			ball.pos.x = bx - s * ballR;
			ball.vel.x *= -0.6f;
		}
		// rim
		Vec3 c( s * HOOP_X, RIM_Y, 0 );
		Vec3 rel = ball.pos - c;
		float hd = sqrtf( rel.x * rel.x + rel.z * rel.z );
		if ( hd > 1e-4f && fabsf( hd - RIM_R ) < ballR && fabsf( rel.y ) < ballR )
		{
			Vec3 ring = c + Vec3( rel.x / hd * RIM_R, 0, rel.z / hd * RIM_R );
			Vec3 n = Norm( ball.pos - ring );
			float vn = Dot( ball.vel, n );
			if ( vn < 0 ) ball.vel -= n * ( 1.6f * vn );
		}
		// basket: the ball goes down through the rim
		if ( prevBallY > RIM_Y && ball.pos.y <= RIM_Y && hd < RIM_R - ballR * 0.4f && ball.vel.y < 0 && phase == PH_PLAYING )
		{
			int team = s > 0 ? TEAM_RED : TEAM_BLUE;
			bool triple = shooter >= 0 && p[shooter].team == team && Len2D( shotFrom - Vec3( c.x, 0, 0 ) ) > 6.75f;
			int scorer = ball.lastTouch >= 0 && p[ball.lastTouch].team == team ? ball.lastTouch : -1;
			Score( team, triple ? 3 : 2, scorer, ev, false );
			ev.basket = true;
			ev.triple = triple;
			ball.vel.x *= 0.2f; ball.vel.z *= 0.2f;
		}
	}
}

void Game::UpdateHeldBot( int idx, float dt, GameEvents &ev )
{
	Player &pl = p[idx];
	float side = pl.team == TEAM_RED ? 1.0f : -1.0f;
	bool basket = cfg.sport == SPORT_BASKETBALL;
	Vec3 target = basket ? Vec3( side * HOOP_X, 0, 0 ) : Vec3( side * ( FIELD_HALF_X + 0.5f ), 0, 0 );
	Vec3 own( -side * FIELD_HALF_X, 0, 0 );
	int role = idx % PLAYERS_PER_TEAM;
	Vec3 wish;
	if ( holder == idx )
	{
		Vec3 spot = basket ? Vec3( side * ( HOOP_X - ( role == 2 ? 7.5f : 3.8f ) ), 0, ( role - 1 ) * 2.5f ) : Vec3( side * ( FIELD_HALF_X - 6.5f ), 0, ( role - 1 ) * 2.0f );
		Vec3 to = spot - pl.pos;
		to.y = 0;
		wish = Len2D( to ) > 0.6f ? Norm( to ) : Vec3();
		float dist = Len2D( target - pl.pos );
		bool pressed = false;
		for ( int i = 0; i < PLAYER_COUNT; i++ )
			if ( p[i].active && p[i].team != pl.team && Len2D( p[i].pos - pl.pos ) < 1.6f ) pressed = true;
		if ( pressed && Fr( 0, 1 ) < 0.03f && PassHeld( idx, target - pl.pos, false, ev ) ) { MovePlayer( pl, wish, false, dt ); return; }
		bool shoot = basket ? ( dist < ( role == 2 ? 8.0f : 5.0f ) && ( !pressed || holdT > 2.0f ) ) || holdT > 5.5f
							: ( dist < 9.5f ) || holdT > 6.0f;
		if ( shoot && holdT > 0.6f ) ShootHeld( idx, Fr( 0.2f, 0.8f ), Vec3( 0, 0, Fr( -1, 1 ) ), ev );
	}
	else if ( holder >= 0 && p[holder].team == pl.team )
	{
		Vec3 spot = pl.home + Vec3( side * 5.0f, 0, 0 );
		spot.z += ball.pos.z * 0.3f;
		spot.x = Clampf( spot.x, -FIELD_HALF_X + 1, FIELD_HALF_X - 1 );
		Vec3 to = spot - pl.pos;
		to.y = 0;
		wish = Len2D( to ) > 0.5f ? Norm( to ) : Vec3();
	}
	else if ( !basket && role == 2 && ( holder >= 0 || ball.pos.x * side < 0 ) )
	{
		// handball goalkeeper: stays on the goal line and follows the ball
		Vec3 spot( -side * ( FIELD_HALF_X - 0.9f ), 0, Clampf( ball.pos.z * 0.45f, -1.7f, 1.7f ) );
		Vec3 to = spot - pl.pos;
		to.y = 0;
		wish = Len2D( to ) > 0.15f ? Norm( to ) * Clampf( Len2D( to ) * 1.5f, 0.2f, 1.0f ) : Vec3();
		if ( holder >= 0 && Len2D( p[holder].pos - pl.pos ) < 2.0f && Fr( 0, 1 ) < 0.02f ) Slap( idx, ev );
	}
	else
	{
		// defend or chase the loose ball
		Vec3 aim = holder >= 0 ? p[holder].pos : ball.pos;
		int closest = -1;
		float best = 1e9f;
		for ( int i = 0; i < PLAYER_COUNT; i++ )
			if ( p[i].team == pl.team && p[i].active && !p[i].fallen )
			{
				float d = Len2D( p[i].pos - aim );
				if ( d < best ) { best = d; closest = i; }
			}
		if ( closest == idx )
		{
			Vec3 to = aim - pl.pos;
			to.y = 0;
			wish = Norm( to );
			if ( holder >= 0 && Len2D( to ) < 2.0f && Fr( 0, 1 ) < 0.02f ) Slap( idx, ev );
		}
		else
		{
			Vec3 guard = LerpV( own, aim, 0.45f ) + Vec3( 0, 0, ( role - 1 ) * 2.5f );
			Vec3 to = guard - pl.pos;
			to.y = 0;
			wish = Len2D( to ) > 0.5f ? Norm( to ) * 0.9f : Vec3();
		}
	}
	MovePlayer( pl, wish, false, dt );
}

// ---------------------------------------------------------------- volleyball
void Game::PlaceVolley( int team )
{
	static const Vec3 spots[PLAYERS_PER_TEAM] = { Vec3( -3.0f, 0, 0 ), Vec3( -9.0f, 0, -4.0f ), Vec3( -9.0f, 0, 4.0f ) };
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		float s = pl.team == TEAM_RED ? 1.0f : -1.0f;
		pl.home = spots[i % PLAYERS_PER_TEAM] * s;
		if ( !pl.active ) continue;
		pl.pos = pl.home;
		pl.vel = Vec3();
		pl.heading = pl.team == TEAM_RED ? 0.0f : 3.14159f;
	}
	serveTeam = team;
	int server = team * PLAYERS_PER_TEAM + 1;
	if ( !p[server].active ) server = team * PLAYERS_PER_TEAM;
	if ( human >= 0 && p[human].team == team ) server = human;   // you serve when your team serves
	else if ( human2 >= 0 && p[human2].team == team ) server = human2;
	float s = team == TEAM_RED ? -1.0f : 1.0f;
	p[server].pos = Vec3( s * ( FIELD_HALF_X - 0.8f ), 0, 0 );
	holder = server;
	serving = true;
	serveT = 0;
	touches[0] = touches[1] = 0;
	lastHitter = -1;
	ball.vel = Vec3();
}

Vec3 Game::PredictLanding() const
{
	Vec3 pos = ball.pos, vel = ball.vel;
	for ( int k = 0; k < 300 && pos.y > ballR; k++ )
	{
		vel.y -= VOLLEY_G / 60.0f;
		pos += vel * ( 1.0f / 60.0f );
	}
	return pos;
}

static Vec3 Ballistic( Vec3 from, Vec3 to, float apex, float g )
{
	if ( apex < from.y + 0.2f ) apex = from.y + 0.2f;
	float vy = sqrtf( 2 * g * ( apex - from.y ) );
	float tUp = vy / g;
	float down = apex - to.y;
	float tDown = sqrtf( 2 * ( down > 0.1f ? down : 0.1f ) / g );
	float T = tUp + tDown;
	return Vec3( ( to.x - from.x ) / T, vy, ( to.z - from.z ) / T );
}

bool Game::VolleyHit( int idx, bool attack, GameEvents &ev, float reach )
{
	Player &pl = p[idx];
	if ( phase != PH_PLAYING || pl.fallen ) return false;
	int T = pl.team;
	float own = T == TEAM_RED ? -1.0f : 1.0f;
	if ( serving )
	{
		if ( holder != idx ) return false;
		Vec3 to( -own * Fr( 4, 12 ), ballR, Fr( -6, 6 ) );
		ball.vel = Ballistic( ball.pos, to, 4.6f, VOLLEY_G );
		serving = false;
		holder = -1;
		touches[T] = 3;
		touches[1 - T] = 0;
		lastHitter = idx;
		Touch( idx );
		ev.kicked = true;
		ev.kicker = idx;
		return true;
	}
	Vec3 d = ball.pos - pl.pos;
	d.y = 0;
	if ( Len2D( d ) > reach || ball.pos.y > 3.4f || ball.pos.y < 0.25f ) return false;
	if ( ball.pos.x * own < -0.8f ) return false;           // ball on the other side of the net
	if ( lastHitter == idx ) return false;                  // no double touch
	if ( lastHitter < 0 || p[lastHitter].team != T ) touches[T] = 0;
	int next = touches[T] + 1;
	if ( next > 3 ) return false;
	int mate = -1;
	float best = 1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
		if ( i != idx && p[i].active && p[i].team == T && !p[i].fallen )
		{
			float dd = fabsf( p[i].pos.x );                  // the one closest to the net sets/attacks next
			if ( dd < best ) { best = dd; mate = i; }
		}
	if ( !attack && next < 3 && mate >= 0 )
	{
		Vec3 to = p[mate].pos;
		to.x = Clampf( to.x - own * 0.6f, own < 0 ? -FIELD_HALF_X : 1.5f, own < 0 ? -1.5f : FIELD_HALF_X );
		to.y = 1.4f;
		ball.vel = Ballistic( ball.pos, to, 4.3f, VOLLEY_G );
		passFrom = idx;
		passAt = time;
	}
	else
	{
		float lat = Fr( -6.5f, 6.5f );
		if ( pl.human && fabsf( pl.vel.z ) > 1 ) lat = Clampf( pl.pos.z + pl.vel.z * 1.2f, -7, 7 );
		Vec3 to( -own * Fr( 3.0f, 12.0f ), ballR, lat );
		bool spike = ball.pos.y > 1.9f && fabsf( pl.pos.x ) < 5.0f;
		ball.vel = Ballistic( ball.pos, to, spike ? NET_H + 0.7f : 4.0f, VOLLEY_G );
		if ( spike ) ball.vel = ball.vel * 1.1f;
	}
	touches[T] = next;
	lastHitter = idx;
	Touch( idx );
	ev.kicked = true;
	ev.kicker = idx;
	return true;
}

void Game::VolleyPhysics( float dt, GameEvents &ev )
{
	if ( serving && holder >= 0 )
	{
		Player &h = p[holder];
		serveT += dt;
		Vec3 f( cosf( h.heading ), 0, sinf( h.heading ) );
		ball.pos = h.pos + f * 0.7f + Vec3( 0, 1.4f + sinf( time * 6 ) * 0.04f, 0 );
		ball.vel = Vec3();
		if ( phase == PH_PLAYING && ( ( !h.human && serveT > 1.2f ) || serveT > 4.0f ) ) VolleyHit( holder, true, ev );
		return;
	}
	Ball &b = ball;
	float prevX = b.pos.x;
	b.vel.y -= ( event == EV_MONDAY ? 6.0f : VOLLEY_G ) * dt;
	if ( event == EV_WIND ) b.vel += wind * dt;
	b.pos += b.vel * dt;
	// net
	if ( ( prevX < 0 ) != ( b.pos.x < 0 ) && b.pos.y < NET_H + ballR * 0.5f && fabsf( b.pos.z ) < FIELD_HALF_Z + 0.5f )
	{
		b.pos.x = prevX < 0 ? -ballR : ballR;
		b.vel.x *= -0.35f;
	}
	// a team that crossed the net gives the other side its 3 touches back
	if ( ( prevX < 0 ) != ( b.pos.x < 0 ) ) touches[0] = touches[1] = 0;
	if ( b.pos.y <= ballR && phase == PH_PLAYING )
	{
		b.pos.y = ballR;
		bool out = fabsf( b.pos.x ) > FIELD_HALF_X || fabsf( b.pos.z ) > FIELD_HALF_Z;
		int sideTeam = b.pos.x < 0 ? TEAM_RED : TEAM_BLUE;
		int lastTeam = lastHitter >= 0 ? p[lastHitter].team : sideTeam;
		int winner = out ? 1 - lastTeam : 1 - sideTeam;
		int scorer = !out && lastHitter >= 0 && p[lastHitter].team == winner ? lastHitter : -1;
		Score( winner, 1, scorer, ev, false );
		ev.volleyPoint = true;
		ev.fault = out;
		b.vel = Vec3( b.vel.x * 0.3f, 2.0f, b.vel.z * 0.3f );
	}
	else if ( b.pos.y <= ballR )
	{
		b.pos.y = ballR;
		b.vel.y = fabsf( b.vel.y ) * 0.4f;
		b.vel.x *= 0.7f; b.vel.z *= 0.7f;
	}
	float sp = Len2D( b.vel );
	if ( sp > 0.05f ) { b.rotAxis = Norm( Vec3( b.vel.z, 0, -b.vel.x ) ); b.rotAngle += sp / ballR * dt; }
}

void Game::UpdateVolleyBot( int idx, float dt, GameEvents &ev )
{
	Player &pl = p[idx];
	float own = pl.team == TEAM_RED ? -1.0f : 1.0f;
	Vec3 wish;
	if ( serving )
	{
		Vec3 to = pl.home - pl.pos;
		to.y = 0;
		if ( holder != idx ) wish = Len2D( to ) > 0.4f ? Norm( to ) * 0.8f : Vec3();
		MovePlayer( pl, wish, false, dt );
		return;
	}
	Vec3 land = PredictLanding();
	bool comingToUs = land.x * own > -0.5f || ball.pos.x * own > 0;
	int responder = -1;
	float best = 1e9f;
	if ( comingToUs )
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			if ( !p[i].active || p[i].team != pl.team || p[i].fallen || i == lastHitter ) continue;
			if ( p[i].human ) continue;   // a bot never takes the ball from you... unless you are far
			float d = Len2D( p[i].pos - land );
			if ( d < best ) { best = d; responder = i; }
		}
	if ( human >= 0 && p[human].team == pl.team && Len2D( p[human].pos - land ) < 2.2f && lastHitter != human ) responder = human;
	if ( responder == idx )
	{
		Vec3 to = land - pl.pos - Vec3( -own * 0.3f, 0, 0 );
		to.y = 0;
		wish = Len2D( to ) > 0.25f ? Norm( to ) * Clampf( Len2D( to ), 0.3f, 1.0f ) : Vec3();
		Vec3 d = ball.pos - pl.pos;
		d.y = 0;
		if ( Len2D( d ) < 1.7f && ball.pos.y < 2.9f && ( ball.vel.y < 0 || ball.pos.y < 2.0f ) && ball.pos.x * own > -0.5f )
		{
			int T = pl.team;
			int next = ( lastHitter >= 0 && p[lastHitter].team == T ) ? touches[T] + 1 : 1;
			bool attack = next >= 3 || ( next >= 2 && fabsf( pl.pos.x ) < 4.5f && ball.pos.y > 1.6f );
			static const float MISS[DIFF_COUNT] = { 0.25f, 0.12f, 0.04f };
			if ( Fr( 0, 1 ) > MISS[cfg.difficulty] * dt * 10 ) VolleyHit( idx, attack, ev, 1.7f );
		}
	}
	else
	{
		Vec3 to = pl.home - pl.pos;
		to.y = 0;
		wish = Len2D( to ) > 0.4f ? Norm( to ) * 0.8f : Vec3();
	}
	MovePlayer( pl, wish, false, dt );
}

// ---------------------------------------------------------------- runaway office cart
void Game::CartPhysics( float dt, GameEvents &ev )
{
	Cart &c = cart;
	if ( ( !Volley() && cfg.rules != RULES_CHAOS ) || phase != PH_PLAYING || cfg.demo ) { c.active = false; return; }
	if ( !c.active )
	{
		c.spawn -= dt;
		if ( c.spawn > 0 ) return;
		c.spawn = Fr( 9.0f, 13.5f );
		c.active = true;
		float x = Fr( -11, 11 );
		if ( Volley() && fabsf( x ) < 1.5f ) x += x >= 0 ? 2 : -2;
		float sz = Fr( 0, 1 ) < 0.5f ? -1.0f : 1.0f;
		c.pos = Vec3( x, 0, -sz * ( FIELD_HALF_Z + 2.5f ) );
		c.vel = Vec3( Fr( -1, 1 ), 0, sz * 7.5f );
		SetBanner( "¡CARRITO DESBOCADO!", 1.4f );
		return;
	}
	c.pos += c.vel * dt;
	if ( fabsf( c.pos.z ) > FIELD_HALF_Z + 3.0f ) { c.active = false; return; }
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &q = p[i];
		if ( !q.active || q.fallen ) continue;
		Vec3 d = q.pos - c.pos;
		d.y = 0;
		if ( Len2D( d ) < 1.25f ) { Hit( i, 100, Len2D( d ) > 0.01f ? d : c.vel, 9.0f, -1, ev ); ev.cartHit = true; }
	}
	Vec3 db = ball.pos - c.pos;
	db.y = 0;
	if ( holder < 0 && !serving && ball.pos.y < 1.2f && Len2D( db ) < 1.1f + ballR )
	{
		Vec3 n = Norm( db );
		ball.vel = n * 8.0f + c.vel * 0.6f + Vec3( 0, 3, 0 );
	}
}
