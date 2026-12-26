#include "ui.h"
#include <math.h>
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
	uint16_t hdr[3], rects[12];
	if ( fread( magic, 1, 4, f ) != 4 || memcmp( magic, "CFN2", 4 ) || fread( hdr, 2, 3, f ) != 3 || fread( rects, 2, 12, f ) != 12 ) { fclose( f ); return false; }
	m_aw = hdr[0]; m_ah = hdr[1];
	int faces = hdr[2] > 2 ? 2 : hdr[2];
	float *dst[3] = { m_solid, m_circle, m_blob };
	for ( int k = 0; k < 3; k++ )
	{
		float inset = k == 0 ? 3.0f : 0.5f;
		dst[k][0] = ( rects[k * 4] + inset ) / m_aw; dst[k][1] = ( rects[k * 4 + 1] + inset ) / m_ah;
		dst[k][2] = ( rects[k * 4] + rects[k * 4 + 2] - inset ) / m_aw; dst[k][3] = ( rects[k * 4 + 1] + rects[k * 4 + 3] - inset ) / m_ah;
	}
	for ( int fi = 0; fi < faces; fi++ )
	{
		FaceData &F = m_face[fi];
		uint16_t fh[5];
		if ( fread( fh, 2, 5, f ) != 5 ) break;
		F.size = fh[0]; F.line = fh[1]; F.asc = fh[2]; F.cap = fh[3] ? fh[3] : fh[2];
		F.glyphs.resize( fh[4] );
		for ( auto &g : F.glyphs )
		{
			uint8_t raw[18];
			if ( fread( raw, 1, 18, f ) != 18 ) break;
			memcpy( &g.cp, raw, 4 );
			memcpy( &g.x, raw + 4, 2 ); memcpy( &g.y, raw + 6, 2 ); memcpy( &g.w, raw + 8, 2 ); memcpy( &g.h, raw + 10, 2 );
			memcpy( &g.ox, raw + 12, 2 ); memcpy( &g.oy, raw + 14, 2 ); memcpy( &g.adv, raw + 16, 2 );
		}
		memset( F.ascii, 0, sizeof( F.ascii ) );
		for ( auto &g : F.glyphs ) if ( g.cp < 128 ) F.ascii[g.cp] = &g;
	}
	if ( faces < 2 ) m_face[1] = m_face[0];
	std::vector<uint8_t> alpha( (size_t)m_aw * m_ah ), rgba( (size_t)m_aw * m_ah * 4 );
	size_t got = fread( alpha.data(), 1, alpha.size(), f );
	fclose( f );
	if ( got != alpha.size() ) return false;
	for ( size_t i = 0; i < alpha.size(); i++ ) { rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = alpha[i]; }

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
	ps4glLog( "caos: fonts %d / %d glyphs", (int)m_face[0].glyphs.size(), (int)m_face[1].glyphs.size() );
	return true;
}

const UI::Glyph *UI::Find( const FaceData &f, uint32_t cp ) const
{
	if ( cp < 128 ) return f.ascii[cp];
	for ( const auto &g : f.glyphs ) if ( g.cp == cp ) return &g;
	return f.ascii['?'];
}

void UI::Begin() { m_v.clear(); m_batches.clear(); m_batches.push_back( { m_tex, 0 } ); }

void UI::UseTex( GLuint t )
{
	if ( m_batches.empty() || m_batches.back().tex != t )
	{
		if ( !m_batches.empty() && m_batches.back().start == m_v.size() ) m_batches.back().tex = t;
		else m_batches.push_back( { t, m_v.size() } );
	}
}

void UI::QuadC( float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const Col &tl, const Col &tr, const Col &br, const Col &bl )
{
	V a = { x0, y0, u0, v0, tl.r, tl.g, tl.b, tl.a }, b = { x1, y0, u1, v0, tr.r, tr.g, tr.b, tr.a };
	V d = { x1, y1, u1, v1, br.r, br.g, br.b, br.a }, e = { x0, y1, u0, v1, bl.r, bl.g, bl.b, bl.a };
	m_v.push_back( a ); m_v.push_back( b ); m_v.push_back( d );
	m_v.push_back( a ); m_v.push_back( d ); m_v.push_back( e );
}

