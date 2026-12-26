// Bandera en la playa: cofres, trampas acumulables (se eligen con izquierda/derecha y se usan con triángulo)
// y lo que le hacen a quien las pisa o recibe.
#include "game.h"
#include "playa.h"
#include <stdio.h>
#include <stdlib.h>

const char *TRAP_NAMES[TR_COUNT] = { "MINA", "FLECHA HELADA", "CÁSCARA", "PEGAMENTO", "RED", "RESORTE", "BARRICADA", "CANGREJO" };
const char *TRAP_HINTS[TR_COUNT] = { "Quien la pisa explota y vuelve a su base", "Congela 5 s al rival que toque", "Quien la pisa gira sin control",
									 "Quien pasa va a mitad de velocidad", "Atrapa 3 s: sacude el stick para salir", "Lanza por los aires hacia atrás",
									 "Muro de sacos delante de ti por 10 s", "Persigue al rival más cercano y lo tumba" };
static const float TRAP_LIFE[TR_COUNT] = { 90, 1.15f, 45, 15, 1.0f, 60, 10, 12 };
static const char *TEAM_UP2[2] = { "ROJO", "AZUL" };

static float Rf( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }
static Vec3 Fwd( float h ) { return Vec3( cosf( h ), 0, sinf( h ) ); }

void Game::TrapsReset()
{
	for ( TrapObj &o : traps ) o = TrapObj();
	for ( int k = 0; k < Playa::CHESTS; k++ ) { chests[k].pos = Playa::ChestSpot( k ); chests[k].ready = true; chests[k].respawn = 0; }
	for ( Player &pl : p )
	{
		pl.frozenT = pl.spinT = pl.slowT = pl.netT = pl.airT = pl.blastT = 0;
		pl.pos.y = 0;
		pl.wpT = 0;
	}
}

TrapObj *Game::NewTrap( int type, int owner )
{
	TrapObj *slot = nullptr;
	for ( TrapObj &o : traps ) if ( !o.active ) { slot = &o; break; }
	if ( !slot )
	{
		// full: the oldest one on the ground makes room
		float oldest = -1;
		for ( TrapObj &o : traps ) if ( o.t > oldest ) { oldest = o.t; slot = &o; }
	}
	*slot = TrapObj();
	slot->active = true;
	slot->type = type;
	slot->owner = owner;
	slot->team = p[owner].team;
	slot->life = TRAP_LIFE[type];
	return slot;
}

void Game::CycleTrap( int idx, int d )
{
	Player &pl = p[idx];
	for ( int k = 1; k <= TR_COUNT; k++ )
	{
		int t = ( ( pl.trapSel + d * k ) % TR_COUNT + TR_COUNT ) % TR_COUNT;
		if ( pl.traps[t] > 0 ) { pl.trapSel = t; return; }
	}
}

void Game::DropFlag( int idx )
{
	for ( int t = 0; t < 2; t++ )
		if ( flagCarrier[t] == idx )
		{
			flagCarrier[t] = -1;
			flagPos[t] = Vec3( p[idx].pos.x, 0, p[idx].pos.z );
			flagHome[t] = false;
			flagDropT[t] = 12;
			SetBanner( "¡SOLTÓ LA BANDERA!", 1.3f, t );
		}
}

Vec3 Game::Nav( int idx, Vec3 goal )
{
	Player &pl = p[idx];
	goal.y = 0;
	if ( pl.wpT <= 0 || Len2D( goal - pl.wpGoal ) > 1.5f || Len2D( pl.wp - pl.pos ) < 0.7f )
	{
		pl.wp = Playa::Steer( pl.pos, goal );
		pl.wpGoal = goal;
		pl.wpT = 0.35f + ( idx % 3 ) * 0.07f;
	}
	return pl.wp;
}

