// Party modes: Quemado (dodgeball), Carrera (race), Bandera (capture the flag), Bolos (bowling) and Silla Royale.
#include "game.h"
#include "playa.h"
#include "circuito.h"
#include <stdio.h>
#include <stdlib.h>

static float Fm( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }
static const float DODGE_G = 9.0f;
static const char *TEAM_UP[2] = { "ROJO", "AZUL" };

// ---------------------------------------------------------------- race circuit
const std::vector<Vec3> &Game::Track()
{
	static std::vector<Vec3> path;
	if ( path.empty() )
	{
		// closed Catmull-Rom through the control points of tools/pista.py, made big for the urban circuit, 24 steps each
		static const float C[][2] = { { 0, -6.2f }, { 7.5f, -6.2f }, { 11.8f, -4.8f }, { 12.2f, -1.5f }, { 9.6f, 1.0f }, { 12.0f, 3.8f }, { 10.0f, 6.2f },
									  { 6.0f, 6.2f }, { 3.2f, 2.6f }, { -0.2f, 2.6f }, { -3.0f, 6.2f }, { -9.0f, 6.2f }, { -12.2f, 4.0f }, { -12.2f, -0.5f },
									  { -9.0f, -2.2f }, { -11.6f, -5.0f }, { -7.0f, -6.2f } };
		const int n = sizeof( C ) / sizeof( C[0] );
		auto P = [&]( int i ) { i = ( i % n + n ) % n; return Vec3( C[i][0] * 2.45f, 0, C[i][1] * 2.5f ); };
		for ( int i = 0; i < n; i++ )
		{
			Vec3 p0 = P( i - 1 ), p1 = P( i ), p2 = P( i + 1 ), p3 = P( i + 2 );
			for ( int k = 0; k < 24; k++ )
			{
				float t = k / 24.0f, t2 = t * t, t3 = t2 * t;
				Vec3 q = ( p1 * 2.0f + ( p2 - p0 ) * t + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * t2 + ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * t3 ) * 0.5f;
				path.push_back( q );
			}
		}
	}
	return path;
}

int Game::TrackNearest( Vec3 p, int around, int window, float &dist )
{
	const std::vector<Vec3> &T = Track();
	int n = (int)T.size(), best = 0;
	float bd = 1e9f;
	for ( int k = -window; k <= window; k++ )
	{
		int i = ( ( around + k ) % n + n ) % n;
		float d = Len2D( T[i] - p );
		if ( d < bd ) { bd = d; best = i; }
	}
	dist = bd;
	return best;
}

Vec3 Game::Checkpoint( int i )
{
	const std::vector<Vec3> &T = Track();
	return T[( i * (int)T.size() / CHECKPOINTS ) % T.size()];
}

Vec3 Game::TrackPad( int k )
{
	// turbo pads: on the top straight after the start and on the long bottom-left straight
	const std::vector<Vec3> &T = Track();
	float d;
	return T[TrackNearest( k ? Vec3( -6.0f * 2.55f, 0, 5.77f * 2.69f ) : Vec3( 4.0f * 2.55f, 0, -5.77f * 2.69f ), 0, (int)T.size(), d )];
}

Vec3 Game::PinSpot( int team, int k )
{
	// triangle 1-2-3 near the end each team defends (red defends -x)
	static const float row[PINS] = { 0, 1, 1, 2, 2, 2 }, col[PINS] = { 0, -0.5f, 0.5f, -1, 0, 1 };
	float side = team == TEAM_RED ? -1.0f : 1.0f;
	return Vec3( side * ( 10.4f + row[k] * 0.85f ), 0, col[k] * 0.95f );
}

int Game::Alive( int team ) const
{
	int n = 0;
	for ( int i = team * PLAYERS_PER_TEAM; i < ( team + 1 ) * PLAYERS_PER_TEAM; i++ ) if ( p[i].active ) n++;
	return n;
}

