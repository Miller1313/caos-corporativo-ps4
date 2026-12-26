// Mapa de Bandera en la playa: piezas del plano, choques y búsqueda de camino para los bots.
#include "playa.h"
#include <algorithm>
#include <string.h>

namespace
{
const float CHAIR = 0.60f;
const float CELL = 0.5f, OX = -30.0f, OZ = -13.0f;
const int NX = 120, NZ = 60, NC = NX * NZ;

std::vector<PlayaPiece> s_pieces;
unsigned char s_block[NC];
bool s_gridReady = false;

void AddPiece( int kind, float x, float z, float ang, float len, float wid )
{
	PlayaPiece p = { kind, x, z, ang, len, wid };
	s_pieces.push_back( p );
}

// a polyline cut in straight pieces of at most 'maxLen' metres
void AddLine( int kind, const float ( *pts )[2], int n, float maxLen, float wid, float mirror )
{
	for ( int i = 0; i + 1 < n; i++ )
	{
		float ax = pts[i][0] * mirror, az = pts[i][1], bx = pts[i + 1][0] * mirror, bz = pts[i + 1][1];
		float dx = bx - ax, dz = bz - az, l = sqrtf( dx * dx + dz * dz );
		int k = (int)ceilf( l / maxLen );
		if ( k < 1 ) k = 1;
		for ( int j = 0; j < k; j++ )
		{
			float t = ( j + 0.5f ) / k;
			AddPiece( kind, ax + dx * t, az + dz * t, atan2f( dz, dx ), l / k + 0.12f, wid );
		}
	}
}

// sandbags around a circle, from angle a0 to a1 (degrees, 0 = east, 90 = south)
void AddArc( float cx, float cz, float r, float a0, float a1, float mirror )
{
	if ( mirror < 0 ) { float b0 = 180 - a1, b1 = 180 - a0; a0 = b0; a1 = b1; }
	float span = ( a1 - a0 ) * 0.0174533f;
	int n = (int)roundf( span * r / 2.1f );
	if ( n < 1 ) n = 1;
	for ( int j = 0; j < n; j++ )
	{
		float a = a0 * 0.0174533f + span * ( j + 0.5f ) / n;
		AddPiece( PK_SANDBAG, cx * mirror + cosf( a ) * r, cz + sinf( a ) * r, a + 1.5708f, span * r / n + 0.15f, 0.95f );
	}
}

void Build()
{
	if ( !s_pieces.empty() ) return;
	// left half (red); the right half is the mirror image
	static const float F1[][2] = { { -23.78f, -5.0f }, { -23.78f, -7.66f }, { -22.23f, -7.92f }, { -20.48f, -8.0f }, { -18.97f, -7.92f }, { -17.34f, -7.27f } };
	static const float F2[][2] = { { -15.84f, -6.62f }, { -14.59f, -5.71f }, { -13.71f, -4.16f }, { -12.71f, -1.04f } };
	static const float F3[][2] = { { -14.34f, -5.71f }, { -12.46f, -6.62f }, { -10.45f, -7.14f }, { -8.45f, -6.7f }, { -6.69f, -5.84f }, { -5.06f, -5.25f }, { -1.9f, -4.94f } };
	static const float F4[][2] = { { -12.71f, 1.69f }, { -13.21f, 3.38f }, { -13.96f, 5.19f }, { -15.91f, 7.48f } };
	static const float F5[][2] = { { -23.78f, 5.4f }, { -23.78f, 8.31f }, { -22.23f, 8.7f }, { -20.73f, 9.48f }, { -19.47f, 10.52f } };
	static const float LN[][2] = { { -6.94f, 9.61f }, { -5.19f, 8.05f }, { -3.18f, 7.27f } };
	static const float LS[][2] = { { -6.69f, 13.38f }, { -4.94f, 14.81f }, { -3.18f, 15.45f } };
	for ( int s = 0; s < 2; s++ )
	{
		float m = s == 0 ? 1.0f : -1.0f;
		AddLine( PK_FENCE, F1, 6, 2.0f, 0.3f, m );
		AddLine( PK_FENCE, F2, 4, 2.0f, 0.3f, m );
		AddLine( PK_FENCE, F3, 7, 2.0f, 0.3f, m );
		AddLine( PK_FENCE, F4, 4, 2.0f, 0.3f, m );
		AddLine( PK_FENCE, F5, 5, 2.0f, 0.3f, m );
		// the ring of sandbags around the base, with five ways in
		const float bx = -Playa::BASE_X, R = Playa::BASE_R;
		// three wide ways in facing the field (north-east, east, south-east)
		AddArc( bx, 0, R, -114, -84, m );
		AddArc( bx, 0, R, -49, -17, m );
		AddArc( bx, 0, R, 17, 49, m );
		AddArc( bx, 0, R, 84, 114, m );
		AddArc( bx, 0, R, 120, 240, m );
		AddLine( PK_SANDBAG, LN, 3, 2.1f, 0.95f, m );
		AddLine( PK_SANDBAG, LS, 3, 2.1f, 0.95f, m );
		float a = s == 0 ? 0.0f : 3.14159265f;
		AddPiece( PK_TOWER, -10.08f * m, -2.73f, 0, 2.8f, 3.3f );
		AddPiece( PK_ROCK, -5.44f * m, -1.95f, 0, 2.2f, 0 );
		AddPiece( PK_ROCK_S, -4.31f * m, -0.91f, 0, 0.9f, 0 );
		AddPiece( PK_BOAT, -5.44f * m, 3.12f, s == 0 ? 0.972f : 3.14159265f - 0.972f, 3.8f, 1.5f );
		AddPiece( PK_CRATES, -6.9f * m, 2.9f, 0.26f * m + a, 1.4f, 1.4f );
		AddPiece( PK_PALM, -11.7f * m, 6.23f, 0, 0.7f, 0 );
		AddPiece( PK_PALM, -9.7f * m, 7.01f, 0, 0.7f, 0 );
		AddPiece( PK_CRATES, -14.84f * m, 11.82f, -0.17f * m + a, 2.2f, 2.2f );
		AddPiece( PK_BARREL, -16.35f * m, 11.2f, 0, 0.8f, 0 );
		AddPiece( PK_BARREL, -13.3f * m, 12.75f, 0, 0.8f, 0 );
		AddPiece( PK_ROCK_S, -4.19f * m, 8.96f, 0, 1.0f, 0 );
		AddPiece( PK_ROCK_S, -3.43f * m, 14.03f, 0, 1.0f, 0 );
		AddPiece( PK_ROCK, -25.49f * m, 11.43f, 0, 2.4f, 0 );
		AddPiece( PK_ROCK_S, -24.2f * m, 10.6f, 0, 1.2f, 0 );
	}
	AddPiece( PK_HUT, 0, 0.95f, 0, 7.0f, 4.4f );
	AddPiece( PK_DOCK, 0, -10.6f, 0, 2.6f, 3.2f );
}

// distance from a point to a piece (negative inside a box)
float PieceDist( const PlayaPiece &p, float x, float z )
{
	float dx = x - p.x, dz = z - p.z;
	if ( p.wid <= 0 ) return sqrtf( dx * dx + dz * dz ) - p.len * 0.5f;
	float c = cosf( p.ang ), s = sinf( p.ang );
	float lx = dx * c + dz * s, lz = -dx * s + dz * c;
	float qx = fabsf( lx ) - p.len * 0.5f, qz = fabsf( lz ) - p.wid * 0.5f;
	float ox = qx > 0 ? qx : 0, oz = qz > 0 ? qz : 0;
	float in = qx > qz ? qx : qz;
	return sqrtf( ox * ox + oz * oz ) + ( in < 0 ? in : 0 );
}

bool PushCircle( Vec3 &pos, Vec3 &vel, float r, float cx, float cz, float ang, float hx, float hz )
{
	float dx = pos.x - cx, dz = pos.z - cz;
	Vec3 n;
	float pen;
	if ( hz <= 0 )
	{
		float l = sqrtf( dx * dx + dz * dz ), m = hx + r;
		if ( l >= m ) return false;
		n = l > 1e-4f ? Vec3( dx / l, 0, dz / l ) : Vec3( 1, 0, 0 );
		pen = m - l;
	}
	else
	{
		float c = cosf( ang ), s = sinf( ang );
		float lx = dx * c + dz * s, lz = -dx * s + dz * c;
		float qx = Clampf( lx, -hx, hx ), qz = Clampf( lz, -hz, hz );
		float ex = lx - qx, ez = lz - qz, l = sqrtf( ex * ex + ez * ez );
		float nlx, nlz;
		if ( l > 1e-4f )
		{
			if ( l >= r ) return false;
			nlx = ex / l; nlz = ez / l;
			pen = r - l;
		}
		else
		{
			// centre inside the box: leave by the nearest side
			float px = hx - fabsf( lx ), pz = hz - fabsf( lz );
			if ( px < pz ) { nlx = lx < 0 ? -1.0f : 1.0f; nlz = 0; pen = px + r; }
			else { nlx = 0; nlz = lz < 0 ? -1.0f : 1.0f; pen = pz + r; }
		}
		n = Vec3( nlx * c - nlz * s, 0, nlx * s + nlz * c );
	}
	pos += n * pen;
	float v = Dot( vel, n );
	if ( v < 0 ) vel -= n * ( v * 1.2f );
	return true;
}

int CellOf( float x, float z )
{
	int i = (int)( ( x - OX ) / CELL ), j = (int)( ( z - OZ ) / CELL );
	if ( i < 0 || j < 0 || i >= NX || j >= NZ ) return -1;
	return j * NX + i;
}
Vec3 CellCentre( int c ) { return Vec3( OX + ( c % NX + 0.5f ) * CELL, 0, OZ + ( c / NX + 0.5f ) * CELL ); }

void BuildGrid()
{
	if ( s_gridReady ) return;
	Build();
	for ( int c = 0; c < NC; c++ )
	{
		Vec3 p = CellCentre( c );
		bool b = p.x < Playa::MIN_X + CHAIR * 0.6f || p.x > Playa::MAX_X - CHAIR * 0.6f || p.z < Playa::MIN_Z + CHAIR * 0.6f || p.z > Playa::MAX_Z - CHAIR * 0.6f;
		for ( size_t k = 0; !b && k < s_pieces.size(); k++ )
			if ( PieceDist( s_pieces[k], p.x, p.z ) < CHAIR + 0.02f ) b = true;
		s_block[c] = b ? 1 : 0;
	}
	s_gridReady = true;
}

bool Blocked( int c ) { return c < 0 || s_block[c]; }

int NearestFree( int c )
{
	if ( c >= 0 && !s_block[c] ) return c;
	int ci = c >= 0 ? c % NX : NX / 2, cj = c >= 0 ? c / NX : NZ / 2;
	for ( int r = 1; r < 14; r++ )
		for ( int dj = -r; dj <= r; dj++ )
			for ( int di = -r; di <= r; di++ )
			{
				if ( abs( di ) != r && abs( dj ) != r ) continue;
				int i = ci + di, j = cj + dj;
				if ( i < 0 || j < 0 || i >= NX || j >= NZ ) continue;
				if ( !s_block[j * NX + i] ) return j * NX + i;
			}
	return c;
}

float s_g[NC];
int s_parent[NC];
unsigned short s_stamp[NC];
unsigned short s_run = 0;
std::vector<std::pair<float, int>> s_heap;

// A* from cell a to cell b; fills 'path' from a to b (cells); false if there is no way
bool AStar( int a, int b, std::vector<int> &path )
{
	path.clear();
	if ( ++s_run == 0 ) { memset( s_stamp, 0, sizeof( s_stamp ) ); s_run = 1; }
	s_heap.clear();
	Vec3 goal = CellCentre( b );
	auto h = [&]( int c ) {
		float dx = fabsf( OX + ( c % NX + 0.5f ) * CELL - goal.x ), dz = fabsf( OZ + ( c / NX + 0.5f ) * CELL - goal.z );
		return ( dx > dz ? dx + 0.414f * dz : dz + 0.414f * dx );
	};
	s_stamp[a] = s_run;
	s_g[a] = 0;
	s_parent[a] = -1;
	s_heap.push_back( { -h( a ), a } );
	static const int DI[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DJ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	static const float DC[8] = { 1, 1, 1, 1, 1.414f, 1.414f, 1.414f, 1.414f };
	int expanded = 0;
	while ( !s_heap.empty() )
	{
		std::pop_heap( s_heap.begin(), s_heap.end() );
		std::pair<float, int> top = s_heap.back();
		s_heap.pop_back();
		int c = top.second;
		if ( c == b ) break;
		float gc = s_g[c];
		if ( -top.first > gc + h( c ) + 1e-3f ) continue;   // stale entry
		if ( ++expanded > NC ) return false;
		int ci = c % NX, cj = c / NX;
		for ( int k = 0; k < 8; k++ )
		{
			int i = ci + DI[k], j = cj + DJ[k];
			if ( i < 0 || j < 0 || i >= NX || j >= NZ ) continue;
			int n = j * NX + i;
			if ( s_block[n] ) continue;
			if ( k >= 4 && ( s_block[cj * NX + i] || s_block[j * NX + ci] ) ) continue;   // no cutting corners
			Vec3 q = CellCentre( n );
			float cost = DC[k] * CELL * ( Playa::InWater( q ) ? 3.0f : 1.0f );
			float ng = gc + cost;
			if ( s_stamp[n] == s_run && s_g[n] <= ng ) continue;
			s_stamp[n] = s_run;
			s_g[n] = ng;
			s_parent[n] = c;
			s_heap.push_back( { -( ng + h( n ) ), n } );
			std::push_heap( s_heap.begin(), s_heap.end() );
		}
	}
	if ( s_stamp[b] != s_run ) return false;
	for ( int c = b; c >= 0; c = s_parent[c] ) path.push_back( c );
	std::reverse( path.begin(), path.end() );
	return true;
}
}

namespace Playa
{
const std::vector<PlayaPiece> &Pieces() { Build(); return s_pieces; }

Vec3 Entrance( int team, int k, bool inside )
{
	static const float A[3] = { -66, 0, 66 };
	float a = A[k % 3] * 0.0174533f, r = inside ? BASE_R - 1.6f : BASE_R + 1.8f;
	float bx = team == 0 ? -BASE_X : BASE_X, m = team == 0 ? 1.0f : -1.0f;
	return Vec3( bx + cosf( a ) * r * m, 0, sinf( a ) * r );
}

Vec3 RouteVia( int route )
{
	static const float Z[3] = { -7.6f, -3.4f, 5.3f };   // by the sea, north of the hut, south of the hut
	return Vec3( 0, 0, Z[route % 3] );
}

Vec3 ChestSpot( int k )
{
	static const float S[3][2] = { { -13.5f, -8.7f }, { -19.0f, 7.0f }, { -8.8f, 12.6f } };
	float m = k < 3 ? 1.0f : -1.0f;
	return Vec3( S[k % 3][0] * m, 0, S[k % 3][1] );
}

bool InWater( const Vec3 &p )
{
	if ( p.z < SHORE_Z ) return true;
	float dx = ( p.x - LAG_X ) / LAG_A, dz = ( p.z - LAG_Z ) / LAG_B;
	return dx * dx + dz * dz < 1.0f;
}

bool Collide( Vec3 &pos, Vec3 &vel, float r )
{
	Build();
	bool hit = false;
	for ( const PlayaPiece &p : s_pieces )
	{
		float dx = pos.x - p.x, dz = pos.z - p.z, reach = ( p.wid > 0 ? 0.5f * sqrtf( p.len * p.len + p.wid * p.wid ) : p.len * 0.5f ) + r;
		if ( dx * dx + dz * dz > reach * reach ) continue;
		if ( p.wid > 0 ) hit |= PushCircle( pos, vel, r, p.x, p.z, p.ang, p.len * 0.5f, p.wid * 0.5f );
		else hit |= PushCircle( pos, vel, r, p.x, p.z, 0, p.len * 0.5f, 0 );
	}
	if ( pos.x < MIN_X + r ) { pos.x = MIN_X + r; if ( vel.x < 0 ) vel.x *= -0.3f; hit = true; }
	if ( pos.x > MAX_X - r ) { pos.x = MAX_X - r; if ( vel.x > 0 ) vel.x *= -0.3f; hit = true; }
	if ( pos.z < MIN_Z + r ) { pos.z = MIN_Z + r; if ( vel.z < 0 ) vel.z *= -0.3f; hit = true; }
	if ( pos.z > MAX_Z - r ) { pos.z = MAX_Z - r; if ( vel.z > 0 ) vel.z *= -0.3f; hit = true; }
	return hit;
}

bool CollideBox( Vec3 &pos, Vec3 &vel, float r, float cx, float cz, float ang, float hx, float hz )
{
	return PushCircle( pos, vel, r, cx, cz, ang, hx, hz );
}

bool SolidAt( const Vec3 &p, float r )
{
	Build();
	if ( p.x < MIN_X - 1 || p.x > MAX_X + 1 || p.z < MIN_Z - 3 || p.z > MAX_Z + 1 ) return true;
	for ( const PlayaPiece &q : s_pieces )
	{
		if ( q.kind == PK_SANDBAG || q.kind == PK_ROCK_S ) continue;   // low: things fly over them
		if ( PieceDist( q, p.x, p.z ) < r ) return true;
	}
	return false;
}

bool LineFree( const Vec3 &a, const Vec3 &b )
{
	BuildGrid();
	Vec3 d = b - a;
	d.y = 0;
	float l = Len2D( d );
	if ( l < 0.01f ) return true;
	int steps = (int)( l / 0.25f ) + 1;
	for ( int k = 1; k <= steps; k++ )
	{
		float t = (float)k / steps;
		if ( t * l < 0.45f ) continue;   // a chair touching a wall still starts from a blocked cell
		int c = CellOf( a.x + d.x * t, a.z + d.z * t );
		if ( Blocked( c ) ) return false;
	}
	return true;
}

Vec3 Steer( const Vec3 &from, const Vec3 &to )
{
	BuildGrid();
	if ( LineFree( from, to ) ) return to;
	int a = NearestFree( CellOf( from.x, from.z ) ), b = NearestFree( CellOf( to.x, to.z ) );
	if ( a < 0 || b < 0 ) return to;
	static std::vector<int> path;
	if ( !AStar( a, b, path ) || path.size() < 2 ) return to;
	// the farthest point of the path that can be reached in a straight line
	Vec3 best = CellCentre( path[1] );
	int last = (int)path.size() - 1;
	int lim = last < 60 ? last : 60;
	for ( int k = lim; k >= 1; k-- )
	{
		Vec3 q = CellCentre( path[k] );
		if ( LineFree( from, q ) ) { best = q; break; }
	}
	if ( lim == last && LineFree( from, to ) ) return to;
	return best;
}

Vec3 FreeNear( const Vec3 &p )
{
	BuildGrid();
	int c = CellOf( Clampf( p.x, MIN_X + 1, MAX_X - 1 ), Clampf( p.z, MIN_Z + 1, MAX_Z - 1 ) );
	if ( c >= 0 && !s_block[c] ) return Vec3( Clampf( p.x, MIN_X + 1, MAX_X - 1 ), 0, Clampf( p.z, MIN_Z + 1, MAX_Z - 1 ) );
	int f = NearestFree( c );
	return f >= 0 ? CellCentre( f ) : p;
}
}
