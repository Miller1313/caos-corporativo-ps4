#include "textures.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <vector>

namespace
{
struct Img
{
	int n;
	std::vector<uint8_t> px;
	explicit Img( int size ) : n( size ), px( size * size * 4, 255 ) {}
	void Set( int x, int y, float r, float g, float b )
	{
		uint8_t *p = &px[( ( y & ( n - 1 ) ) * n + ( x & ( n - 1 ) ) ) * 4];
		p[0] = (uint8_t)( r < 0 ? 0 : r > 1 ? 255 : r * 255 );
		p[1] = (uint8_t)( g < 0 ? 0 : g > 1 ? 255 : g * 255 );
		p[2] = (uint8_t)( b < 0 ? 0 : b > 1 ? 255 : b * 255 );
		p[3] = 255;
	}
};

// cheap repeatable noise
static uint32_t s_seed = 12345;
static float Rnd() { s_seed = s_seed * 1664525u + 1013904223u; return ( s_seed >> 8 ) / 16777216.0f; }

static float Hash( int x, int y ) { uint32_t h = (uint32_t)( x * 374761393 + y * 668265263 ); h = ( h ^ ( h >> 13 ) ) * 1274126177u; return ( h ^ ( h >> 16 ) ) / 4294967296.0f; }
static float ValueNoise( float x, float y, int period )
{
	int xi = (int)floorf( x ), yi = (int)floorf( y );
	float fx = x - xi, fy = y - yi;
	fx = fx * fx * ( 3 - 2 * fx ); fy = fy * fy * ( 3 - 2 * fy );
	auto h = [&]( int a, int b ) { return Hash( ( ( a % period ) + period ) % period, ( ( b % period ) + period ) % period ); };
	float a = h( xi, yi ), b = h( xi + 1, yi ), c = h( xi, yi + 1 ), d = h( xi + 1, yi + 1 );
	return ( a + ( b - a ) * fx ) + ( ( c + ( d - c ) * fx ) - ( a + ( b - a ) * fx ) ) * fy;
}
static float Fbm( float x, float y, int period )
{
	float s = 0, a = 0.5f;
	for ( int o = 0; o < 4; o++ ) { s += ValueNoise( x, y, period ) * a; x *= 2; y *= 2; period *= 2; a *= 0.5f; }
	return s;
}

static GLuint Upload( const Img &img )
{
	GLuint t;
	glGenTextures( 1, &t );
	glBindTexture( GL_TEXTURE_2D, t );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, img.n, img.n, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data() );
	glGenerateMipmap( GL_TEXTURE_2D );
	return t;
}
}

