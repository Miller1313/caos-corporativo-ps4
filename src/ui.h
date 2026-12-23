// 2D drawing for menus and HUD: rectangles and text, in 1920x1080 screen pixels.
#pragma once
#include <stdint.h>
#include <vector>
#include <GLES2/gl2.h>

struct Col
{
	float r, g, b, a;
	Col( float r_ = 1, float g_ = 1, float b_ = 1, float a_ = 1 ) : r( r_ ), g( g_ ), b( b_ ), a( a_ ) {}
	Col Alpha( float m ) const { return Col( r, g, b, a * m ); }
};

namespace C
{
static const Col White( 1, 1, 1 ), Black( 0, 0, 0 ), Panel( 0.06f, 0.07f, 0.1f, 0.86f ), PanelLight( 0.14f, 0.16f, 0.22f, 0.92f );
static const Col Accent( 1.0f, 0.78f, 0.2f ), Red( 0.92f, 0.2f, 0.16f ), Blue( 0.2f, 0.45f, 1.0f ), Green( 0.3f, 0.85f, 0.4f );
static const Col Grey( 0.62f, 0.65f, 0.72f ), Dim( 0.4f, 0.42f, 0.48f );
// PlayStation button colours
static const Col Cross( 0.45f, 0.65f, 1.0f ), Circle( 1.0f, 0.35f, 0.35f ), Triangle( 0.3f, 0.9f, 0.7f ), Square( 1.0f, 0.5f, 0.85f );
}

enum Align { LEFT, CENTER, RIGHT };

struct UI
{
	bool Init( const char *fontPath, const unsigned char *vs, size_t vsSize, const unsigned char *ps, size_t psSize );
	void Begin();
	void Rect( float x, float y, float w, float h, const Col &c );
	void Frame( float x, float y, float w, float h, float t, const Col &c );   // outline
	// size = cap height-ish in pixels; returns width drawn
	float Text( float x, float y, float size, const Col &c, const char *s, Align a = LEFT );
	float Textf( float x, float y, float size, const Col &c, Align a, const char *fmt, ... );
	float Width( float size, const char *s ) const;
	void End();   // draws everything added since Begin

private:
	struct V { float x, y, u, v, r, g, b, a; };
	struct Glyph { uint32_t cp; uint16_t x, y, w, h; int16_t ox, oy, adv; };
	std::vector<V> m_v;
	std::vector<Glyph> m_glyphs;
	const Glyph *m_ascii[128] = {};
	int m_size = 64, m_line = 74, m_asc = 60, m_aw = 1024, m_ah = 1024;
	GLuint m_tex = 0, m_prog = 0, m_vbo[3] = {};
	int m_ring = 0;
	GLint m_aPos = -1, m_aUv = -1, m_aCol = -1, m_uScreen = -1, m_uTex = -1;
	const Glyph *Find( uint32_t cp ) const;
	void Quad( float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const Col &c );
};

extern UI g_ui;
