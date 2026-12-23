#include "ui.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ps4gl.h"

UI g_ui;

static uint32_t NextCodepoint( const char *&s )
{
	const unsigned char *p = (const unsigned char *)s;
	uint32_t c = *p;
	int n = 0;
	if ( c < 0x80 ) n = 1;
	else if ( ( c & 0xE0 ) == 0xC0 ) { c &= 0x1F; n = 2; }
	else if ( ( c & 0xF0 ) == 0xE0 ) { c &= 0x0F; n = 3; }
	else { c &= 0x07; n = 4; }
	for ( int i = 1; i < n; i++ )
	{
		if ( ( p[i] & 0xC0 ) != 0x80 ) { s += i; return '?'; }
		c = ( c << 6 ) | ( p[i] & 0x3F );
	}
	s += n;
	return c;
}

bool UI::Init( const char *fontPath, const unsigned char *vs, size_t vsSize, const unsigned char *ps, size_t psSize )
{
	FILE *f = fopen( fontPath, "rb" );
	if ( !f ) { ps4glLog( "caos: font missing %s", fontPath ); return false; }
	char magic[4];
	uint16_t hdr[6];
	if ( fread( magic, 1, 4, f ) != 4 || memcmp( magic, "CFNT", 4 ) || fread( hdr, 2, 6, f ) != 6 ) { fclose( f ); return false; }
	m_size = hdr[0]; m_line = hdr[1]; m_asc = hdr[2]; m_aw = hdr[3]; m_ah = hdr[4];
	m_glyphs.resize( hdr[5] );
	for ( auto &g : m_glyphs )
	{
		uint8_t raw[18];
		if ( fread( raw, 1, 18, f ) != 18 ) break;
		memcpy( &g.cp, raw, 4 );
		memcpy( &g.x, raw + 4, 2 ); memcpy( &g.y, raw + 6, 2 ); memcpy( &g.w, raw + 8, 2 ); memcpy( &g.h, raw + 10, 2 );
		memcpy( &g.ox, raw + 12, 2 ); memcpy( &g.oy, raw + 14, 2 ); memcpy( &g.adv, raw + 16, 2 );
	}
	std::vector<uint8_t> alpha( (size_t)m_aw * m_ah ), rgba( (size_t)m_aw * m_ah * 4 );
	size_t got = fread( alpha.data(), 1, alpha.size(), f );
	fclose( f );
	if ( got != alpha.size() ) return false;
	for ( size_t i = 0; i < alpha.size(); i++ ) { rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = alpha[i]; }
	for ( auto &g : m_glyphs ) if ( g.cp < 128 ) m_ascii[g.cp] = &g;

	glGenTextures( 1, &m_tex );
	glBindTexture( GL_TEXTURE_2D, m_tex );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, m_aw, m_ah, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data() );
	glGenerateMipmap( GL_TEXTURE_2D );

	m_prog = glCreateProgram();
	GLuint s1 = glCreateShader( GL_VERTEX_SHADER ), s2 = glCreateShader( GL_FRAGMENT_SHADER );
	glShaderBinary( 1, &s1, 0, vs, (GLsizei)vsSize );
	glShaderBinary( 1, &s2, 0, ps, (GLsizei)psSize );
	glAttachShader( m_prog, s1 );
	glAttachShader( m_prog, s2 );
	glLinkProgram( m_prog );
	m_aPos = glGetAttribLocation( m_prog, "a_pos" );
	m_aUv = glGetAttribLocation( m_prog, "a_uv" );
	m_aCol = glGetAttribLocation( m_prog, "a_col" );
	m_uScreen = glGetUniformLocation( m_prog, "u_screen" );
	m_uTex = glGetUniformLocation( m_prog, "u_tex" );
	glGenBuffers( 3, m_vbo );
	ps4glLog( "caos: font %d glyphs", (int)m_glyphs.size() );
	return true;
}

const UI::Glyph *UI::Find( uint32_t cp ) const
{
	if ( cp < 128 ) return m_ascii[cp];
	for ( const auto &g : m_glyphs ) if ( g.cp == cp ) return &g;
	return m_ascii['?'];
}

void UI::Begin() { m_v.clear(); }

