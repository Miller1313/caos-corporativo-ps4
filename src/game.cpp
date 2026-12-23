#include "game.h"
#include <stdlib.h>

static float Frand( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }

static int s_pendingKickoff = -1;

void Game::Reset()
{
	score[0] = score[1] = 0;
	clock = MATCH_SECONDS;
	over = false;
	human = 0;
	Kickoff( TEAM_RED );
}

void Game::Kickoff( int receivingTeam )
{
	static const Vec3 spots[PLAYERS_PER_TEAM] = { Vec3( -2.5f, 0, 0 ), Vec3( -7.0f, 0, -3.5f ), Vec3( -7.0f, 0, 3.5f ) };
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		pl.team = i < PLAYERS_PER_TEAM ? TEAM_RED : TEAM_BLUE;
		Vec3 s = spots[i % PLAYERS_PER_TEAM];
		float side = pl.team == TEAM_RED ? 1.0f : -1.0f;
		pl.home = Vec3( s.x * side, 0, s.z * side );
		pl.pos = pl.home;
		if ( i % PLAYERS_PER_TEAM == 0 && pl.team == receivingTeam ) pl.pos.x = -1.1f * side;
		pl.vel = Vec3();
		pl.heading = pl.team == TEAM_RED ? 0.0f : 3.14159265f;
		pl.kickCooldown = 0.4f;
		pl.human = ( i == human );
	}
	ball.pos = Vec3( 0, BALL_R, 0 );
	ball.vel = Vec3();
	pauseTimer = 0.8f;
	charge = 0;
}

void Game::MovePlayer( Player &pl, Vec3 wish, bool turbo, float dt )
{
	float maxSpeed = pl.human ? ( turbo ? 8.6f : 6.2f ) : 5.6f;
	float wl = Len2D( wish );
	if ( wl > 1.0f ) wish = wish * ( 1.0f / wl );
	Vec3 target = wish * maxSpeed;
	float accel = wl > 0.05f ? 7.0f : 3.5f;           // office chairs glide a little when you let go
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
	pl.spin += sp * dt * 0.6f;
}

void Game::TryKick( Player &pl, float power, float lift, Vec3 dir, GameEvents &ev )
{
	if ( pl.kickCooldown > 0 ) return;
	Vec3 d = ball.pos - pl.pos;
	d.y = 0;
	if ( Len2D( d ) > CHAIR_R + BALL_R + 0.65f || ball.pos.y > 1.3f ) return;
	dir.y = 0;
	dir = Norm( dir );
	ball.vel = dir * power + Vec3( 0, lift, 0 ) + pl.vel * 0.3f;
	pl.kickCooldown = 0.35f;
	ev.kicked = true;
	ev.kicker = (int)( &pl - p );
}