void Game::ModeKickoff( int receivingTeam )
{
	int s = cfg.sport;
	dodgeLive = false;
	dodgeThrower = -1;
	if ( NoBall() ) ball.pos = Vec3( 0, -30, 0 ), ball.vel = Vec3();
	if ( s == SPORT_FLAG )
	{
		for ( int t = 0; t < 2; t++ ) { flagPos[t] = BaseOf( t ); flagCarrier[t] = -1; flagHome[t] = true; flagDropT[t] = 0; }
		// everyone starts inside their base on the beach
		static const float SP[PLAYERS_PER_TEAM][2] = { { 3.0f, 0 }, { 1.2f, -2.6f }, { 1.2f, 2.6f } };
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			Player &pl = p[i];
			float side = pl.team == TEAM_RED ? 1.0f : -1.0f;
			const float *o = SP[i % PLAYERS_PER_TEAM];
			pl.home = BaseOf( pl.team ) + Vec3( o[0] * side, 0, o[1] );
			if ( !pl.active ) continue;
			pl.pos = pl.home;
			pl.heading = pl.team == TEAM_RED ? 0.0f : 3.14159265f;
		}
		TrapsReset();
	}
	if ( s == SPORT_BOWLING )
		for ( int t = 0; t < 2; t++ )
		{
			bool all = true;
			for ( int k = 0; k < PINS; k++ ) if ( !pins[t][k].down ) all = false;
			bool fresh = time < 0.01f;
			if ( all || fresh )
				for ( int k = 0; k < PINS; k++ ) { pins[t][k] = Pin(); pins[t][k].pos = PinSpot( t, k ); }
		}
	if ( s == SPORT_RACE )
	{
		// starting grid behind the line, two columns (red on one side, blue on the other)
		const std::vector<Vec3> &T = Track();
		int n = (int)T.size();
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			Player &pl = p[i];
			if ( !pl.active ) continue;
			int k = i % PLAYERS_PER_TEAM;
			int at = ( n - 3 - k * 4 ) % n;
			Vec3 a = T[at], b = T[( at + 1 ) % n];
			Vec3 dir = Norm( b - a ), side( -dir.z, 0, dir.x );
			pl.pos = a + side * ( pl.team == TEAM_RED ? 1.3f : -1.3f );
			pl.heading = atan2f( dir.z, dir.x );
			pl.trackIdx = at;
			pl.checkpoint = 1;
			pl.laps = 0;
		}
	}
	if ( s == SPORT_ROYALE )
	{
		zoneR = ZONE_START;
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			Player &pl = p[i];
			if ( !pl.active ) continue;
			float a = i * ( 6.2832f / PLAYER_COUNT ) + 0.4f;
			pl.pos = Vec3( cosf( a ) * 7.5f, 0, sinf( a ) * 5.5f );
			pl.heading = a + 3.14159f;
			pl.lives = 2;
		}
	}
	if ( s == SPORT_DODGEBALL )
	{
		int h = receivingTeam * PLAYERS_PER_TEAM;
		holder = -1;
		for ( int k = PLAYERS_PER_TEAM - 1; k >= 0; k-- ) if ( p[h + k].active ) { holder = h + k; if ( h + k != human ) break; }
		holdT = 0;
	}
}

void Game::AddPoints( int team, int pts, int scorer, GameEvents &ev )
{
	score[team] += pts;
	ev.goal = true;
	ev.modePoint = true;
	ev.goalTeam = team;
	ev.scorer = scorer;
	ev.points = pts;
	if ( scorer >= 0 && p[scorer].team == team ) p[scorer].st.goals += pts;
	bool reached = cfg.rules == RULES_POINTS && score[team] >= Target();
	if ( ( stage == 2 || reached || ( cfg.demo && score[team] >= 9 ) ) && phase == PH_PLAYING )
	{
		phase = PH_GOAL;
		phaseTimer = 2.0f;
		m_pendingKickoff = 1 - team;
	}
}

void Game::RoundWin( int team, GameEvents &ev )
{
	char b[96];
	snprintf( b, sizeof( b ), "¡RONDA PARA EL EQUIPO %s!", TEAM_UP[team] );
	SetBanner( b, 2.6f, team );
	if ( cfg.sport == SPORT_ROYALE ) score[team]++;
	ev.goal = true;
	ev.modePoint = true;
	ev.roundEnd = true;
	ev.goalTeam = team;
	ev.at = Vec3( 0, 1, 0 );
	phase = PH_GOAL;
	phaseTimer = 2.8f;
	m_pendingKickoff = 1 - team;
	holder = -1;
}

void Game::Eliminate( int idx, int by, GameEvents &ev )
{
	Player &q = p[idx];
	if ( !q.active ) return;
	ev.eliminated = idx;
	ev.eliminatedBy = by;
	ev.at = q.pos + Vec3( 0, 1, 0 );
	q.active = false;
	q.fallen = false;
	q.pos = Vec3( 0, -50, 0 );
	q.vel = Vec3();
	if ( holder == idx ) holder = -1;
	if ( by >= 0 && p[by].team != q.team ) p[by].st.knocks++;
	// the real player takes over a teammate that is still in
	for ( int s = 0; s < PLAYER_COUNT; s++ )
		if ( netHuman[s] == idx )
		{
			int base = q.team * PLAYERS_PER_TEAM;
			for ( int i = base; i < base + PLAYERS_PER_TEAM; i++ )
				if ( p[i].active && !p[i].human ) { p[idx].human = false; netHuman[s] = i; p[i].human = true; break; }
		}
	if ( idx == human || idx == human2 )
	{
		int &who = idx == human ? human : human2;
		int team = idx == human ? cfg.humanTeam : cfg.human2Team;
		int base = team * PLAYERS_PER_TEAM;
		for ( int i = base; i < base + PLAYERS_PER_TEAM; i++ )
			if ( p[i].active && !p[i].human ) { p[who].human = false; who = i; p[i].human = true; break; }
	}
}