void Textures::Create()
{
	{	// plain white (objects coloured only by tint)
		Img im( 64 );
		white = Upload( im );
	}
	{	// polished office floor tiles, 1 tile per texture repeat
		Img im( 256 );
		for ( int y = 0; y < 256; y++ )
			for ( int x = 0; x < 256; x++ )
			{
				float n = Fbm( x / 32.0f, y / 32.0f, 8 ) * 0.10f;
				bool grout = ( x % 128 ) < 3 || ( y % 128 ) < 3;
				float base = ( ( x / 128 + y / 128 ) & 1 ) ? 0.80f : 0.74f;
				float c = grout ? 0.45f : base + n - 0.05f;
				im.Set( x, y, c, c * 0.98f, c * 0.95f );
			}
		floorTile = Upload( im );
	}
	{	// green office carpet with field lines. The carpet plane maps 0..1 across the whole field.
		Img im( 1024 );
		const int N = 1024;
		for ( int y = 0; y < N; y++ )
			for ( int x = 0; x < N; x++ )
			{
				float u = x / (float)N, v = y / (float)N;               // u along length (28 m), v across (16 m)
				float stripe = ( ( x / 64 ) & 1 ) ? 0.04f : 0.0f;
				float n = Fbm( x / 6.0f, y / 6.0f, 171 ) * 0.10f;
				float r = 0.13f + n + stripe * 0.5f, g = 0.42f + n + stripe, b = 0.16f + n * 0.5f;
				float mx = u * 28.0f, my = v * 16.0f;                     // metres
				float lw = 0.09f;
				bool line = false;
				if ( mx < 0.5f + lw && mx > 0.5f - lw ) line = true;
				if ( mx > 27.5f - lw && mx < 27.5f + lw ) line = true;
				if ( my < 0.5f + lw && my > 0.5f - lw ) line = true;
				if ( my > 15.5f - lw && my < 15.5f + lw ) line = true;
				if ( fabsf( mx - 14.0f ) < lw ) line = true;
				float dc = sqrtf( ( mx - 14 ) * ( mx - 14 ) + ( my - 8 ) * ( my - 8 ) );
				if ( fabsf( dc - 2.6f ) < lw ) line = true;
				if ( dc < 0.18f ) line = true;
				for ( int side = 0; side < 2; side++ )
				{
					float gx = side ? 27.5f - mx : mx - 0.5f;               // distance from goal line
					if ( gx > -lw && gx < 4.0f + lw && fabsf( my - 8 ) < 4.5f + lw )
					{
						if ( fabsf( gx - 4.0f ) < lw && fabsf( my - 8 ) < 4.5f ) line = true;
						if ( fabsf( fabsf( my - 8 ) - 4.5f ) < lw && gx < 4.0f ) line = true;
					}
				}
				if ( line ) { r = 0.92f; g = 0.93f; b = 0.90f; }
				im.Set( x, y, r, g, b );
			}
		carpet = Upload( im );
	}
	{	// office ice rink for hockey: same size as the field, red centre line, blue lines, goal creases
		Img im( 1024 );
		const int N = 1024;
		for ( int y = 0; y < N; y++ )
			for ( int x = 0; x < N; x++ )
			{
				float mx = x / (float)N * 28.0f, my = y / (float)N * 16.0f;
				float n = Fbm( x / 24.0f, y / 24.0f, 43 ) * 0.06f;
				float r = 0.86f + n, g = 0.92f + n, b = 0.97f;
				if ( fabsf( mx - 14.0f ) < 0.15f ) { r = 0.85f; g = 0.15f; b = 0.15f; }
				if ( fabsf( mx - 9.0f ) < 0.15f || fabsf( mx - 19.0f ) < 0.15f ) { r = 0.15f; g = 0.35f; b = 0.85f; }
				float dc = sqrtf( ( mx - 14 ) * ( mx - 14 ) + ( my - 8 ) * ( my - 8 ) );
				if ( fabsf( dc - 2.2f ) < 0.08f ) { r = 0.15f; g = 0.35f; b = 0.85f; }
				for ( int side = 0; side < 2; side++ )
				{
					float gx = side ? 28.0f - mx : mx, gy = my - 8;
					if ( gx * gx + gy * gy < 2.4f * 2.4f ) { r = r * 0.6f + 0.15f; g = g * 0.6f + 0.25f; b = 0.95f; }
				}
				if ( mx < 0.12f || mx > 27.88f ) { r = 0.85f; g = 0.15f; b = 0.15f; }
				im.Set( x, y, r, g, b );
			}
		ice = Upload( im );
	}
	{	// warm wood for desks
		Img im( 256 );
		for ( int y = 0; y < 256; y++ )
			for ( int x = 0; x < 256; x++ )
			{
				float g = Fbm( x / 64.0f, y / 4.0f, 4 );
				float ring = 0.5f + 0.5f * sinf( ( y / 256.0f * 18.0f + g * 6.0f ) * 3.14159f );
				float c = 0.55f + ring * 0.18f;
				im.Set( x, y, c * 0.85f, c * 0.55f, c * 0.32f );
			}
		wood = Upload( im );
	}
	{	// woven fabric for seats (grey; the team colour is the tint)
		Img im( 128 );
		for ( int y = 0; y < 128; y++ )
			for ( int x = 0; x < 128; x++ )
			{
				float w = ( ( x / 2 + y / 2 ) & 1 ) ? 0.86f : 0.74f;
				float n = Rnd() * 0.08f;
				float c = w + n;
				im.Set( x, y, c, c, c );
			}
		fabric = Upload( im );
	}
	{	// football: white with dark patches (sphere uv)
		Img im( 256 );
		for ( int y = 0; y < 256; y++ )
			for ( int x = 0; x < 256; x++ )
			{
				float u = x / 256.0f * 10.0f, v = y / 256.0f * 5.0f;
				float fu = u - floorf( u ) - 0.5f, fv = v - floorf( v ) - 0.5f;
				bool dark = ( ( (int)floorf( u ) + (int)floorf( v ) ) & 1 ) && ( fu * fu + fv * fv < 0.12f );
				float c = dark ? 0.08f : 0.95f;
				im.Set( x, y, c, c, c );
			}
		ball = Upload( im );
	}
	{	// office wall: soft plaster with a darker baseboard band at the bottom of each repeat
		Img im( 256 );
		for ( int y = 0; y < 256; y++ )
			for ( int x = 0; x < 256; x++ )
			{
				float n = Fbm( x / 16.0f, y / 16.0f, 16 ) * 0.06f;
				float c = 0.86f + n;
				im.Set( x, y, c, c * 0.96f, c * 0.90f );
			}
		wall = Upload( im );
	}
	{	// ceiling tiles
		Img im( 128 );
		for ( int y = 0; y < 128; y++ )
			for ( int x = 0; x < 128; x++ )
			{
				bool edge = ( x % 64 ) < 2 || ( y % 64 ) < 2;
				float c = edge ? 0.55f : 0.90f - Rnd() * 0.05f;
				im.Set( x, y, c, c, c );
			}
		ceiling = Upload( im );
	}
	{	// brushed metal
		Img im( 128 );
		for ( int y = 0; y < 128; y++ )
		{
			float row = Rnd() * 0.08f;
			for ( int x = 0; x < 128; x++ )
			{
				float c = 0.78f + row + Rnd() * 0.03f;
				im.Set( x, y, c, c, c * 1.02f );
			}
		}
		metal = Upload( im );
	}
	{	// window glass: sky gradient
		Img im( 64 );
		for ( int y = 0; y < 64; y++ )
			for ( int x = 0; x < 64; x++ )
			{
				float t = y / 64.0f;
				im.Set( x, y, 0.55f + t * 0.3f, 0.72f + t * 0.2f, 0.95f );
			}
		glass = Upload( im );
	}
}
