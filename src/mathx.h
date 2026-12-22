// Small vector / matrix helpers. Matrices are column-major, as OpenGL expects.
#pragma once
#include <math.h>

struct Vec3
{
	float x, y, z;
	Vec3() : x( 0 ), y( 0 ), z( 0 ) {}
	Vec3( float a, float b, float c ) : x( a ), y( b ), z( c ) {}
	Vec3 operator+( const Vec3 &o ) const { return Vec3( x + o.x, y + o.y, z + o.z ); }
	Vec3 operator-( const Vec3 &o ) const { return Vec3( x - o.x, y - o.y, z - o.z ); }
	Vec3 operator*( float s ) const { return Vec3( x * s, y * s, z * s ); }
	Vec3 &operator+=( const Vec3 &o ) { x += o.x; y += o.y; z += o.z; return *this; }
	Vec3 &operator-=( const Vec3 &o ) { x -= o.x; y -= o.y; z -= o.z; return *this; }
	Vec3 &operator*=( float s ) { x *= s; y *= s; z *= s; return *this; }
};

static inline float Dot( const Vec3 &a, const Vec3 &b ) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 Cross( const Vec3 &a, const Vec3 &b ) { return Vec3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x ); }
static inline float Len( const Vec3 &a ) { return sqrtf( Dot( a, a ) ); }
static inline float Len2D( const Vec3 &a ) { return sqrtf( a.x * a.x + a.z * a.z ); }
static inline Vec3 Norm( const Vec3 &a ) { float l = Len( a ); return l > 1e-6f ? a * ( 1.0f / l ) : Vec3( 0, 0, 0 ); }
static inline float Clampf( float v, float a, float b ) { return v < a ? a : ( v > b ? b : v ); }
static inline float Lerpf( float a, float b, float t ) { return a + ( b - a ) * t; }
static inline Vec3 LerpV( const Vec3 &a, const Vec3 &b, float t ) { return a + ( b - a ) * t; }
static inline float WrapAngle( float a ) { while ( a > 3.14159265f ) a -= 6.2831853f; while ( a < -3.14159265f ) a += 6.2831853f; return a; }

struct Mat4
{
	float m[16];
	static Mat4 Identity() { Mat4 r = { { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 } }; return r; }
};

static inline Mat4 Mul( const Mat4 &a, const Mat4 &b )
{
	Mat4 r;
	for ( int c = 0; c < 4; c++ )
		for ( int row = 0; row < 4; row++ )
		{
			float v = 0;
			for ( int k = 0; k < 4; k++ ) v += a.m[k * 4 + row] * b.m[c * 4 + k];
			r.m[c * 4 + row] = v;
		}
	return r;
}

static inline Mat4 Translate( float x, float y, float z )
{
	Mat4 r = Mat4::Identity(); r.m[12] = x; r.m[13] = y; r.m[14] = z; return r;
}
static inline Mat4 Translate( const Vec3 &p ) { return Translate( p.x, p.y, p.z ); }

static inline Mat4 Scale( float x, float y, float z )
{
	Mat4 r = Mat4::Identity(); r.m[0] = x; r.m[5] = y; r.m[10] = z; return r;
}

static inline Mat4 RotY( float a )
{
	float c = cosf( a ), s = sinf( a );
	Mat4 r = { { c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1 } };
	return r;
}
static inline Mat4 RotX( float a )
{
	float c = cosf( a ), s = sinf( a );
	Mat4 r = { { 1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1 } };
	return r;
}
static inline Mat4 RotZ( float a )
{
	float c = cosf( a ), s = sinf( a );
	Mat4 r = { { c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 } };
	return r;
}

static inline Mat4 RotAxis( const Vec3 &axis, float a )
{
	Vec3 u = Norm( axis );
	float c = cosf( a ), s = sinf( a ), t = 1 - c;
	Mat4 r = { { t * u.x * u.x + c, t * u.x * u.y + s * u.z, t * u.x * u.z - s * u.y, 0,
				 t * u.x * u.y - s * u.z, t * u.y * u.y + c, t * u.y * u.z + s * u.x, 0,
				 t * u.x * u.z + s * u.y, t * u.y * u.z - s * u.x, t * u.z * u.z + c, 0,
				 0, 0, 0, 1 } };
	return r;
}

static inline Mat4 Perspective( float fovY, float aspect, float zn, float zf )
{
	float f = 1.0f / tanf( fovY * 0.5f );
	Mat4 r = { { f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, ( zf + zn ) / ( zn - zf ), -1, 0, 0, 2 * zf * zn / ( zn - zf ), 0 } };
	return r;
}

static inline Mat4 Ortho( float l, float r, float b, float t, float n, float f )
{
	Mat4 o = Mat4::Identity();
	o.m[0] = 2 / ( r - l ); o.m[5] = 2 / ( t - b ); o.m[10] = -2 / ( f - n );
	o.m[12] = -( r + l ) / ( r - l ); o.m[13] = -( t + b ) / ( t - b ); o.m[14] = -( f + n ) / ( f - n );
	return o;
}

static inline Mat4 LookAt( const Vec3 &eye, const Vec3 &at, const Vec3 &up )
{
	Vec3 f = Norm( at - eye ), s = Norm( Cross( f, up ) ), u = Cross( s, f );
	Mat4 r = { { s.x, u.x, -f.x, 0, s.y, u.y, -f.y, 0, s.z, u.z, -f.z, 0,
				 -Dot( s, eye ), -Dot( u, eye ), Dot( f, eye ), 1 } };
	return r;
}