void UI::Rect( float x, float y, float w, float h, const Col &c ) { UseTex( m_tex ); Quad( x, y, x + w, y + h, m_solid[0], m_solid[1], m_solid[0], m_solid[1], c ); }
void UI::RectV( float x, float y, float w, float h, const Col &t, const Col &b ) { UseTex( m_tex ); QuadC( x, y, x + w, y + h, m_solid[0], m_solid[1], m_solid[0], m_solid[1], t, t, b, b ); }
void UI::RectH( float x, float y, float w, float h, const Col &l, const Col &r ) { UseTex( m_tex ); QuadC( x, y, x + w, y + h, m_solid[0], m_solid[1], m_solid[0], m_solid[1], l, r, r, l ); }

void UI::Frame( float x, float y, float w, float h, float t, const Col &c )
{
	Rect( x, y, w, t, c );
	Rect( x, y + h - t, w, t, c );
	Rect( x, y + t, t, h - 2 * t, c );
	Rect( x + w - t, y + t, t, h - 2 * t, c );
}

void UI::NineSlice( const float *uv, float x, float y, float w, float h, float r, const Col &top, const Col &bottom )
{
	UseTex( m_tex );
	if ( r * 2 > w ) r = w / 2;
	if ( r * 2 > h ) r = h / 2;
	float um = ( uv[0] + uv[2] ) * 0.5f, vm = ( uv[1] + uv[3] ) * 0.5f;
	float xs[4] = { x, x + r, x + w - r, x + w }, ys[4] = { y, y + r, y + h - r, y + h };
	float us[4] = { uv[0], um, um, uv[2] }, vs[4] = { uv[1], vm, vm, uv[3] };
	for ( int j = 0; j < 3; j++ )
	{
		Col c0 = top.Mix( bottom, ( ys[j] - y ) / h ), c1 = top.Mix( bottom, ( ys[j + 1] - y ) / h );
		for ( int i = 0; i < 3; i++ )
			if ( xs[i + 1] > xs[i] && ys[j + 1] > ys[j] )
				QuadC( xs[i], ys[j], xs[i + 1], ys[j + 1], us[i], vs[j], us[i + 1], vs[j + 1], c0, c0, c1, c1 );
	}
}

void UI::Round( float x, float y, float w, float h, float r, const Col &c ) { NineSlice( m_circle, x, y, w, h, r, c, c ); }
void UI::RoundV( float x, float y, float w, float h, float r, const Col &t, const Col &b ) { NineSlice( m_circle, x, y, w, h, r, t, b ); }

void UI::RoundFrame( float x, float y, float w, float h, float r, float t, const Col &c )
{
	// thin outline: edges plus small corner arcs
	Rect( x + r, y, w - 2 * r, t, c );
	Rect( x + r, y + h - t, w - 2 * r, t, c );
	Rect( x, y + r, t, h - 2 * r, c );
	Rect( x + w - t, y + r, t, h - 2 * r, c );
	Ring( x + r, y + r, r, t, 0.5f, 0.75f, c );
	Ring( x + w - r, y + r, r, t, 0.75f, 1.0f, c );
	Ring( x + w - r, y + h - r, r, t, 0.0f, 0.25f, c );
	Ring( x + r, y + h - r, r, t, 0.25f, 0.5f, c );
}

void UI::Shadow( float x, float y, float w, float h, float spread, float alpha )
{
	Col c( 0, 0, 0, alpha );
	NineSlice( m_blob, x - spread, y - spread * 0.6f, w + spread * 2, h + spread * 2, spread * 2.2f, c, c );
}

void UI::Circle( float cx, float cy, float r, const Col &c )
{
	UseTex( m_tex );
	Quad( cx - r, cy - r, cx + r, cy + r, m_circle[0], m_circle[1], m_circle[2], m_circle[3], c );
}

void UI::Ring( float cx, float cy, float r, float t, float from, float to, const Col &c )
{
	int seg = (int)( ( to - from ) * 64 ) + 2;
	for ( int i = 0; i < seg; i++ )
	{
		float a0 = ( from + ( to - from ) * i / seg ) * 6.2831853f, a1 = ( from + ( to - from ) * ( i + 1 ) / seg ) * 6.2831853f;
		float c0 = cosf( a0 ), s0 = sinf( a0 ), c1 = cosf( a1 ), s1 = sinf( a1 );
		Poly( cx + c0 * ( r - t ), cy + s0 * ( r - t ), cx + c0 * r, cy + s0 * r, cx + c1 * r, cy + s1 * r, cx + c1 * ( r - t ), cy + s1 * ( r - t ), c );
	}
}