void Game::UpdateBot( int idx, float dt, GameEvents &ev )
{
	Player &pl = p[idx];
	float side = pl.team == TEAM_RED ? 1.0f : -1.0f;      // direction we attack
	Vec3 goal( side * ( FIELD_HALF_X + 0.5f ), 0, 0 );
	Vec3 ownGoal( -side * FIELD_HALF_X, 0, 0 );

	// who in my team is closest to the ball?
	int closest = -1;
	float best = 1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
		if ( p[i].team == pl.team )
		{
			float dd = Len2D( p[i].pos - ball.pos );
			if ( dd < best ) { best = dd; closest = i; }
		}

	Vec3 wish;
	if ( closest == idx )
	{
		// go behind the ball, then push it towards the goal
		Vec3 toGoal = Norm( goal - ball.pos );
		Vec3 behind = ball.pos - toGoal * ( CHAIR_R + BALL_R + 0.25f );
		Vec3 toBehind = behind - pl.pos;
		toBehind.y = 0;
		Vec3 toBall = ball.pos - pl.pos;
		toBall.y = 0;
		float aligned = Dot( Norm( toBall ), toGoal );
		if ( Len2D( toBehind ) > 0.7f && aligned < 0.6f )
		{
			// walk around the ball instead of pushing it backwards
			Vec3 sideStep( -toGoal.z, 0, toGoal.x );
			if ( Dot( sideStep, pl.pos - ball.pos ) < 0 ) sideStep = sideStep * -1.0f;
			wish = Norm( toBehind ) + sideStep * 0.6f;
		}
		else
			wish = Norm( toBall );

		float distGoal = Len2D( goal - ball.pos );
		if ( aligned > 0.55f && Len2D( toBall ) < CHAIR_R + BALL_R + 0.55f )
		{
			Vec3 aim = goal + Vec3( 0, 0, Frand( -1.6f, 1.6f ) ) - ball.pos;
			float power = distGoal < 9.0f ? Frand( 13.0f, 17.0f ) : Frand( 9.0f, 13.0f );
			TryKick( pl, power, distGoal > 12.0f ? Frand( 1.0f, 4.0f ) : Frand( 0.0f, 1.5f ), aim, ev );
			if ( pl.kickCooldown > 0.3f ) pl.kickCooldown += Frand( 0.1f, 0.5f );   // human-like pause
		}
	}
	else
	{
		// keep the formation, shifted with the ball
		int role = idx % PLAYERS_PER_TEAM;
		Vec3 spot = pl.home;
		spot.x += ball.pos.x * 0.55f;
		spot.z += ball.pos.z * 0.35f;
		if ( role != 0 )   // defenders stay between the ball and their goal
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

void Game::Physics( float dt, GameEvents &ev )
{
	// players: move, bump into each other and the boards
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		pl.pos += pl.vel * dt;
		pl.kickCooldown -= dt;
		float lx = FIELD_HALF_X + 1.6f, lz = FIELD_HALF_Z + 1.2f;
		if ( pl.pos.x < -lx ) { pl.pos.x = -lx; pl.vel.x *= -0.3f; }
		if ( pl.pos.x > lx ) { pl.pos.x = lx; pl.vel.x *= -0.3f; }
		if ( pl.pos.z < -lz ) { pl.pos.z = -lz; pl.vel.z *= -0.3f; }
		if ( pl.pos.z > lz ) { pl.pos.z = lz; pl.vel.z *= -0.3f; }
	}
	for ( int i = 0; i < PLAYER_COUNT; i++ )
		for ( int j = i + 1; j < PLAYER_COUNT; j++ )
		{
			Vec3 d = p[j].pos - p[i].pos;
			d.y = 0;
			float l = Len2D( d ), minD = CHAIR_R * 2;
			if ( l < minD && l > 1e-4f )
			{
				Vec3 n = d * ( 1.0f / l );
				float push = ( minD - l ) * 0.5f;
				p[i].pos -= n * push;
				p[j].pos += n * push;
				float rel = Dot( p[j].vel - p[i].vel, n );
				if ( rel < 0 ) { p[i].vel += n * ( rel * 0.6f ); p[j].vel -= n * ( rel * 0.6f ); }
			}
		}

	// ball
	Ball &b = ball;
	b.vel.y -= 18.0f * dt;
	b.pos += b.vel * dt;
	if ( b.pos.y < BALL_R )
	{
		b.pos.y = BALL_R;
		if ( b.vel.y < -2.0f ) ev.bounced = true;
		b.vel.y = b.vel.y < -1.0f ? -b.vel.y * 0.55f : 0.0f;
		float f = Clampf( 1.0f - 0.75f * dt, 0, 1 );
		b.vel.x *= f; b.vel.z *= f;
	}
	else
	{
		float f = Clampf( 1.0f - 0.08f * dt, 0, 1 );
		b.vel.x *= f; b.vel.z *= f;
	}

	// boards along the sides
	if ( b.pos.z > FIELD_HALF_Z - BALL_R ) { b.pos.z = FIELD_HALF_Z - BALL_R; b.vel.z = -fabsf( b.vel.z ) * 0.7f; ev.bounced = true; }
	if ( b.pos.z < -FIELD_HALF_Z + BALL_R ) { b.pos.z = -FIELD_HALF_Z + BALL_R; b.vel.z = fabsf( b.vel.z ) * 0.7f; ev.bounced = true; }

	// ends: goal mouth or board
	for ( int s = -1; s <= 1; s += 2 )
	{
		float endX = s * FIELD_HALF_X;
		bool past = s > 0 ? b.pos.x > endX - BALL_R : b.pos.x < endX + BALL_R;
		if ( !past ) continue;
		bool inMouth = fabsf( b.pos.z ) < GOAL_HALF_W - BALL_R && b.pos.y < GOAL_H - BALL_R;
		if ( !inMouth )
		{
			if ( fabsf( b.pos.x ) < FIELD_HALF_X + 0.1f )
			{
				b.pos.x = endX - s * BALL_R;
				b.vel.x = -s * fabsf( b.vel.x ) * 0.7f;
				ev.bounced = true;
			}
		}
		else
		{
			// inside the goal: the net catches the ball
			float back = s * ( FIELD_HALF_X + GOAL_DEPTH - BALL_R );
			if ( s * b.pos.x > s * back ) { b.pos.x = back; b.vel.x *= -0.15f; b.vel.z *= 0.5f; }
			if ( fabsf( b.pos.z ) > GOAL_HALF_W - BALL_R ) { b.pos.z = ( b.pos.z > 0 ? 1 : -1 ) * ( GOAL_HALF_W - BALL_R ); b.vel.z *= -0.2f; }
			if ( b.pos.y > GOAL_H - BALL_R ) { b.pos.y = GOAL_H - BALL_R; b.vel.y = -fabsf( b.vel.y ) * 0.2f; }
			if ( s * b.pos.x > FIELD_HALF_X + BALL_R && pauseTimer <= 0 && s_pendingKickoff < 0 )
			{
				int scorer = s > 0 ? TEAM_RED : TEAM_BLUE;
				score[scorer]++;
				ev.goal = true;
				ev.goalTeam = scorer;
				s_pendingKickoff = 1 - scorer;
				pauseTimer = 2.6f;
			}
		}
	}

	// chairs push the ball (dribbling)
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		Vec3 d = b.pos - pl.pos;
		d.y = 0;
		float l = Len2D( d ), minD = CHAIR_R + BALL_R;
		if ( l < minD && l > 1e-4f && b.pos.y < 1.1f )
		{
			Vec3 n = d * ( 1.0f / l );
			b.pos += n * ( minD - l );
			float rel = Dot( pl.vel - b.vel, n );
			if ( rel > 0 ) b.vel += n * ( rel * 1.25f );
		}
	}

	// rolling look
	float sp = Len2D( b.vel );
	if ( sp > 0.05f )
	{
		b.rotAxis = Norm( Vec3( b.vel.z, 0, -b.vel.x ) );
		b.rotAngle += sp / BALL_R * dt;
	}
}

