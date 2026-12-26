// Circuito Urbano: obstáculos sobre la pista grande y carriles libres para los bots.
#include "circuito.h"
#include "game.h"
#include "playa.h"
#include <stdint.h>

namespace
{
std::vector<CircuitPiece> s_pieces;
std::vector<uint32_t> s_free;   // per track sample: bit k = lateral slot k is free
const int SLOTS = 15;

float SlotOffset( int k ) { float hw = Game::TRACK_HALF_W - 0.7f; return -hw + 2.0f * hw * k / ( SLOTS - 1 ); }

void Frame( int i, Vec3 &p, Vec3 &dir, Vec3 &side )
{
	const std::vector<Vec3> &T = Game::Track();
	int n = (int)T.size();
	p = T[( i % n + n ) % n];
	dir = Norm( T[( i + 1 ) % n] - T[( i % n + n ) % n] );
	side = Vec3( -dir.z, 0, dir.x );
}

void Add( int kind, Vec3 p, float ang, float len, float wid, int model = 0 )
{
	CircuitPiece c = { kind, p.x, p.z, ang, len, wid, model };
	s_pieces.push_back( c );
}

void Build()
{
	if ( !s_pieces.empty() ) return;
	const std::vector<Vec3> &T = Game::Track();
	int n = (int)T.size();
	const float hw = Game::TRACK_HALF_W;
	auto at = [&]( float t, float lat, Vec3 &dir ) { Vec3 p, s; Frame( (int)( t * n ), p, dir, s ); return p + s * lat; };
	Vec3 d;
	// cone slaloms: half of the road closed, then the other half
	auto slalom = [&]( float t0, float sideSign )
	{
		for ( int g = 0; g < 2; g++ )
		{
			float t = t0 + g * 0.032f, s = g == 0 ? sideSign : -sideSign;
			for ( int k = 0; k < 4; k++ )
			{
				Vec3 p = at( t, s * ( hw - 0.35f - k * 0.55f ), d );
				Add( CK_CONE, p, 0, 0.5f, 0 );
			}
		}
	};
	slalom( 0.05f, 1 );
	slalom( 0.36f, -1 );
	slalom( 0.63f, 1 );
	slalom( 0.88f, -1 );
	// a car broken down on one side of the road, a fallen motorbike, concrete blocks in the middle
	struct { float t, lat; int kind, model; } stuff[] = {
		{ 0.17f, 1.5f, CK_CAR, 1 }, { 0.47f, -1.5f, CK_CAR, 3 }, { 0.79f, 1.4f, CK_CAR, 2 },
		{ 0.27f, -1.7f, CK_MOTO, 0 }, { 0.70f, 1.8f, CK_MOTO, 0 },
		{ 0.12f, 0.0f, CK_BARRIER, 0 }, { 0.56f, 0.2f, CK_BARRIER, 0 }, { 0.95f, -0.2f, CK_BARRIER, 0 } };
	// how much the road turns around sample i (0 = straight)
	auto turnAt = [&]( int i ) { Vec3 a, da, sa, b, db, sb; Frame( i - 6, a, da, sa ); Frame( i + 6, b, db, sb ); return fabsf( da.x * db.z - da.z * db.x ); };
	for ( auto &s : stuff )
	{
		// blocks and broken-down vehicles go where the road is straight, so there is room to go around them
		int best = (int)( s.t * n ), bi = best;
		float bt = 1e9f;
		for ( int k = -30; k <= 30; k++ ) { float tt = turnAt( bi + k ) + fabsf( (float)k ) * 0.002f; if ( tt < bt ) { bt = tt; best = bi + k; } }
		Vec3 p0, s0;
		Frame( best, p0, d, s0 );
		Vec3 p = p0 + s0 * s.lat;
		float ang = atan2f( d.z, d.x );
		if ( s.kind == CK_CAR ) Add( CK_CAR, p, ang, 4.2f, 1.9f, s.model );
		else if ( s.kind == CK_MOTO ) Add( CK_MOTO, p, ang + 0.4f, 2.0f, 0.8f );
		else Add( CK_BARRIER, p, ang + 1.5708f, 1.9f, 0.6f );
	}
	// concrete walls on the outside of the curves (keep you on the road where it turns hard)
	for ( int i = 0; i < n; i += 5 )
	{
		Vec3 a, da, sa, b, db, sb;
		Frame( i - 6, a, da, sa );
		Frame( i + 6, b, db, sb );
		float turn = da.x * db.z - da.z * db.x;   // >0 turns left (towards +side)
		if ( fabsf( turn ) < 0.32f ) continue;
		Vec3 p, dir, side;
		Frame( i, p, dir, side );
		float outer = turn > 0 ? -1.0f : 1.0f;
		Add( CK_WALL, p + side * ( outer * ( hw + 0.75f ) ), atan2f( dir.z, dir.x ), 2.3f, 0.55f );
	}
	// free lanes for the bots
	s_free.assign( n, 0 );
	for ( int i = 0; i < n; i++ )
	{
		Vec3 p, dir, side;
		Frame( i, p, dir, side );
		for ( int k = 0; k < SLOTS; k++ )
		{
			Vec3 q = p + side * SlotOffset( k );
			bool ok = true;
			for ( const CircuitPiece &c : s_pieces )
			{
				if ( c.kind == CK_WALL ) continue;
				float dx = q.x - c.x, dz = q.z - c.z, r = ( c.wid > 0 ? 0.5f * sqrtf( c.len * c.len + c.wid * c.wid ) : c.len * 0.5f ) + 0.75f;
				if ( dx * dx + dz * dz < r * r ) { ok = false; break; }
			}
			if ( ok ) s_free[i] |= 1u << k;
		}
	}
}
}

