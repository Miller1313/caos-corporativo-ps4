// 2D drawing for menus and HUD, in 1920x1080 screen pixels: text in two fonts, gradients,
// rounded panels, soft shadows, circles, slanted shapes, PlayStation button icons and images.
#pragma once
#include <stdint.h>
#include <vector>
#include <GLES2/gl2.h>

struct Col
{
	float r, g, b, a;
	Col( float r_ = 1, float g_ = 1, float b_ = 1, float a_ = 1 ) : r( r_ ), g( g_ ), b( b_ ), a( a_ ) {}
	Col Alpha( float m ) const { return Col( r, g, b, a * m ); }
	Col Mix( const Col &o, float t ) const { return Col( r + ( o.r - r ) * t, g + ( o.g - g ) * t, b + ( o.b - b ) * t, a + ( o.a - a ) * t ); }
	Col Scale( float k ) const { return Col( r * k, g * k, b * k, a ); }
};

namespace C
{
static const Col White( 1, 1, 1 ), Black( 0, 0, 0 );
static const Col Ink( 0.035f, 0.045f, 0.075f, 0.92f ), Ink2( 0.07f, 0.085f, 0.13f, 0.94f ), Line( 1, 1, 1, 0.09f );
static const Col Panel( 0.06f, 0.07f, 0.1f, 0.86f ), PanelLight( 0.14f, 0.16f, 0.22f, 0.92f );
static const Col Accent( 1.0f, 0.76f, 0.16f ), Accent2( 1.0f, 0.5f, 0.12f ), Cyan( 0.25f, 0.85f, 1.0f );
static const Col Red( 0.92f, 0.2f, 0.16f ), Blue( 0.2f, 0.45f, 1.0f ), Green( 0.3f, 0.88f, 0.45f );
static const Col Grey( 0.66f, 0.7f, 0.78f ), Dim( 0.42f, 0.45f, 0.52f );
static const Col Cross( 0.47f, 0.66f, 1.0f ), Circle( 1.0f, 0.38f, 0.38f ), Triangle( 0.28f, 0.88f, 0.7f ), Square( 1.0f, 0.52f, 0.86f );
}

enum Align { LEFT, CENTER, RIGHT };
enum Face { BODY = 0, DISPLAY = 1 };
enum PadButton { BTN_CROSS, BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE, BTN_L1, BTN_R1, BTN_L2, BTN_R2, BTN_OPTIONS, BTN_DPAD, BTN_LSTICK, BTN_RSTICK };

struct UI
{
	bool Init( const char *fontPath, const unsigned char *vs, size_t vsSize, const unsigned char *ps, size_t psSize );
	void Begin();
	void Rect( float x, float y, float w, float h, const Col &c );
	void RectV( float x, float y, float w, float h, const Col &top, const Col &bottom );   // vertical gradient
	void RectH( float x, float y, float w, float h, const Col &left, const Col &right );   // horizontal gradient
	void Frame( float x, float y, float w, float h, float t, const Col &c );
	void Round( float x, float y, float w, float h, float r, const Col &c );
	void RoundV( float x, float y, float w, float h, float r, const Col &top, const Col &bottom );
	void RoundFrame( float x, float y, float w, float h, float r, float t, const Col &c );
	void Shadow( float x, float y, float w, float h, float spread, float alpha );
	void Circle( float cx, float cy, float r, const Col &c );
	void Ring( float cx, float cy, float r, float t, float from, float to, const Col &c );    // arc, angles 0..1
	void Poly( float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, const Col &c );
	void Slant( float x, float y, float w, float h, float slant, const Col &c );             // parallelogram
	void SlantH( float x, float y, float w, float h, float slant, const Col &l, const Col &r );
	void Image( GLuint tex, float x, float y, float w, float h, const Col &c = Col() );     // render target (upside down)
	void Picture( GLuint tex, float x, float y, float w, float h, const Col &c = Col() );   // image loaded from a file
	// text: size = height of capital letters in pixels; y = baseline; returns width
	float Text( float x, float y, float size, const Col &c, const char *s, Align a = LEFT, Face f = BODY, bool shadow = true );
	float Textf( float x, float y, float size, const Col &c, Align a, Face f, const char *fmt, ... );
	float Width( float size, const char *s, Face f = BODY ) const;
	// PlayStation button icon centred at (cx, cy); returns its width
	float ButtonWidth( PadButton b, float size );
	float Button( PadButton b, float cx, float cy, float size );
	// row of "button + label" prompts, right-aligned at x
	void Prompts( float x, float y, const PadButton *b, const char *const *labels, int n, float size = 24 );
	void End();

private:
	struct V { float x, y, u, v, r, g, b, a; };
	struct Glyph { uint32_t cp; uint16_t x, y, w, h; int16_t ox, oy, adv; };
	struct FaceData { int size, line, asc, cap; std::vector<Glyph> glyphs; const Glyph *ascii[128]; };
	struct Batch { GLuint tex; size_t start; };
	std::vector<V> m_v;
	std::vector<Batch> m_batches;
	FaceData m_face[2];
	int m_aw = 1024, m_ah = 1024;
	float m_solid[4], m_circle[4], m_blob[4];   // atlas rects (u0, v0, u1, v1)
	GLuint m_tex = 0, m_prog = 0, m_vbo[3] = {};
	int m_ring = 0;
	GLint m_aPos = -1, m_aUv = -1, m_aCol = -1, m_uScreen = -1, m_uTex = -1;
	const Glyph *Find( const FaceData &f, uint32_t cp ) const;
	void UseTex( GLuint t );
	void QuadC( float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const Col &tl, const Col &tr, const Col &br, const Col &bl );
	void Quad( float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const Col &c ) { QuadC( x0, y0, x1, y1, u0, v0, u1, v1, c, c, c, c ); }
	void NineSlice( const float *uv, float x, float y, float w, float h, float r, const Col &top, const Col &bottom );
};

extern UI g_ui;