void UI::Poly( float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, const Col &c )
{
	UseTex( m_tex );
	float u = m_solid[0], v = m_solid[1];
	V a = { x0, y0, u, v, c.r, c.g, c.b, c.a }, b = { x1, y1, u, v, c.r, c.g, c.b, c.a };
	V d = { x2, y2, u, v, c.r, c.g, c.b, c.a }, e = { x3, y3, u, v, c.r, c.g, c.b, c.a };
	m_v.push_back( a ); m_v.push_back( b ); m_v.push_back( d );
	m_v.push_back( a ); m_v.push_back( d ); m_v.push_back( e );
}

void UI::Slant( float x, float y, float w, float h, float s, const Col &c ) { Poly( x + s, y, x + w + s, y, x + w, y + h, x, y + h, c ); }

void UI::SlantH( float x, float y, float w, float h, float s, const Col &l, const Col &r )
{
	UseTex( m_tex );
	float u = m_solid[0], v = m_solid[1];
	V a = { x + s, y, u, v, l.r, l.g, l.b, l.a }, b = { x + w + s, y, u, v, r.r, r.g, r.b, r.a };
	V d = { x + w, y + h, u, v, r.r, r.g, r.b, r.a }, e = { x, y + h, u, v, l.r, l.g, l.b, l.a };
	m_v.push_back( a ); m_v.push_back( b ); m_v.push_back( d );
	m_v.push_back( a ); m_v.push_back( d ); m_v.push_back( e );
}

void UI::Image( GLuint tex, float x, float y, float w, float h, const Col &c )
{
	UseTex( tex );
	Quad( x, y, x + w, y + h, 0, 1, 1, 0, c );   // render targets are upside down
	UseTex( m_tex );
}

void UI::Picture( GLuint tex, float x, float y, float w, float h, const Col &c )
{
	UseTex( tex );
	Quad( x, y, x + w, y + h, 0, 0, 1, 1, c );
	UseTex( m_tex );
}

float UI::Width( float size, const char *s, Face fc ) const
{
	const FaceData &F = m_face[fc];
	float k = size / F.cap, w = 0;
	while ( *s )
	{
		const Glyph *g = Find( F, NextCodepoint( s ) );
		if ( g ) w += g->adv * k;
	}
	return w;
}