void Game::Dash( int idx )
{
	Player &pl = p[idx];
	if ( pl.fallen || pl.kickCooldown > 0 ) return;
	Vec3 f( cosf( pl.heading ), 0, sinf( pl.heading ) );
	pl.vel += f * 7.5f;
	pl.kickCooldown = 0.9f;
}

bool Game::DodgeThrow( int idx, float charge, Vec3 dir, GameEvents &ev )
{
	if ( holder != idx ) return false;
	Player &pl = p[idx];
	if ( Len2D( dir ) < 0.2f ) dir = Vec3( cosf( pl.heading ), 0, sinf( pl.heading ) );
	dir = Norm( dir );
	// aim at the rival that best matches the stick direction
	int best = -1;
	float bs = -1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		if ( !p[i].active || p[i].team == pl.team ) continue;
		Vec3 to = p[i].pos - pl.pos;
		to.y = 0;
		float sc = Dot( Norm( to ), dir ) * 3.0f - Len2D( to ) * 0.04f;
		if ( sc > bs ) { bs = sc; best = i; }
	}
	bool special = charge >= 0.98f;
	static const float AIM[DIFF_COUNT] = { 1.4f, 0.9f, 0.55f };
	float err = pl.human ? 0.25f * ( 1.0f - charge ) : AIM[cfg.difficulty];
	if ( special ) err = 0;
	float speed = special ? 30.0f : 17.0f + charge * 9.0f;
	Vec3 aim = best >= 0 ? p[best].pos + p[best].vel * ( Len2D( p[best].pos - pl.pos ) / speed ) : pl.pos + dir * 10.0f;
	aim += Vec3( Fm( -err, err ), 0, Fm( -err, err ) );
	aim.y = 0.85f;
	Vec3 d = aim - ball.pos;
	float l = Len2D( d );
	float ft = l / speed;
	ball.vel = Vec3( d.x / ft, ( aim.y - ball.pos.y ) / ft + 0.5f * DODGE_G * ft, d.z / ft );
	holder = -1;
	dodgeLive = true;
	dodgeThrower = idx;
	shooter = idx;
	stealCd = 0.3f;
	pl.kickCooldown = 0.45f;
	if ( special ) { pl.st.specials++; specialFrom = idx; specialAt = time; ev.special = true; }
	ev.kicked = true;
	ev.kicker = idx;
	return true;
}

void Game::ModeHuman( bool release, float charge, bool pass, bool lob, Vec3 wish, GameEvents &ev )
{
	if ( Dodge() )
	{
		if ( release && holder == human ) DodgeThrow( human, charge, wish, ev );
		if ( pass && holder == human ) PassHeld( human, wish, false, ev );
		if ( lob && holder == human ) PassHeld( human, wish, true, ev );
		return;
	}
	if ( release || pass ) Dash( human );
	if ( lob && BigMap() ) UseTrap( human, wish, ev );
}

