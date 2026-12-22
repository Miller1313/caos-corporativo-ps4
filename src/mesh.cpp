#include "mesh.h"

static void Quad( MeshData &d, Vec3 a, Vec3 b, Vec3 c, Vec3 e, Vec3 n, float uw, float vh )
{
	uint16_t base = (uint16_t)d.v.size();
	d.v.push_back( { a.x, a.y, a.z, n.x, n.y, n.z, 0, vh } );
	d.v.push_back( { b.x, b.y, b.z, n.x, n.y, n.z, uw, vh } );
	d.v.push_back( { c.x, c.y, c.z, n.x, n.y, n.z, uw, 0 } );
	d.v.push_back( { e.x, e.y, e.z, n.x, n.y, n.z, 0, 0 } );
	uint16_t idx[6] = { base, (uint16_t)( base + 1 ), (uint16_t)( base + 2 ), base, (uint16_t)( base + 2 ), (uint16_t)( base + 3 ) };
	d.i.insert( d.i.end(), idx, idx + 6 );
}

void MeshData::AddBox( float sx, float sy, float sz, float s )
{
	float x = sx * 0.5f, y = sy * 0.5f, z = sz * 0.5f;
	Quad( *this, { -x, -y, z }, { x, -y, z }, { x, y, z }, { -x, y, z }, { 0, 0, 1 }, sx * s, sy * s );
	Quad( *this, { x, -y, -z }, { -x, -y, -z }, { -x, y, -z }, { x, y, -z }, { 0, 0, -1 }, sx * s, sy * s );
	Quad( *this, { x, -y, z }, { x, -y, -z }, { x, y, -z }, { x, y, z }, { 1, 0, 0 }, sz * s, sy * s );
	Quad( *this, { -x, -y, -z }, { -x, -y, z }, { -x, y, z }, { -x, y, -z }, { -1, 0, 0 }, sz * s, sy * s );
	Quad( *this, { -x, y, z }, { x, y, z }, { x, y, -z }, { -x, y, -z }, { 0, 1, 0 }, sx * s, sz * s );
	Quad( *this, { -x, -y, -z }, { x, -y, -z }, { x, -y, z }, { -x, -y, z }, { 0, -1, 0 }, sx * s, sz * s );
}

void MeshData::AddPlane( float sx, float sz, float uvx, float uvz )
{
	float x = sx * 0.5f, z = sz * 0.5f;
	Quad( *this, { -x, 0, z }, { x, 0, z }, { x, 0, -z }, { -x, 0, -z }, { 0, 1, 0 }, uvx, uvz );
}

void MeshData::AddCylinder( float r, float h, int seg, bool caps )
{
	uint16_t base = (uint16_t)v.size();
	for ( int s = 0; s <= seg; s++ )
	{
		float a = 6.2831853f * s / seg, c = cosf( a ), sn = sinf( a );
		float u = (float)s / seg;
		v.push_back( { r * c, 0, r * sn, c, 0, sn, u, 1 } );
		v.push_back( { r * c, h, r * sn, c, 0, sn, u, 0 } );
	}
	for ( int s = 0; s < seg; s++ )
	{
		uint16_t a = (uint16_t)( base + s * 2 );
		uint16_t idx[6] = { a, (uint16_t)( a + 1 ), (uint16_t)( a + 3 ), a, (uint16_t)( a + 3 ), (uint16_t)( a + 2 ) };
		i.insert( i.end(), idx, idx + 6 );
	}
	if ( !caps ) return;
	for ( int top = 0; top < 2; top++ )
	{
		float y = top ? h : 0, ny = top ? 1.0f : -1.0f;
		uint16_t center = (uint16_t)v.size();
		v.push_back( { 0, y, 0, 0, ny, 0, 0.5f, 0.5f } );
		for ( int s = 0; s <= seg; s++ )
		{
			float a = 6.2831853f * s / seg, c = cosf( a ), sn = sinf( a );
			v.push_back( { r * c, y, r * sn, 0, ny, 0, 0.5f + 0.5f * c, 0.5f + 0.5f * sn } );
		}
		for ( int s = 0; s < seg; s++ )
		{
			uint16_t a = (uint16_t)( center + 1 + s ), b = (uint16_t)( a + 1 );
			if ( top ) { i.push_back( center ); i.push_back( b ); i.push_back( a ); }
			else { i.push_back( center ); i.push_back( a ); i.push_back( b ); }
		}
	}
}

void MeshData::AddSphere( float r, int rings, int seg )
{
	uint16_t base = (uint16_t)v.size();
	for ( int y = 0; y <= rings; y++ )
	{
		float t = 3.14159265f * y / rings, st = sinf( t ), ct = cosf( t );
		for ( int s = 0; s <= seg; s++ )
		{
			float a = 6.2831853f * s / seg;
			float nx = st * cosf( a ), nz = st * sinf( a );
			v.push_back( { r * nx, r * ct, r * nz, nx, ct, nz, (float)s / seg, (float)y / rings } );
		}
	}
	for ( int y = 0; y < rings; y++ )
		for ( int s = 0; s < seg; s++ )
		{
			uint16_t a = (uint16_t)( base + y * ( seg + 1 ) + s ), b = (uint16_t)( a + seg + 1 );
			uint16_t idx[6] = { a, (uint16_t)( a + 1 ), b, (uint16_t)( a + 1 ), (uint16_t)( b + 1 ), b };
			i.insert( i.end(), idx, idx + 6 );
		}
}

void MeshData::Transform( const Mat4 &m, size_t from )
{
	for ( size_t k = from; k < v.size(); k++ )
	{
		Vertex &p = v[k];
		float x = p.px, y = p.py, z = p.pz;
		p.px = m.m[0] * x + m.m[4] * y + m.m[8] * z + m.m[12];
		p.py = m.m[1] * x + m.m[5] * y + m.m[9] * z + m.m[13];
		p.pz = m.m[2] * x + m.m[6] * y + m.m[10] * z + m.m[14];
		Vec3 n = Norm( Vec3( m.m[0] * p.nx + m.m[4] * p.ny + m.m[8] * p.nz,
							 m.m[1] * p.nx + m.m[5] * p.ny + m.m[9] * p.nz,
							 m.m[2] * p.nx + m.m[6] * p.ny + m.m[10] * p.nz ) );
		p.nx = n.x; p.ny = n.y; p.nz = n.z;
	}
}

void Mesh::Upload( const MeshData &d )
{
	glGenBuffers( 1, &vb );
	glBindBuffer( GL_ARRAY_BUFFER, vb );
	glBufferData( GL_ARRAY_BUFFER, (GLsizeiptr)( d.v.size() * sizeof( Vertex ) ), d.v.data(), GL_STATIC_DRAW );
	glGenBuffers( 1, &ib );
	glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, ib );
	glBufferData( GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)( d.i.size() * sizeof( uint16_t ) ), d.i.data(), GL_STATIC_DRAW );
	count = (GLsizei)d.i.size();
}