bool Game::UseTrap( int idx, Vec3 dir, GameEvents &ev )
{
	Player &pl = p[idx];
	if ( !BigMap() || phase != PH_PLAYING || pl.fallen || pl.Stunned() || !pl.active ) return false;
	if ( pl.traps[pl.trapSel] <= 0 ) CycleTrap( idx, 1 );
	int type = pl.trapSel;
	if ( pl.traps[type] <= 0 ) return false;
	pl.traps[type]--;
	Vec3 f = Len2D( dir ) > 0.2f ? Norm( Vec3( dir.x, 0, dir.z ) ) : Fwd( pl.heading );
	TrapObj *o = NewTrap( type, idx );
	switch ( type )
	{
	case TR_FLECHA:
	case TR_RED:
	{
		// a little help aiming: the rival closest to where you point
		int best = -1;
		float bs = 0.92f;
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			const Player &q = p[i];
			if ( !q.active || q.team == pl.team || q.Stunned() ) continue;
			Vec3 to = q.pos - pl.pos;
			float l = Len2D( to );
			if ( l > 26 || l < 0.5f ) continue;
			float sc = Dot( Norm( Vec3( to.x, 0, to.z ) ), f );
			if ( sc > bs && Playa::LineFree( pl.pos, q.pos ) ) { bs = sc; best = i; }
		}
		float speed = type == TR_FLECHA ? 24.0f : 17.0f;
		if ( best >= 0 )
		{
			Vec3 to = p[best].pos + p[best].vel * ( Len2D( p[best].pos - pl.pos ) / speed ) - pl.pos;
			f = Norm( Vec3( to.x, 0, to.z ) );
		}
		o->pos = pl.pos + f * 0.8f + Vec3( 0, 1.0f, 0 );
		o->vel = f * speed;
		o->heading = atan2f( f.z, f.x );
		ev.Trap( TE_SHOOT, o->pos, idx, type );
		break;
	}
	case TR_BARRICADA:
		o->pos = pl.pos + f * 1.8f;
		o->pos.y = 0;
		o->heading = atan2f( f.z, f.x ) + 1.5708f;
		ev.Trap( TE_BARRICADE, o->pos, idx, type );
		break;
	case TR_CANGREJO:
		o->pos = pl.pos + f * 0.9f;
		o->pos.y = 0;
		o->heading = atan2f( f.z, f.x );
		ev.Trap( TE_PLACE, o->pos, idx, type );
		break;
	default:
		// ground traps stay right behind you
		o->pos = pl.pos - Fwd( pl.heading ) * 0.95f;
		o->pos.y = 0;
		o->heading = Rf( 0, 6.28f );
		ev.Trap( TE_PLACE, o->pos, idx, type );
		break;
	}
	if ( pl.traps[type] <= 0 ) CycleTrap( idx, 1 );
	return true;
}

static bool InBarricade( const TrapObj *all, const Vec3 &q, float r )
{
	for ( int k = 0; k < TRAP_OBJS; k++ )
	{
		const TrapObj &b = all[k];
		if ( !b.active || b.type != TR_BARRICADA ) continue;
		float dx = q.x - b.pos.x, dz = q.z - b.pos.z, c = cosf( b.heading ), s = sinf( b.heading );
		float lx = dx * c + dz * s, lz = -dx * s + dz * c;
		if ( fabsf( lx ) < 1.45f + r && fabsf( lz ) < 0.45f + r ) return true;
	}
	return false;
}