// ---------------------------------------------------------------- bots
void Game::ModeBot( int idx, float dt, GameEvents &ev )
{
	Player &pl = p[idx];
	int t = pl.team, role = idx % PLAYERS_PER_TEAM;
	Vec3 wish;
	auto toward = [&]( Vec3 at, float slow ) {
		Vec3 d = at - pl.pos;
		d.y = 0;
		float l = Len2D( d );
		return l > 0.15f ? Norm( d ) * Clampf( l / slow, 0.25f, 1.0f ) : Vec3();
	};
	auto nearestRival = [&]( float &dist ) {
		int best = -1;
		dist = 1e9f;
		for ( int i = 0; i < PLAYER_COUNT; i++ )
			if ( p[i].active && p[i].team != t && !p[i].fallen )
			{
				float d = Len2D( p[i].pos - pl.pos );
				if ( d < dist ) { dist = d; best = i; }
			}
		return best;
	};
	float side = t == TEAM_RED ? -1.0f : 1.0f;   // own half for dodgeball

	if ( Dodge() )
	{
		if ( holder == idx )
		{
			Vec3 spot( side * 3.5f, 0, pl.pos.z );
			wish = toward( spot, 2.0f );
			static const float WAIT[DIFF_COUNT] = { 1.6f, 1.1f, 0.7f };
			if ( phase == PH_PLAYING && holdT > WAIT[cfg.difficulty] + Fm( 0, 0.6f ) )
			{
				float c = Fm( 0, 1 ) < 0.12f ? 1.0f : Fm( 0.3f, 0.8f );
				DodgeThrow( idx, c, Vec3(), ev );
			}
		}
		else if ( holder < 0 && !dodgeLive && ball.pos.x * side > -0.6f )
		{
			// loose ball on our side: the closest one goes for it
			int closest = -1;
			float bd = 1e9f;
			for ( int i = t * PLAYERS_PER_TEAM; i < ( t + 1 ) * PLAYERS_PER_TEAM; i++ )
				if ( p[i].active && !p[i].fallen && !p[i].human ) { float d = Len2D( p[i].pos - ball.pos ); if ( d < bd ) { bd = d; closest = i; } }
			wish = closest == idx ? toward( ball.pos, 0.5f ) : toward( Vec3( side * ( 5 + role * 2.5f ), 0, ( role - 1 ) * 4.5f ), 2.0f );
		}
		else
		{
			Vec3 spot( side * ( 5.5f + role * 2.0f ), 0, ( role - 1 ) * 4.5f + sinf( time * 0.9f + idx ) * 2.0f );
			wish = toward( spot, 2.0f );
			// dodge a ball that flies at us
			if ( dodgeLive && dodgeThrower >= 0 && p[dodgeThrower].team != t )
			{
				Vec3 rel = pl.pos - ball.pos;
				rel.y = 0;
				Vec3 bv( ball.vel.x, 0, ball.vel.z );
				float closing = Dot( Norm( bv ), Norm( rel ) );
				static const float DODGE[DIFF_COUNT] = { 0.25f, 0.5f, 0.75f };
				if ( closing > 0.85f && Len2D( rel ) < 9 && ( (int)( time * 7 + idx ) % 100 ) < DODGE[cfg.difficulty] * 100 )
				{
					Vec3 sideStep( -bv.z, 0, bv.x );
					if ( Dot( sideStep, rel ) < 0 ) sideStep = sideStep * -1.0f;
					wish = Norm( sideStep );
					if ( pl.boostCd <= 0 && Fm( 0, 1 ) < 0.05f ) Boost( pl );
				}
			}
		}
		MovePlayer( pl, wish, false, dt );
		return;
	}

	if ( cfg.sport == SPORT_RACE )
	{
		// follow the centre line a few metres ahead, each bot on its own lane
		const std::vector<Vec3> &T = Track();
		int n = (int)T.size();
		Vec3 a = T[( pl.trackIdx + 9 ) % n], b = T[( pl.trackIdx + 10 ) % n];
		Vec3 dir = Norm( b - a ), side( -dir.z, 0, dir.x );
		// each bot keeps its own lane, but moves over when cones, cars or blocks are in the way
		float lane = Circuito::FreeLane( pl.trackIdx + 4, 7, ( role - 1 ) * 1.1f );
		Vec3 aim = a + side * lane;
		if ( !Circuito::LineFree( pl.pos, aim, CHAIR_R ) )
		{
			// something right in front: slide sideways to the nearest lane with a clear line
			Vec3 c = T[( pl.trackIdx + 4 ) % n], cd = Norm( T[( pl.trackIdx + 5 ) % n] - c ), cs( -cd.z, 0, cd.x );
			float bestD = 1e9f;
			for ( int k = 0; k < 11; k++ )
			{
				float off = -2.3f + k * 0.46f;
				Vec3 q = c + cs * off;
				if ( Circuito::LineFree( pl.pos, q, CHAIR_R ) && fabsf( off - lane ) < bestD ) { bestD = fabsf( off - lane ); aim = q; }
			}
		}
		wish = toward( aim, 0.5f );
		if ( phase == PH_PLAYING )
		{
			if ( pl.cd[SK_TURBO] <= 0 && Fm( 0, 1 ) < 0.01f ) UseSkill( idx, SK_TURBO, ev );
			float d;
			int r = nearestRival( d );
			if ( r >= 0 && d < 1.8f && Fm( 0, 1 ) < 0.04f ) Dash( idx );
		}
		MovePlayer( pl, wish, false, dt );
		return;
	}

	if ( cfg.sport == SPORT_FLAG )
	{
		int rival = 1 - t;
		bool carrying = flagCarrier[rival] == idx;
		int myFlagCarrier = flagCarrier[t];
		// on the beach map the bots walk around walls: they head to the next point of their path
		auto go = [&]( Vec3 at, float slow ) {
			Vec3 w = Nav( idx, at );
			Vec3 d = at - pl.pos;
			float l = Len2D( d );
			Vec3 dir = w - pl.pos;
			dir.y = 0;
			return Len2D( dir ) > 0.1f ? Norm( dir ) * Clampf( l / slow, 0.25f, 1.0f ) : Vec3();
		};
		// the nearest chest that is ready (to collect traps)
		int chest = -1;
		float cd = 1e9f;
		for ( int k = 0; k < Playa::CHESTS; k++ )
			if ( chests[k].ready ) { float d = Len2D( chests[k].pos - pl.pos ); if ( d < cd ) { cd = d; chest = k; } }
		bool wantsTraps = pl.TrapTotal() < 3 && chest >= 0;
		if ( carrying ) wish = go( BaseOf( t ), 0.5f );
		else if ( myFlagCarrier >= 0 && ( role != 0 || Len2D( p[myFlagCarrier].pos - pl.pos ) < 8 ) )
		{
			Player &c = p[myFlagCarrier];
			wish = go( c.pos + c.vel * 0.3f, 0.3f );
			if ( Len2D( c.pos - pl.pos ) < 2.4f && Dot( Norm( c.pos - pl.pos ), Vec3( cosf( pl.heading ), 0, sinf( pl.heading ) ) ) > 0.6f ) Dash( idx );
		}
		else if ( !flagHome[t] && flagCarrier[t] < 0 && ( role != 0 || Len2D( flagPos[t] - pl.pos ) < 10 ) )
			wish = go( flagPos[t], 0.3f );   // bring our flag back
		else if ( wantsTraps && ( cd < 9.0f || ( role == 1 && cd < 22.0f ) ) )
			wish = go( chests[chest].pos, 0.2f );   // a chest close by: grab a trap
		else if ( role == 0 || ( role == 2 && flagCarrier[rival] < 0 ) )
		{
			Vec3 target = flagPos[rival];
			if ( flagHome[rival] )
			{
				// each attacker picks one of the three routes and one of the three ways into the base
				float dir = t == TEAM_RED ? 1.0f : -1.0f;
				if ( pl.route < 0 || Len2D( pl.pos - BaseOf( t ) ) < 6.0f )
				{
					if ( pl.route < 0 || pl.routeStage > 0 )
					{
						pl.route = ( rand() + idx ) % 3;
						pl.gap = rand() % 4 == 0 ? rand() % 3 : pl.route == 0 ? 0 : pl.route == 1 ? 1 : 2;
					}
					pl.routeStage = 0;
				}
				Vec3 via = Playa::RouteVia( pl.route ), ent = Playa::Entrance( rival, pl.gap, false );
				if ( pl.routeStage == 0 && ( dir * pl.pos.x > dir * via.x - 0.5f || Len2D( pl.pos - via ) < 2.5f ) ) pl.routeStage = 1;
				if ( pl.routeStage == 1 && Len2D( pl.pos - ent ) < 2.0f ) pl.routeStage = 2;
				target = pl.routeStage == 0 ? via : pl.routeStage == 1 ? ent : flagPos[rival];
			}
			wish = go( target, 0.3f );
		}
		else if ( role == 2 )
		{
			// escort our carrier: block the rival closest to them
			Player &c = p[flagCarrier[rival]];
			int threat = -1;
			float td = 1e9f;
			for ( int i = 0; i < PLAYER_COUNT; i++ )
				if ( p[i].active && p[i].team != t ) { float d = Len2D( p[i].pos - c.pos ); if ( d < td ) { td = d; threat = i; } }
			wish = threat >= 0 ? go( LerpV( c.pos, p[threat].pos, 0.6f ), 0.5f ) : go( c.pos, 1.0f );
			if ( threat >= 0 && Len2D( p[threat].pos - pl.pos ) < 2.0f ) Dash( idx );
		}
		else
		{
			// defender guards the flag from the front of the base
			Vec3 guard = BaseOf( t ) + Vec3( t == TEAM_RED ? 3.5f : -3.5f, 0, sinf( time * 0.4f + idx ) * 2.0f );
			float d;
			int r = nearestRival( d );
			if ( r >= 0 && Len2D( p[r].pos - BaseOf( t ) ) < 10 ) { guard = p[r].pos; if ( d < 2.2f ) Dash( idx ); }
			wish = go( guard, 1.0f );
		}
		if ( phase == PH_PLAYING ) TrapBot( idx, ev );
		MovePlayer( pl, wish, false, dt );
		return;
	}

	// Silla Royale: hunt the closest rival and stay in the zone
	float d;
	int r = nearestRival( d );
	if ( r >= 0 ) wish = toward( p[r].pos + p[r].vel * 0.25f, 0.2f );
	float fromC = Len2D( pl.pos );
	if ( fromC > zoneR - 1.5f ) wish = Norm( wish * 0.3f + toward( Vec3(), 1.0f ) * 1.5f );
	if ( phase == PH_PLAYING && r >= 0 )
	{
		Vec3 f( cosf( pl.heading ), 0, sinf( pl.heading ) );
		if ( d < 2.6f && Dot( Norm( p[r].pos - pl.pos ), f ) > 0.7f ) Dash( idx );
		if ( d < 5 && pl.boostCd <= 0 && Fm( 0, 1 ) < 0.02f ) Boost( pl );
	}
	MovePlayer( pl, wish, false, dt );
}