float UI::Text( float x, float y, float size, const Col &c, const char *s, Align a, Face fc, bool shadow )
{
	UseTex( m_tex );
	const FaceData &F = m_face[fc];
	float k = size / F.cap;
	float w = Width( size, s, fc );
	if ( a == CENTER ) x -= w * 0.5f;
	else if ( a == RIGHT ) x -= w;
	float top = y - F.asc * k;
	for ( int pass = shadow ? 0 : 1; pass < 2; pass++ )
	{
		const char *p = s;
		float cx = x;
		float off = pass == 0 ? size * 0.07f : 0;
		Col col = pass == 0 ? Col( 0, 0, 0, c.a * 0.5f ) : c;
		while ( *p )
		{
			const Glyph *g = Find( F, NextCodepoint( p ) );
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

float UI::Textf( float x, float y, float size, const Col &c, Align a, Face fc, const char *fmt, ... )
{
	char buf[512];
	va_list ap;
	va_start( ap, fmt );
	vsnprintf( buf, sizeof( buf ), fmt, ap );
	va_end( ap );
	return Text( x, y, size, c, buf, a, fc );
}

float UI::ButtonWidth( PadButton b, float size )
{
	float r = size * 0.62f;
	if ( b == BTN_CROSS || b == BTN_CIRCLE || b == BTN_TRIANGLE || b == BTN_SQUARE || b == BTN_LSTICK || b == BTN_RSTICK ) return r * 2;
	const char *label = b == BTN_L1 ? "L1" : b == BTN_R1 ? "R1" : b == BTN_L2 ? "L2" : b == BTN_R2 ? "R2" : b == BTN_OPTIONS ? "OPTIONS" : "↑↓";
	return Width( size * 0.55f, label ) + size * 0.7f;
}

float UI::Button( PadButton b, float cx, float cy, float size )
{
	float r = size * 0.62f;
	const char *g = nullptr;
	Col gc = C::White;
	switch ( b )
	{
	case BTN_CROSS: g = "✕"; gc = C::Cross; break;
	case BTN_CIRCLE: g = "○"; gc = C::Circle; break;
	case BTN_TRIANGLE: g = "△"; gc = C::Triangle; break;
	case BTN_SQUARE: g = "□"; gc = C::Square; break;
	default: break;
	}
	if ( g )
	{
		Circle( cx, cy, r + 2, Col( 1, 1, 1, 0.18f ) );
		Circle( cx, cy, r, Col( 0.1f, 0.11f, 0.15f, 0.95f ) );
		Text( cx, cy + size * 0.36f, size * 0.72f, gc, g, CENTER, BODY, false );
		return r * 2;
	}
	const char *label = b == BTN_L1 ? "L1" : b == BTN_R1 ? "R1" : b == BTN_L2 ? "L2" : b == BTN_R2 ? "R2" : b == BTN_OPTIONS ? "OPTIONS"
					  : b == BTN_DPAD ? "↑↓" : b == BTN_LSTICK ? "L" : "R";
	float tw = Width( size * 0.55f, label );
	float w = tw + size * 0.7f, h = r * 1.7f;
	bool stick = b == BTN_LSTICK || b == BTN_RSTICK;
	if ( stick ) { Circle( cx, cy, r + 2, Col( 1, 1, 1, 0.18f ) ); Circle( cx, cy, r, Col( 0.1f, 0.11f, 0.15f, 0.95f ) ); w = r * 2; }
	else
	{
		Round( cx - w / 2 - 2, cy - h / 2 - 2, w + 4, h + 4, h / 2 + 2, Col( 1, 1, 1, 0.18f ) );
		Round( cx - w / 2, cy - h / 2, w, h, h / 2, Col( 0.1f, 0.11f, 0.15f, 0.95f ) );
	}
	Text( cx, cy + size * 0.275f, size * 0.55f, C::White, label, CENTER, BODY, false );
	return w;
}

void UI::Prompts( float x, float y, const PadButton *b, const char *const *labels, int n, float size )
{
	// measure, then draw right-aligned
	float total = 0;
	for ( int i = 0; i < n; i++ ) total += ButtonWidth( b[i], size ) + size * 0.35f + Width( size * 0.8f, labels[i] ) + size * 1.05f;
	total -= size * 1.05f;
	float cx = x - total;
	for ( int i = 0; i < n; i++ )
	{
		float bw = ButtonWidth( b[i], size );
		Button( b[i], cx + bw / 2, y, size );
		cx += bw + size * 0.35f;
		cx += Text( cx, y + size * 0.3f, size * 0.8f, C::White, labels[i] ) + size * 1.05f;
	}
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
	glBindBuffer( GL_ARRAY_BUFFER, m_vbo[m_ring] );
	glBufferData( GL_ARRAY_BUFFER, (GLsizeiptr)( m_v.size() * sizeof( V ) ), m_v.data(), GL_DYNAMIC_DRAW );
	glEnableVertexAttribArray( m_aPos );
	glVertexAttribPointer( m_aPos, 2, GL_FLOAT, GL_FALSE, sizeof( V ), (const void *)0 );
	glEnableVertexAttribArray( m_aUv );
	glVertexAttribPointer( m_aUv, 2, GL_FLOAT, GL_FALSE, sizeof( V ), (const void *)8 );
	glEnableVertexAttribArray( m_aCol );
	glVertexAttribPointer( m_aCol, 4, GL_FLOAT, GL_FALSE, sizeof( V ), (const void *)16 );
	for ( size_t i = 0; i < m_batches.size(); i++ )
	{
		size_t start = m_batches[i].start, end = i + 1 < m_batches.size() ? m_batches[i + 1].start : m_v.size();
		if ( end <= start ) continue;
		glBindTexture( GL_TEXTURE_2D, m_batches[i].tex );
		glDrawArrays( GL_TRIANGLES, (GLint)start, (GLsizei)( end - start ) );
	}
	glDisableVertexAttribArray( m_aCol );
	glDisable( GL_BLEND );
	m_v.clear();
	m_batches.clear();
}