void Game::TrapsUpdate( float dt, GameEvents &ev )
{
	// what the traps did to each player
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		Player &pl = p[i];
		if ( !pl.active ) continue;
		pl.wpT -= dt;
		pl.trapThink -= dt;
		if ( pl.frozenT > 0 )
		{
			pl.vel = Vec3();
			pl.frozenT -= dt;
			if ( pl.frozenT <= 0 ) { pl.frozenT = 0; ev.Trap( TE_SHATTER, pl.pos, i ); }
		}
		if ( pl.spinT > 0 ) pl.spinT -= dt;
		if ( pl.slowT > 0 ) pl.slowT -= dt;
		if ( pl.netT > 0 ) pl.netT -= dt * ( pl.human ? 1.0f : 1.0f + 0.3f * cfg.difficulty );
		if ( pl.airT > 0 )
		{
			pl.airT -= dt;
			float t = Clampf( 1.0f - pl.airT / 1.0f, 0, 1 );
			Vec3 q = LerpV( pl.airFrom, pl.airTo, t );
			pl.pos = Vec3( q.x, 12.8f * t * ( 1 - t ), q.z );
			pl.heading = WrapAngle( pl.heading + 9 * dt );
			if ( pl.airT <= 0 )
			{
				pl.airT = 0;
				pl.pos.y = 0;
				pl.vel = Vec3();
				pl.fallen = true;
				pl.fallTimer = 1.2f;
				pl.stab = 0;
				ev.Trap( TE_LAND, pl.pos, i );
			}
		}
		if ( pl.blastT > 0 )
		{
			pl.blastT -= dt;
			float t = Clampf( 1.0f - pl.blastT / 1.3f, 0, 1 );
			pl.pos.x += pl.vel.x * dt;
			pl.pos.z += pl.vel.z * dt;
			pl.pos.y = 5.5f * sinf( t * 3.14159f ) * ( 1.0f - 0.3f * t );
			if ( pl.blastT <= 0 )
			{
				// back to the start, as if nothing happened
				pl.blastT = 0;
				pl.pos = pl.home;
				pl.vel = Vec3();
				pl.fallen = false;
				pl.stab = MAX_STAB;
				pl.hitCd = 1.2f;
				pl.heading = pl.team == TEAM_RED ? 0.0f : 3.14159265f;
			}
		}
	}
	if ( phase != PH_PLAYING ) return;

	// chests: a random trap for whoever drives over one
	for ( int k = 0; k < Playa::CHESTS; k++ )
	{
		Chest &c = chests[k];
		if ( !c.ready ) { c.respawn -= dt; if ( c.respawn <= 0 ) c.ready = true; continue; }
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			Player &pl = p[i];
			if ( !pl.active || pl.fallen || pl.Stunned() || pl.TrapTotal() >= TRAP_MAX_TOTAL || Len2D( pl.pos - c.pos ) > 1.15f ) continue;
			static const int W[TR_COUNT] = { 3, 3, 2, 2, 2, 2, 2, 2 };
			int sum = 0;
			for ( int t = 0; t < TR_COUNT; t++ ) if ( pl.traps[t] < TRAP_MAX_EACH ) sum += W[t];
			if ( sum <= 0 ) continue;
			int r = rand() % sum, type = 0;
			for ( int t = 0; t < TR_COUNT; t++ )
			{
				if ( pl.traps[t] >= TRAP_MAX_EACH ) continue;
				if ( r < W[t] ) { type = t; break; }
				r -= W[t];
			}
			pl.traps[type]++;
			if ( pl.traps[pl.trapSel] <= 0 ) pl.trapSel = type;
			c.ready = false;
			c.respawn = 11;
			ev.Trap( TE_PICK, c.pos, i, type );
			if ( i == human || i == human2 )
			{
				char b[96];
				if ( human2 >= 0 ) snprintf( b, sizeof( b ), "%s: +1 %s", i == human ? "J1" : "J2", TRAP_NAMES[type] );
				else snprintf( b, sizeof( b ), "+1 %s", TRAP_NAMES[type] );
				SetBanner( b, 1.1f, pl.team );
			}
			break;
		}
	}

	// the traps themselves
	for ( int k = 0; k < TRAP_OBJS; k++ )
	{
		TrapObj &o = traps[k];
		if ( !o.active ) continue;
		o.t += dt;
		if ( o.t > o.life ) { o.active = false; continue; }
		auto victimNear = [&]( float r, float armed ) {
			if ( o.t < armed ) return -1;
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				const Player &q = p[i];
				if ( !q.active || q.team == o.team || q.airT > 0 || q.blastT > 0 ) continue;
				if ( Len2D( q.pos - o.pos ) < r ) return i;
			}
			return -1;
		};
		switch ( o.type )
		{
		case TR_MINA:
		{
			int v = victimNear( 0.8f, 0.6f );
			if ( v < 0 ) break;
			Player &q = p[v];
			ev.Trap( TE_EXPLODE, o.pos, v );
			DropFlag( v );
			Vec3 out = q.pos - o.pos;
			out.y = 0;
			out = Len2D( out ) > 0.05f ? Norm( out ) : Fwd( Rf( 0, 6.28f ) );
			q.blastT = 1.3f;
			q.fallen = true;
			q.fallTimer = 99;
			q.vel = out * 3.0f;
			q.stab = 0;
			q.frozenT = q.netT = q.spinT = 0;
			q.lastHitBy = o.owner;
			if ( o.owner >= 0 ) p[o.owner].st.knocks++;
			char b[96];
			snprintf( b, sizeof( b ), v == human ? ( human2 >= 0 ? "¡J1 PISÓ UNA MINA!" : "¡PISASTE UNA MINA!" ) : v == human2 ? "¡J2 PISÓ UNA MINA!" : "¡BOOM! MINA DEL EQUIPO %s", TEAM_UP2[o.team] );
			SetBanner( b, 1.4f, o.team );
			// the blast also knocks whoever is close
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				if ( i == v || !p[i].active || p[i].team == o.team ) continue;
				Vec3 d = p[i].pos - o.pos;
				d.y = 0;
				float l = Len2D( d );
				if ( l < 2.8f ) Hit( i, 75, l > 0.05f ? d : Vec3( 1, 0, 0 ), 9, o.owner, ev );
			}
			o.active = false;
			break;
		}
		case TR_BANANA:
		{
			int v = victimNear( 0.65f, 0.4f );
			if ( v < 0 ) break;
			Player &q = p[v];
			q.spinT = 2.0f;
			if ( Len2D( q.vel ) < 3 ) q.vel += Fwd( q.heading ) * 3.5f;
			ev.Trap( TE_BANANA, o.pos, v );
			o.active = false;
			break;
		}
		case TR_RESORTE:
		{
			int v = victimNear( 0.7f, 0.5f );
			if ( v < 0 ) break;
			Player &q = p[v];
			DropFlag( v );
			Vec3 back = Len2D( q.vel ) > 1.0f ? Norm( Vec3( -q.vel.x, 0, -q.vel.z ) ) : Fwd( q.heading ) * -1.0f;
			q.airFrom = Vec3( q.pos.x, 0, q.pos.z );
			q.airTo = Playa::FreeNear( q.pos + back * 7.0f );
			q.airT = 1.0f;
			q.vel = Vec3();
			q.spinT = q.netT = 0;
			ev.Trap( TE_SPRING, o.pos, v );
			o.active = false;
			break;
		}
		case TR_PEGAMENTO:
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				Player &q = p[i];
				if ( !q.active || q.team == o.team || q.airT > 0 ) continue;
				if ( Len2D( q.pos - o.pos ) < 1.7f )
				{
					if ( q.slowT <= 0 ) ev.Trap( TE_GLUE, q.pos, i );
					q.slowT = 4.0f;
				}
			}
			break;
		case TR_FLECHA:
		case TR_RED:
		{
			o.pos += o.vel * dt;
			if ( Playa::SolidAt( o.pos, 0.12f ) || InBarricade( traps, o.pos, 0.1f ) ) { ev.Trap( TE_LAND, o.pos, -1, o.type ); o.active = false; break; }
			int v = -1;
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				const Player &q = p[i];
				if ( !q.active || q.team == o.team || q.airT > 0 || q.blastT > 0 ) continue;
				if ( Len2D( q.pos - o.pos ) < 0.85f ) { v = i; break; }
			}
			if ( v < 0 ) break;
			Player &q = p[v];
			if ( o.type == TR_FLECHA ) { q.frozenT = 5.0f; q.vel = Vec3(); q.spinT = 0; ev.Trap( TE_FREEZE, q.pos, v ); }
			else { q.netT = 3.0f; q.vel *= 0.2f; ev.Trap( TE_NET, q.pos, v ); }
			q.lastHitBy = o.owner;
			if ( v == human || v == human2 )
				SetBanner( o.type == TR_FLECHA ? "¡CONGELADO!" : "¡ATRAPADO! SACUDE EL STICK", 1.2f, o.team );
			o.active = false;
			break;
		}
		case TR_CANGREJO:
		{
			const Player *tg = o.target >= 0 ? &p[o.target] : nullptr;
			if ( !tg || !tg->active || tg->airT > 0 || tg->blastT > 0 || tg->fallen )
			{
				o.target = -1;
				float bd = 1e9f;
				for ( int i = 0; i < PLAYER_COUNT; i++ )
				{
					const Player &q = p[i];
					if ( !q.active || q.team == o.team || q.airT > 0 || q.blastT > 0 || q.fallen ) continue;
					float d = Len2D( q.pos - o.pos );
					if ( d < bd ) { bd = d; o.target = i; }
				}
				if ( o.target < 0 ) break;
				tg = &p[o.target];
			}
			o.wpT -= dt;
			if ( o.wpT <= 0 ) { o.wp = Playa::Steer( o.pos, tg->pos ); o.wpT = 0.5f; }
			Vec3 d = o.wp - o.pos;
			d.y = 0;
			if ( Len2D( d ) < 0.4f ) { o.wp = tg->pos; d = o.wp - o.pos; d.y = 0; }
			Vec3 dir = Norm( d );
			o.vel = dir * 5.3f;
			o.pos += o.vel * dt;
			o.pos.y = 0;
			Playa::Collide( o.pos, o.vel, 0.3f );
			o.heading = atan2f( dir.z, dir.x );
			if ( Len2D( tg->pos - o.pos ) < 0.85f )
			{
				Player &q = p[o.target];
				q.hitCd = 0;
				Hit( o.target, 100, dir, 7, o.owner, ev );
				ev.Trap( TE_CRAB, o.pos, o.target );
				o.active = false;
			}
			break;
		}
		default:
			break;
		}
	}
}