namespace Circuito
{
const std::vector<CircuitPiece> &Pieces() { Build(); return s_pieces; }

bool Collide( Vec3 &pos, Vec3 &vel, float r )
{
	Build();
	bool hit = false;
	for ( const CircuitPiece &c : s_pieces )
	{
		float dx = pos.x - c.x, dz = pos.z - c.z, reach = ( c.wid > 0 ? 0.5f * sqrtf( c.len * c.len + c.wid * c.wid ) : c.len * 0.5f ) + r;
		if ( dx * dx + dz * dz > reach * reach ) continue;
		hit |= Playa::CollideBox( pos, vel, r, c.x, c.z, c.ang, c.len * 0.5f, c.wid * 0.5f );
	}
	if ( pos.x < -HALF_X + r ) { pos.x = -HALF_X + r; vel.x = fabsf( vel.x ) * 0.3f; hit = true; }
	if ( pos.x > HALF_X - r ) { pos.x = HALF_X - r; vel.x = -fabsf( vel.x ) * 0.3f; hit = true; }
	if ( pos.z < -HALF_Z + r ) { pos.z = -HALF_Z + r; vel.z = fabsf( vel.z ) * 0.3f; hit = true; }
	if ( pos.z > HALF_Z - r ) { pos.z = HALF_Z - r; vel.z = -fabsf( vel.z ) * 0.3f; hit = true; }
	return hit;
}

bool LineFree( const Vec3 &a, const Vec3 &b, float r )
{
	Build();
	Vec3 d = b - a;
	d.y = 0;
	float l = Len2D( d );
	int steps = (int)( l / 0.3f ) + 1;
	for ( int k = 1; k <= steps; k++ )
	{
		Vec3 q = a + d * ( (float)k / steps );
		for ( const CircuitPiece &c : s_pieces )
		{
			float dx = q.x - c.x, dz = q.z - c.z;
			float rr = ( c.wid > 0 ? 0.5f * fmaxf( c.len, c.wid ) : c.len * 0.5f ) + r;
			if ( dx * dx + dz * dz < rr * rr ) return false;
		}
	}
	return true;
}

float FreeLane( int i, int ahead, float want )
{
	Build();
	int n = (int)s_free.size();
	if ( n == 0 ) return want;
	uint32_t mask = ( 1u << SLOTS ) - 1;
	for ( int k = 0; k <= ahead; k++ ) mask &= s_free[( ( i + k ) % n + n ) % n];
	if ( !mask ) return want;
	float best = want, bd = 1e9f;
	for ( int k = 0; k < SLOTS; k++ )
		if ( mask >> k & 1u ) { float d = fabsf( SlotOffset( k ) - want ); if ( d < bd ) { bd = d; best = SlotOffset( k ); } }
	return best;
}
}
