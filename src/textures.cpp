#include "textures.h"
#include "mathx.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>

namespace
{
struct Vec3c { float r, g, b; };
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

}
void TexImageMips( int w, int h, const uint8_t *px )
{
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px );
	std::vector<uint8_t> a, b;
	const uint8_t *src = px;
	int level = 0;
	while ( w > 1 || h > 1 )
	{
		int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
		b.resize( (size_t)nw * nh * 4 );
		for ( int y = 0; y < nh; y++ )
		{
			const uint8_t *r0 = src + (size_t)( y * 2 < h ? y * 2 : h - 1 ) * w * 4, *r1 = src + (size_t)( y * 2 + 1 < h ? y * 2 + 1 : h - 1 ) * w * 4;
			uint8_t *d = &b[(size_t)y * nw * 4];
			for ( int x = 0; x < nw; x++, d += 4 )
			{
				int x0 = x * 2 < w ? x * 2 : w - 1, x1 = x * 2 + 1 < w ? x * 2 + 1 : w - 1;
				for ( int c = 0; c < 4; c++ ) d[c] = (uint8_t)( ( r0[x0 * 4 + c] + r0[x1 * 4 + c] + r1[x0 * 4 + c] + r1[x1 * 4 + c] + 2 ) >> 2 );
			}
		}
		level++;
		glTexImage2D( GL_TEXTURE_2D, level, GL_RGBA, nw, nh, 0, GL_RGBA, GL_UNSIGNED_BYTE, b.data() );
		a.swap( b );
		src = a.data();
		w = nw; h = nh;
	}
}

namespace
{
static GLuint Upload( const Img &img )
{
	GLuint t;
	glGenTextures( 1, &t );
	glBindTexture( GL_TEXTURE_2D, t );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT );
	TexImageMips( img.n, img.n, img.px.data() );
	return t;
}
}

// image made by tools/modelconv.py from modelos/texturas/<name>.jpg|png
static GLuint LoadFile( const char *name )
{
	char path[256];
	snprintf( path, sizeof( path ), "/app0/assets/models/tex_%s.ctex", name );
	FILE *f = fopen( path, "rb" );
	if ( !f ) return 0;
	char magic[4];
	uint32_t wh[2];
	if ( fread( magic, 1, 4, f ) != 4 || memcmp( magic, "CTEX", 4 ) || fread( wh, 4, 2, f ) != 2 || wh[0] > 4096 || wh[1] > 4096 ) { fclose( f ); return 0; }
	std::vector<uint8_t> px( (size_t)wh[0] * wh[1] * 4 );
	size_t got = fread( px.data(), 1, px.size(), f );
	fclose( f );
	if ( got != px.size() ) return 0;
	GLuint t;
	glGenTextures( 1, &t );
	glBindTexture( GL_TEXTURE_2D, t );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT );
	TexImageMips( (int)wh[0], (int)wh[1], px.data() );
	return t;
}

GLuint LoadTexFile( const char *name ) { return LoadFile( name ); }