// bots: when to use what they carry
void Game::TrapBot( int idx, GameEvents &ev )
{
	Player &pl = p[idx];
	if ( pl.trapThink > 0 || pl.fallen || pl.Stunned() ) return;
	pl.trapThink = Rf( 0.45f, 0.8f );
	if ( pl.TrapTotal() == 0 ) return;
	static const float WILL[DIFF_COUNT] = { 0.35f, 0.6f, 0.85f };
	if ( Rf( 0, 1 ) > WILL[cfg.difficulty] ) return;
	int t = pl.team, rival = 1 - t;
	bool carrying = flagCarrier[rival] == idx;
	auto use = [&]( int type, Vec3 dir ) { pl.trapSel = type; return UseTrap( idx, dir, ev ); };
	// best target: whoever has our flag, otherwise the nearest rival in sight
	int target = -1;
	float td = 1e9f;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		const Player &q = p[i];
		if ( !q.active || q.team == t || q.Stunned() || q.fallen ) continue;
		float d = Len2D( q.pos - pl.pos ) - ( flagCarrier[t] == i ? 8.0f : 0.0f );
		if ( d < td ) { td = d; target = i; }
	}
	if ( target >= 0 )
	{
		const Player &q = p[target];
		Vec3 to = q.pos - pl.pos;
		float d = Len2D( to );
		bool sight = d < 17 && Playa::LineFree( pl.pos, q.pos );
		if ( sight && pl.traps[TR_FLECHA] > 0 && use( TR_FLECHA, to ) ) return;
		if ( sight && d < 13 && pl.traps[TR_RED] > 0 && use( TR_RED, to ) ) return;
		if ( d < 18 && pl.traps[TR_CANGREJO] > 0 && use( TR_CANGREJO, to ) ) return;
		Vec3 f = Fwd( pl.heading );
		bool behind = d < 9 && Dot( Norm( Vec3( to.x, 0, to.z ) ), f ) < -0.3f;
		if ( behind )
		{
			// someone is chasing: leave something on the floor
			static const int DROP[4] = { TR_MINA, TR_RESORTE, TR_BANANA, TR_PEGAMENTO };
			for ( int k = 0; k < 4; k++ ) if ( pl.traps[DROP[k]] > 0 && use( DROP[k], Vec3() ) ) return;
		}
		bool nearHome = Len2D( pl.pos - BaseOf( t ) ) < 10;
		if ( !carrying && nearHome && d < 9 && Dot( Norm( Vec3( to.x, 0, to.z ) ), f ) > 0.6f && pl.traps[TR_BARRICADA] > 0 && use( TR_BARRICADA, to ) ) return;
	}
	// otherwise, now and then, mine the paths far from home
	if ( !carrying && Len2D( pl.pos - BaseOf( t ) ) > 9 && Rf( 0, 1 ) < 0.12f )
	{
		static const int SOW[4] = { TR_MINA, TR_BANANA, TR_PEGAMENTO, TR_RESORTE };
		for ( int k = 0; k < 4; k++ ) if ( pl.traps[SOW[k]] > 0 && use( SOW[k], Vec3() ) ) return;
	}
}