// ---------------------------------------------------------------- physics
void Game::PinPhysics( float dt, GameEvents &ev )
{
	for ( int t = 0; t < 2; t++ )
	{
		int fell = 0;
		bool allDownBefore = true;
		for ( int k = 0; k < PINS; k++ ) if ( !pins[t][k].down ) allDownBefore = false;
		if ( allDownBefore ) continue;
		for ( int k = 0; k < PINS; k++ )
		{
			Pin &pn = pins[t][k];
			if ( pn.down ) { pn.fall = Clampf( pn.fall + dt * 3.5f, 0, 1 ); continue; }
			// players bump into standing pins (they are heavy bins)
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				Player &pl = p[i];
				if ( !pl.active ) continue;
				Vec3 dd = pl.pos - pn.pos;
				dd.y = 0;
				float l = Len2D( dd ), m = CHAIR_R + 0.28f;
				if ( l < m && l > 1e-4f ) { Vec3 n = dd * ( 1.0f / l ); pl.pos += n * ( m - l ); float v = Dot( pl.vel, n ); if ( v < 0 ) pl.vel -= n * v; }
			}
			Vec3 dd = ball.pos - pn.pos;
			dd.y = 0;
			float l = Len2D( dd );
			if ( l < ballR + 0.3f && ball.pos.y < 1.0f )
			{
				float sp = Len2D( ball.vel );
				if ( sp > 2.2f )
				{
					pn.down = true;
					pn.fallDir = Norm( Vec3( ball.vel.x, 0, ball.vel.z ) );
					ball.vel *= 0.86f;
					fell++;
				}
				else if ( l > 1e-4f )
				{
					Vec3 n = dd * ( 1.0f / l );
					ball.pos += n * ( ballR + 0.3f - l );
					float v = Dot( ball.vel, n );
					if ( v < 0 ) ball.vel -= n * ( v * 1.6f );
				}
			}
		}
		// falling bins knock their neighbours
		for ( int k = 0; k < PINS; k++ )
		{
			Pin &a = pins[t][k];
			if ( !a.down || a.fall > 0.6f ) continue;
			for ( int j = 0; j < PINS; j++ )
			{
				Pin &b = pins[t][j];
				if ( b.down ) continue;
				Vec3 tip = a.pos + a.fallDir * 0.7f;
				if ( Len2D( tip - b.pos ) < 0.45f ) { b.down = true; b.fallDir = Norm( a.fallDir + ( b.pos - a.pos ) * 0.5f ); fell++; }
			}
		}
		if ( fell > 0 && phase == PH_PLAYING )
		{
			int scorerTeam = 1 - t;
			int who = ball.lastTouch >= 0 && p[ball.lastTouch].team == scorerTeam ? ball.lastTouch : -1;
			bool all = true;
			for ( int k = 0; k < PINS; k++ ) if ( !pins[t][k].down ) all = false;
			int pts = fell + ( all && fell == PINS ? 4 : 0 );   // strike bonus
			ev.at = PinSpot( t, 0 ) + Vec3( 0, 0.8f, 0 );
			char b[96];
			if ( all && fell == PINS ) snprintf( b, sizeof( b ), "¡CHUZA! +%d", pts );
			else if ( all ) snprintf( b, sizeof( b ), "¡TODAS ABAJO! +%d", pts );
			else if ( fell == 1 ) snprintf( b, sizeof( b ), "¡PAPELERA! +1" );
			else snprintf( b, sizeof( b ), "¡%d PAPELERAS! +%d", fell, pts );
			SetBanner( b, 1.8f, scorerTeam );
			AddPoints( scorerTeam, pts, who, ev );
			if ( all && phase == PH_PLAYING ) { phase = PH_GOAL; phaseTimer = 2.2f; m_pendingKickoff = t; }
		}
	}
}