void UI::Quad( float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const Col &c )
{
	V a = { x0, y0, u0, v0, c.r, c.g, c.b, c.a }, b = { x1, y0, u1, v0, c.r, c.g, c.b, c.a };
	V d = { x1, y1, u1, v1, c.r, c.g, c.b, c.a }, e = { x0, y1, u0, v1, c.r, c.g, c.b, c.a };
	m_v.push_back( a ); m_v.push_back( b ); m_v.push_back( d );
	m_v.push_back( a ); m_v.push_back( d ); m_v.push_back( e );
}

void UI::Rect( float x, float y, float w, float h, const Col &c )
{
	float u = 4.0f / m_aw, v = 4.0f / m_ah;     // inside the solid block of the atlas
	Quad( x, y, x + w, y + h, u, v, u, v, c );
}

void UI::Frame( float x, float y, float w, float h, float t, const Col &c )
{
	Rect( x, y, w, t, c );
	Rect( x, y + h - t, w, t, c );
	Rect( x, y + t, t, h - 2 * t, c );
	Rect( x + w - t, y + t, t, h - 2 * t, c );
}

float UI::Width( float size, const char *s ) const
{
	float k = size / ( m_asc * 0.72f ), w = 0;
	while ( *s )
	{
		const Glyph *g = Find( NextCodepoint( s ) );
		if ( g ) w += g->adv * k;
	}
	return w;
}

float UI::Text( float x, float y, float size, const Col &c, const char *s, Align a )
{
	float k = size / ( m_asc * 0.72f );   // size ~ height of capital letters
	float w = Width( size, s );
	if ( a == CENTER ) x -= w * 0.5f;
	else if ( a == RIGHT ) x -= w;
	float top = y - m_asc * k;            // y is the baseline
	// soft shadow under the text for readability over the 3D scene
	for ( int pass = 0; pass < 2; pass++ )
	{
		const char *p = s;
		float cx = x;
		float off = pass == 0 ? size * 0.06f : 0;
		Col col = pass == 0 ? Col( 0, 0, 0, c.a * 0.55f ) : c;
		while ( *p )
		{
			const Glyph *g = Find( NextCodepoint( p ) );
			if ( !g ) continue;
			if ( g->w > 1 && g->cp != ' ' )
			{
				float x0 = cx + g->ox * k + off, y0 = top + g->oy * k + off;
				Quad( x0, y0, x0 + g->w * k, y0 + g->h * k, (float)g->x / m_aw, (float)g->y / m_ah,
					  (float)( g->x + g->w ) / m_aw, (float)( g->y + g->h ) / m_ah, col );
			}
			cx += g->adv * k;
		}
	}
	return w;
}

float UI::Textf( float x, float y, float size, const Col &c, Align a, const char *fmt, ... )
{
	char buf[512];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	return Text( x, y, size, c, buf, a );
}

void UI::End()
{
	if ( m_v.empty() ) return;
	m_ring = ( m_ring + 1 ) % 3;
	glDisable( GL_DEPTH_TEST );
	glDisable( GL_CULL_FACE );
	glEnable( GL_BLEND );
	glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	glUseProgram( m_prog );
	glUniform4f( m_uScreen, 2.0f / 1920.0f, 2.0f / 1080.0f, 0, 0 );
	glUniform1i( m_uTex, 0 );
	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, m_tex );
	glBindBuffer( GL_ARRAY_BUFFER, m_vbo[m_ring] );
	glBufferData( GL_ARRAY_BUFFER, (GLsizeiptr)( m_v.size() * sizeof( V ) ), m_v.data(), GL_DYNAMIC_DRAW );
	glEnableVertexAttribArray( m_aPos );
	glVertexAttribPointer( m_aPos, 2, GL_FLOAT, GL_FALSE, sizeof( V ), (const void *)0 );
	glEnableVertexAttribArray( m_aUv );
	glVertexAttribPointer( m_aUv, 2, GL_FLOAT, GL_FALSE, sizeof( V ), (const void *)8 );
	glEnableVertexAttribArray( m_aCol );
	glVertexAttribPointer( m_aCol, 4, GL_FLOAT, GL_FALSE, sizeof( V ), (const void *)16 );
	glDrawArrays( GL_TRIANGLES, 0, (GLsizei)m_v.size() );
	glDisableVertexAttribArray( m_aCol );
	glDisable( GL_BLEND );
	m_v.clear();
}