GameEvents Game::Update( const PadInput &in, float dt, float camYawForInput )
{
	GameEvents ev;
	if ( over )
	{
		if ( in.restart ) { Reset(); ev.whistle = true; }
		return ev;
	}

	if ( pauseTimer > 0 )
	{
		pauseTimer -= dt;
		if ( pauseTimer <= 0 && s_pendingKickoff >= 0 )
		{
			Kickoff( s_pendingKickoff );
			s_pendingKickoff = -1;
			ev.whistle = true;
		}
	}
	else
	{
		clock -= dt;
		if ( clock <= 0 ) { clock = 0; over = true; ev.whistle = true; }
	}

	// switch to the teammate closest to the ball
	if ( in.switchPlayer )
	{
		int best = human;
		float bd = 1e9f;
		for ( int i = 0; i < PLAYERS_PER_TEAM; i++ )
		{
			if ( i == human ) continue;
			float d = Len2D( p[i].pos - ball.pos );
			if ( d < bd ) { bd = d; best = i; }
		}
		p[human].human = false;
		human = best;
		p[human].human = true;
	}

	bool frozen = s_pendingKickoff < 0 && pauseTimer > 0;    // short freeze before kick-off
	Player &me = p[human];
	Vec3 fwd( -sinf( camYawForInput ), 0, -cosf( camYawForInput ) );
	Vec3 right( -fwd.z, 0, fwd.x );
	Vec3 wish = right * in.lx + fwd * ( -in.ly );
	if ( !frozen )
	{
		MovePlayer( me, wish, in.turbo, dt );

		// shooting: hold X to charge, release to shoot; triangle lobs
		Vec3 dir = Len2D( wish ) > 0.2f ? wish : Vec3( cosf( me.heading ), 0, sinf( me.heading ) );
		if ( in.kickHeld ) charge = Clampf( charge + dt * 1.4f, 0, 1 );
		else if ( charge > 0 )
		{
			TryKick( me, 9.0f + charge * 13.0f, 0.6f + charge * 2.0f, dir, ev );
			charge = 0;
		}
		if ( in.lob ) TryKick( me, 10.0f, 8.0f, dir, ev );

		for ( int i = 0; i < PLAYER_COUNT; i++ )
			if ( i != human ) UpdateBot( i, dt, ev );
	}
	else
	{
		for ( int i = 0; i < PLAYER_COUNT; i++ ) p[i].vel *= 0.9f;
	}

	Physics( dt, ev );
	return ev;
}