void Game::ModePhysics( float dt, GameEvents &ev )
{
	int s = cfg.sport;
	if ( s == SPORT_DODGEBALL )
	{
		stealCd -= dt;
		if ( holder >= 0 && ( !p[holder].active || p[holder].fallen ) ) { holder = -1; ball.vel = Vec3( Fm( -2, 2 ), 3, Fm( -2, 2 ) ); }
		if ( holder >= 0 )
		{
			Player &h = p[holder];
			holdT += dt;
			Vec3 f( cosf( h.heading ), 0, sinf( h.heading ) ), r( -f.z, 0, f.x );
			ball.pos = h.pos + f * 0.45f + r * 0.45f + Vec3( 0, 1.35f + sinf( time * 6 ) * 0.04f, 0 );
			ball.vel = h.vel;
			ball.lastTouch = holder;
			return;
		}
		Ball &b = ball;
		b.vel.y -= ( event == EV_MONDAY ? DODGE_G * 0.4f : DODGE_G ) * dt;
		if ( event == EV_WIND ) b.vel += wind * dt;
		b.pos += b.vel * dt;
		if ( b.pos.y < ballR )
		{
			if ( b.vel.y < -2 ) ev.bounced = true;
			b.pos.y = ballR;
			b.vel.y = b.vel.y < -1 ? -b.vel.y * 0.5f : 0;
			b.vel.x *= Clampf( 1 - 1.4f * dt, 0, 1 );
			b.vel.z *= Clampf( 1 - 1.4f * dt, 0, 1 );
			dodgeLive = false;
		}
		float lx = FIELD_HALF_X + 1.2f, lz = FIELD_HALF_Z + 0.8f;
		if ( fabsf( b.pos.x ) > lx ) { b.pos.x = b.pos.x > 0 ? lx : -lx; b.vel.x *= -0.5f; dodgeLive = false; }
		if ( fabsf( b.pos.z ) > lz ) { b.pos.z = b.pos.z > 0 ? lz : -lz; b.vel.z *= -0.5f; dodgeLive = false; }
		// a live ball that touches a rival burns them; a teammate just blocks it
		if ( dodgeLive && phase == PH_PLAYING )
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				Player &q = p[i];
				if ( !q.active || i == dodgeThrower ) continue;
				Vec3 d = b.pos - q.pos;
				float h = b.pos.y;
				d.y = 0;
				if ( Len2D( d ) < CHAIR_R + ballR + 0.05f && h < 1.9f )
				{
					dodgeLive = false;
					b.vel = Vec3( -b.vel.x * 0.25f, 2.5f, -b.vel.z * 0.25f );
					if ( dodgeThrower >= 0 && q.team != p[dodgeThrower].team )
					{
						int thrower = dodgeThrower, team = p[thrower].team;
						Eliminate( i, thrower, ev );
						SetBanner( "¡QUEMADO!", 1.4f, team );
						AddPoints( team, 1, thrower, ev );
						ev.at = ev.at.y > 0 ? ev.at : b.pos;
						if ( Alive( q.team ) == 0 && phase == PH_PLAYING ) RoundWin( team, ev );
					}
					break;
				}
			}
		// loose ball: grab it (not the thrower right away)
		if ( !dodgeLive && phase != PH_GOAL )
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				Player &pl = p[i];
				if ( !pl.active || pl.fallen || ( i == dodgeThrower && stealCd > 0 ) ) continue;
				if ( i == passFrom && time - passAt < 0.4f ) continue;
				Vec3 d = b.pos - pl.pos;
				d.y = 0;
				if ( Len2D( d ) < 1.15f && b.pos.y < 1.9f ) { Touch( i ); holder = i; holdT = 0; dodgeThrower = -1; break; }
			}
		return;
	}

	if ( s == SPORT_RACE )
	{
		// where each chair is along the circuit; off the asphalt it slows down; turbo pads on two straights
		const std::vector<Vec3> &T = Track();
		int n = (int)T.size();
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			Player &pl = p[i];
			if ( !pl.active ) continue;
			float dist;
			int idx = TrackNearest( pl.pos, pl.trackIdx, 20, dist );
			if ( dist > 3.0f ) idx = TrackNearest( pl.pos, 0, n, dist );   // lost (pushed far away): search the whole circuit
			pl.trackIdx = idx;
			if ( dist > TRACK_HALF_W + 0.25f ) pl.vel *= Clampf( 1.0f - 2.6f * dt, 0, 1 );
			for ( int k = 0; k < 2; k++ )
				if ( Len2D( pl.pos - TrackPad( k ) ) < 1.3f && pl.boostT < 1.0f ) pl.boostT = 1.6f;
			if ( phase != PH_PLAYING ) continue;
			int cpIdx = pl.checkpoint * n / CHECKPOINTS;
			if ( ( pl.trackIdx - cpIdx + n ) % n < n / 16 )
			{
				if ( pl.checkpoint == 0 )
				{
					pl.laps++;
					char b[96];
					snprintf( b, sizeof( b ), i == human ? "¡VUELTA TUYA! +1" : "¡VUELTA DEL EQUIPO %s!", TEAM_UP[pl.team] );
					SetBanner( b, 1.3f, pl.team );
					ev.at = pl.pos + Vec3( 0, 1, 0 );
					AddPoints( pl.team, 1, i, ev );
				}
				pl.checkpoint = ( pl.checkpoint + 1 ) % CHECKPOINTS;
			}
		}
		return;
	}

	if ( s == SPORT_FLAG )
	{
		TrapsUpdate( dt, ev );
		for ( int t = 0; t < 2; t++ )
		{
			int &c = flagCarrier[t];
			if ( c >= 0 && ( !p[c].active || p[c].fallen ) )
			{
				flagPos[t] = Vec3( p[c].pos.x, 0, p[c].pos.z );
				c = -1;
				flagHome[t] = false;
				flagDropT[t] = 12;
				SetBanner( "¡SOLTÓ LA BANDERA!", 1.3f, t );
			}
			if ( c >= 0 ) { flagPos[t] = p[c].pos; continue; }
			if ( !flagHome[t] )
			{
				flagDropT[t] -= dt;
				if ( flagDropT[t] <= 0 ) { flagHome[t] = true; flagPos[t] = BaseOf( t ); }
			}
			if ( phase != PH_PLAYING ) continue;
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				Player &pl = p[i];
				if ( !pl.active || pl.fallen || pl.Stunned() || Len2D( pl.pos - flagPos[t] ) > 1.1f ) continue;
				if ( pl.team != t )
				{
					bool carryingOther = flagCarrier[1 - t] == i;
					if ( carryingOther ) continue;
					c = i;
					flagHome[t] = false;
					char b[96];
					snprintf( b, sizeof( b ), i == human ? "¡TIENES LA BANDERA!" : "¡BANDERA %s ROBADA!", TEAM_UP[t] );
					SetBanner( b, 1.5f, pl.team );
					break;
				}
				else if ( !flagHome[t] )
				{
					flagHome[t] = true;
					flagPos[t] = BaseOf( t );
					SetBanner( "¡BANDERA RECUPERADA!", 1.3f, t );
					break;
				}
			}
		}
		// carriers are slower; capture at home while your own flag is safe
		for ( int t = 0; t < 2; t++ )
		{
			int c = flagCarrier[t];
			if ( c < 0 ) continue;
			p[c].vel *= Clampf( 1.0f - 0.9f * dt, 0, 1 );
			int team = p[c].team;
			if ( phase == PH_PLAYING && flagHome[team] && Len2D( p[c].pos - BaseOf( team ) ) < 1.8f )
			{
				char b[96];
				snprintf( b, sizeof( b ), "¡CAPTURA DEL EQUIPO %s!", TEAM_UP[team] );
				SetBanner( b, 2.4f, team );
				ev.at = BaseOf( team ) + Vec3( 0, 1, 0 );
				score[team]++;
				p[c].st.goals++;
				ev.goal = true;
				ev.modePoint = true;
				ev.goalTeam = team;
				ev.scorer = c;
				phase = PH_GOAL;
				phaseTimer = 2.6f;
				m_pendingKickoff = 1 - team;
			}
		}
		return;
	}

	// Silla Royale: the zone closes, falling or staying outside takes you out
	if ( phase == PH_PLAYING )
	{
		float speed = cfg.rules == RULES_CHAOS ? 0.22f : 0.13f;
		zoneR = zoneR - speed * dt < 3.5f ? 3.5f : zoneR - speed * dt;
	}
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		if ( !pl.active ) continue;
		if ( phase == PH_PLAYING && !pl.fallen && Len2D( pl.pos ) > zoneR )
		{
			pl.stab -= 30 * dt;
			pl.sinceHit = 0;
			if ( pl.stab <= 0 && !pl.fallen ) { pl.fallen = true; pl.fallTimer = 1.2f; }
		}
		if ( pl.fallen && phase == PH_PLAYING && pl.fallTimer < 0.9f && pl.lives > 0 && pl.stab <= 0 )
		{
			// first falls cost a life: back on the chair a moment later
			pl.lives--;
			pl.stab = 0.01f;
			char b[64];
			snprintf( b, sizeof( b ), pl.lives == 1 ? "%s: QUEDA 1 VIDA" : "%s: ÚLTIMA VIDA", i == human ? "TÚ" : TEAM_UP[pl.team] );
			if ( i == human ) SetBanner( b, 1.1f, pl.team );
		}
		else if ( pl.fallen && phase == PH_PLAYING && pl.fallTimer < 0.9f && pl.lives <= 0 )
		{
			int by = pl.lastHitBy >= 0 && p[pl.lastHitBy].team != pl.team ? pl.lastHitBy : -1;
			Eliminate( i, by, ev );
			SetBanner( i == human ? "¡TE ELIMINARON!" : "¡ELIMINADO!", 1.3f, 1 - pl.team );
		}
	}
	if ( phase == PH_PLAYING )
	{
		int a0 = Alive( 0 ), a1 = Alive( 1 );
		if ( a0 == 0 || a1 == 0 ) RoundWin( a0 > 0 ? 0 : 1, ev );
	}
}