static void LoadFiles( Textures &t );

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
	{	// parquet courts for basketball and volleyball (same 28 x 16 m as the field)
		for ( int kind = 0; kind < 2; kind++ )
		{
			Img im( 1024 );
			const int N = 1024;
			for ( int y = 0; y < N; y++ )
				for ( int x = 0; x < N; x++ )
				{
					float mx = x / (float)N * 28.0f, my = y / (float)N * 16.0f;
					int plank = (int)( my / 0.25f );
					float off = ( plank * 0.37f ) - floorf( plank * 0.37f );
					float along = mx / 2.0f + off;
					float seam = ( along - floorf( along ) ) < 0.01f || ( my / 0.25f - plank ) < 0.04f ? 0.75f : 1.0f;
					float n = Fbm( x / 40.0f, y / 4.0f, 25 ) * 0.12f + Hash( plank, (int)along ) * 0.08f;
					float r = ( 0.78f + n ) * seam, g = ( 0.56f + n * 0.8f ) * seam, b = ( 0.34f + n * 0.5f ) * seam;
					if ( kind == 1 ) { r *= 1.05f; g *= 1.08f; b *= 1.1f; }
					float lw = 0.06f;
					bool line = mx < 0.5f + lw && mx > 0.5f - lw;
					line |= mx > 27.5f - lw && mx < 27.5f + lw;
					line |= my < 0.5f + lw && my > 0.5f - lw;
					line |= my > 15.5f - lw && my < 15.5f + lw;
					line |= fabsf( mx - 14.0f ) < lw;
					bool paint = false;
					if ( kind == 0 )
					{
						float dc = sqrtf( ( mx - 14 ) * ( mx - 14 ) + ( my - 8 ) * ( my - 8 ) );
						line |= fabsf( dc - 1.8f ) < lw;
						for ( int side = 0; side < 2; side++ )
						{
							float hx = side ? 26.4f : 1.6f;                 // hoops at x = +-12.4 m
							float gx = side ? 28.0f - mx : mx;
							float dh = sqrtf( ( mx - hx ) * ( mx - hx ) + ( my - 8 ) * ( my - 8 ) );
							if ( fabsf( dh - 6.75f ) < lw && gx > 1.6f ) line = true;
							if ( gx < 5.8f && fabsf( my - 8 ) < 2.45f ) paint = true;
							if ( ( fabsf( gx - 5.8f ) < lw && fabsf( my - 8 ) < 2.45f ) || ( fabsf( fabsf( my - 8 ) - 2.45f ) < lw && gx < 5.8f ) ) line = true;
						}
					}
					else
					{
						line |= fabsf( mx - 11.0f ) < lw || fabsf( mx - 17.0f ) < lw;   // attack lines 3 m from the net
						if ( mx > 11.0f && mx < 17.0f ) paint = true;
					}
					if ( paint ) { r = r * 0.55f + ( kind ? 0.1f : 0.35f ); g = g * 0.55f + ( kind ? 0.25f : 0.08f ); b = b * 0.55f + ( kind ? 0.45f : 0.05f ); }
					if ( line ) { r = 0.95f; g = 0.95f; b = 0.92f; }
					im.Set( x, y, r, g, b );
				}
			if ( kind == 0 ) courtBasket = Upload( im ); else courtVolley = Upload( im );
		}
	}
	{	// balls: basketball (orange with seams), volleyball (white/yellow/blue panels), handball (blue/white)
		Img bb( 256 ), vb( 256 ), hb( 256 );
		for ( int y = 0; y < 256; y++ )
			for ( int x = 0; x < 256; x++ )
			{
				float u = x / 256.0f, v = y / 256.0f;
				float n = Rnd() * 0.05f;
				bool seam = fabsf( v - 0.5f ) < 0.012f || fabsf( fmodf( u * 4.0f, 1.0f ) - 0.5f ) < 0.02f
							|| fabsf( sinf( u * 6.2831f * 2 ) * 0.25f + 0.5f - v ) < 0.012f;
				if ( seam ) bb.Set( x, y, 0.08f, 0.05f, 0.03f ); else bb.Set( x, y, 0.92f + n, 0.42f + n, 0.1f );
				int band = (int)( v * 6 ) % 3;
				bool vseam = fabsf( v * 6 - floorf( v * 6 + 0.5f ) ) < 0.05f;
				Vec3c c = band == 0 ? Vec3c{ 0.95f, 0.95f, 0.92f } : band == 1 ? Vec3c{ 1.0f, 0.82f, 0.15f } : Vec3c{ 0.15f, 0.35f, 0.85f };
				if ( vseam ) vb.Set( x, y, 0.4f, 0.4f, 0.4f ); else vb.Set( x, y, c.r + n, c.g + n, c.b + n );
				bool stripe = ( (int)( u * 8 ) + (int)( v * 4 ) ) & 1;
				if ( stripe ) hb.Set( x, y, 0.1f, 0.3f, 0.85f ); else hb.Set( x, y, 0.95f, 0.95f, 0.95f );
			}
		ballBasket = Upload( bb );
		ballVolley = Upload( vb );
		ballHand = Upload( hb );
	}
	{	// city building windows (for the rooftop skyline)
		Img im( 128 );
		for ( int y = 0; y < 128; y++ )
			for ( int x = 0; x < 128; x++ )
			{
				bool win = ( x % 16 ) > 3 && ( x % 16 ) < 13 && ( y % 16 ) > 4 && ( y % 16 ) < 12;
				float lit = Hash( x / 16, y / 16 ) > 0.45f ? 1.0f : 0.25f;
				if ( win ) im.Set( x, y, 1.0f * lit, 0.85f * lit, 0.55f * lit ); else im.Set( x, y, 0.12f, 0.13f, 0.16f );
			}
		windows = Upload( im );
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
	LoadFiles( *this );
}

static void LoadFiles( Textures &t )
{
	if ( GLuint x = LoadFile( "basket" ) ) { t.courtBasket = x; t.basketFromFile = true; }
	if ( GLuint x = LoadFile( "hielo_hockey" ) ) { t.ice = x; t.iceFromFile = true; }
	t.adoquin = LoadFile( "adoquin_plaza" );
	t.acera = LoadFile( "acera" );
	t.calle = LoadFile( "calle" );
	t.grama = LoadFile( "grama" );
	t.futbol = LoadFile( "cancha_futbol" );
	t.tierra = LoadFile( "tierra_sendero" );
	t.agua = LoadFile( "agua" );
	t.pisoAzotea = LoadFile( "piso_azotea" );
	t.grava = LoadFile( "grava" );
	t.letrero = LoadFile( "letrero" );
	t.balonmano = LoadFile( "cancha_balonmano" );
	t.pisoOficina = LoadFile( "piso_oficina" );
	t.paredOficina = LoadFile( "pared_oficina" );
	t.techoOficina = LoadFile( "techo_oficina" );
	t.quemado = LoadFile( "cancha_quemado" );
	t.pisoCafe = LoadFile( "piso_cafeteria" );
	t.paredCafe = LoadFile( "pared_cafeteria" );
	t.menuCafe = LoadFile( "menu_cafe" );
	t.carrera = LoadFile( "cancha_carrera" );
	t.pisoParking = LoadFile( "piso_estacionamiento" );
	t.paredParking = LoadFile( "pared_estacionamiento" );
	t.techoParking = LoadFile( "techo_estacionamiento" );
	t.royale = LoadFile( "cancha_royale" );
	t.pisoServer = LoadFile( "piso_servidores" );
	t.paredServer = LoadFile( "pared_servidores" );
	t.techoServer = LoadFile( "techo_servidores" );
	t.bolos = LoadFile( "cancha_bolos" );
	t.alfombraBolera = LoadFile( "alfombra_bolera" );
	t.paredBolera = LoadFile( "pared_bolera" );
	t.techoBolera = LoadFile( "techo_bolera" );
	t.letreroBolera = LoadFile( "letrero_bolera" );
	t.arena = LoadFile( "arena" );
	t.mar = LoadFile( "mar" );
	t.hieloTrampa = LoadFile( "hielo_trampa" );
	if ( GLuint x = LoadFile( "cancha_voleibol" ) ) t.courtVolley = x;
}
