#include "model.h"
#include <stdio.h>
#include <string.h>
#include "ps4gl.h"

namespace
{
struct Reader
{
	std::vector<uint8_t> d;
	size_t o = 0;
	bool bad = false;
	bool Open( const char *path )
	{
		FILE *f = fopen( path, "rb" );
		if ( !f ) return false;
		fseek( f, 0, SEEK_END );
		long n = ftell( f );
		fseek( f, 0, SEEK_SET );
		d.resize( n > 0 ? (size_t)n : 0 );
		size_t got = n > 0 ? fread( d.data(), 1, (size_t)n, f ) : 0;
		fclose( f );
		return got == d.size() && n > 0;
	}
	void Get( void *dst, size_t n )
	{
		if ( o + n > d.size() ) { bad = true; memset( dst, 0, n ); return; }
		memcpy( dst, &d[o], n );
		o += n;
	}
	template <class T> T Val() { T v; Get( &v, sizeof( T ) ); return v; }
	const uint8_t *Skip( size_t n )
	{
		if ( o + n > d.size() ) { bad = true; return nullptr; }
		const uint8_t *p = &d[o];
		o += n;
		return p;
	}
};

static Mat4 ReadMat( Reader &r ) { Mat4 m; r.Get( m.m, 64 ); return m; }

static Quat Nlerp( const Quat &a, Quat b, float t )
{
	float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
	if ( d < 0 ) { b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w; }
	Quat q = { a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t, a.w + ( b.w - a.w ) * t };
	float l = sqrtf( q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w );
	if ( l > 1e-6f ) { q.x /= l; q.y /= l; q.z /= l; q.w /= l; }
	return q;
}

static Mat4 TRS( const Vec3 &t, const Quat &q, const Vec3 &s )
{
	float x = q.x, y = q.y, z = q.z, w = q.w;
	Mat4 m = { { ( 1 - 2 * ( y * y + z * z ) ) * s.x, ( 2 * ( x * y + z * w ) ) * s.x, ( 2 * ( x * z - y * w ) ) * s.x, 0,
				 ( 2 * ( x * y - z * w ) ) * s.y, ( 1 - 2 * ( x * x + z * z ) ) * s.y, ( 2 * ( y * z + x * w ) ) * s.y, 0,
				 ( 2 * ( x * z + y * w ) ) * s.z, ( 2 * ( y * z - x * w ) ) * s.z, ( 1 - 2 * ( x * x + y * y ) ) * s.z, 0,
				 t.x, t.y, t.z, 1 } };
	return m;
}

static Quat SampleTrack( const std::vector<Quat> &tr, int frames, float fps, float t )
{
	float f = t * fps;
	int dur = frames - 1;
	if ( dur <= 0 ) return tr[0];
	f = fmodf( f, (float)dur );
	if ( f < 0 ) f += dur;
	int a = (int)f;
	int b = a + 1 > dur ? dur : a + 1;
	return Nlerp( tr[a], tr[b], f - a );
}
}

bool Model::Load( const char *path )
{
	Reader r;
	if ( !r.Open( path ) ) { ps4glLog( "caos: cannot open %s", path ); return false; }
	char magic[4];
	r.Get( magic, 4 );
	uint32_t ver = r.Val<uint32_t>();
	if ( memcmp( magic, "CMDL", 4 ) || ver != 2 ) { ps4glLog( "caos: bad model %s", path ); return false; }
	scale = r.Val<float>();
	minY = r.Val<float>();
	r.Val<float>(); r.Val<float>();
	r.Get( key, sizeof( key ) );

	uint32_t nm = r.Val<uint32_t>();
	mats.resize( nm );
	for ( auto &m : mats )
	{
		r.Get( m.color, 16 );
		m.shine = r.Val<float>();
		m.shininess = r.Val<float>();
		m.tex = r.Val<int32_t>();
	}
	uint32_t nt = r.Val<uint32_t>();
	for ( uint32_t i = 0; i < nt && !r.bad; i++ )
	{
		uint32_t n = r.Val<uint32_t>();
		const uint8_t *px = r.Skip( (size_t)n * n * 4 );
		if ( !px ) break;
		GLuint t;
		glGenTextures( 1, &t );
		glBindTexture( GL_TEXTURE_2D, t );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)n, (GLsizei)n, 0, GL_RGBA, GL_UNSIGNED_BYTE, px );
		glGenerateMipmap( GL_TEXTURE_2D );
		textures.push_back( t );
	}
	uint32_t nj = r.Val<uint32_t>();
	joints.resize( nj );
	for ( auto &j : joints )
	{
		r.Skip( 48 );
		j.parent = r.Val<int32_t>();
		j.invBind = ReadMat( r );
		j.pre = ReadMat( r );
		r.Get( &j.t, 12 );
		r.Get( &j.r, 16 );
		r.Get( &j.s, 12 );
	}
	uint32_t np = r.Val<uint32_t>();
	parts.resize( np );
	for ( auto &p : parts )
	{
		p.material = r.Val<int32_t>();
		uint32_t nv = r.Val<uint32_t>(), ni = r.Val<uint32_t>();
		const uint8_t *v = r.Skip( (size_t)nv * sizeof( SkinVertex ) );
		const uint8_t *ix = r.Skip( (size_t)ni * 2 );
		if ( !v || !ix ) break;
		p.src.resize( nv );
		memcpy( p.src.data(), v, (size_t)nv * sizeof( SkinVertex ) );
		p.idx.resize( ni );
		memcpy( p.idx.data(), ix, (size_t)ni * 2 );
		glGenBuffers( 1, &p.ib );
		glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, p.ib );
		glBufferData( GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)ni * 2, ix, GL_STATIC_DRAW );
		p.indexCount = (GLsizei)ni;
	}
	ok = !r.bad && np > 0;
	bmin = Vec3( 1e9f, 1e9f, 1e9f );
	bmax = Vec3( -1e9f, -1e9f, -1e9f );
	for ( const auto &p : parts )
		for ( const auto &v : p.src )
		{
			bmin = Vec3( fminf( bmin.x, v.p[0] ), fminf( bmin.y, v.p[1] ), fminf( bmin.z, v.p[2] ) );
			bmax = Vec3( fmaxf( bmax.x, v.p[0] ), fmaxf( bmax.y, v.p[1] ), fmaxf( bmax.z, v.p[2] ) );
		}
	ps4glLog( "caos: model %s ok=%d joints=%u parts=%u textures=%u", path, ok, nj, np, nt );
	return ok;
}

bool Anim::Load( const char *path )
{
	Reader r;
	if ( !r.Open( path ) ) { ps4glLog( "caos: cannot open %s", path ); return false; }
	char magic[4];
	r.Get( magic, 4 );
	if ( memcmp( magic, "CANI", 4 ) ) return false;
	frames = (int)r.Val<uint32_t>();
	fps = r.Val<float>();
	uint32_t nb = r.Val<uint32_t>();
	tracks.resize( nb );
	for ( auto &t : tracks )
	{
		uint32_t has = r.Val<uint32_t>();
		if ( !has ) continue;
		t.resize( frames );
		r.Get( t.data(), (size_t)frames * 16 );
	}
	ok = !r.bad && frames > 1;
	return ok;
}

void SkinnedInstance::Init( const Model *m )
{
	model = m;
	global.resize( m->joints.size() );
	skin.resize( m->joints.size() );
	for ( int k = 0; k < 3; k++ )
	{
		vbo[k].resize( m->parts.size() );
		for ( size_t p = 0; p < m->parts.size(); p++ )
		{
			glGenBuffers( 1, &vbo[k][p] );
			glBindBuffer( GL_ARRAY_BUFFER, vbo[k][p] );
			glBufferData( GL_ARRAY_BUFFER, (GLsizeiptr)( m->parts[p].src.size() * sizeof( Vertex ) ), nullptr, GL_DYNAMIC_DRAW );
		}
	}
}

void SkinnedInstance::Pose( const Anim *base, float t, const Anim *overlay, float to, float w, float kick )
{
	const Model &m = *model;
	for ( size_t i = 0; i < m.joints.size(); i++ )
	{
		const ModelJoint &j = m.joints[i];
		Quat q = j.r;
		if ( base && base->ok && i < base->tracks.size() && !base->tracks[i].empty() )
			q = SampleTrack( base->tracks[i], base->frames, base->fps, t );
		if ( overlay && overlay->ok && w > 0 && i < overlay->tracks.size() && !overlay->tracks[i].empty() )
			q = Nlerp( q, SampleTrack( overlay->tracks[i], overlay->frames, overlay->fps, to ), w );
		Mat4 local = TRS( j.t, q, j.s );
		Mat4 g = j.parent >= 0 ? Mul( Mul( global[j.parent], j.pre ), local ) : Mul( j.pre, local );

		// kick: swing the right thigh and stretch the knee forward, in character space
		// (characters face +Z, so the swing turns around the X axis)
		if ( kick > 0 && ( (int)i == m.key[KB_RUPLEG] || (int)i == m.key[KB_RLEG] ) )
		{
			float a = ( (int)i == m.key[KB_RUPLEG] ) ? -0.55f * kick : -1.1f * kick;
			Vec3 p( g.m[12], g.m[13], g.m[14] );
			g = Mul( Mul( Translate( p ), RotX( a ) ), Mul( Translate( p * -1.0f ), g ) );
		}
		global[i] = g;
	}
	for ( size_t i = 0; i < m.joints.size(); i++ ) skin[i] = Mul( global[i], m.joints[i].invBind );
}

void SkinnedInstance::Skin()
{
	ring = ( ring + 1 ) % 3;
	const Model &m = *model;
	for ( size_t p = 0; p < m.parts.size(); p++ )
	{
		const ModelPart &part = m.parts[p];
		scratch.resize( part.src.size() );
		for ( size_t v = 0; v < part.src.size(); v++ )
		{
			const SkinVertex &s = part.src[v];
			float px = 0, py = 0, pz = 0, nx = 0, ny = 0, nz = 0;
			for ( int k = 0; k < 4; k++ )
			{
				if ( !s.w[k] ) continue;
				float w = s.w[k] * ( 1.0f / 255.0f );
				const float *M = skin[s.j[k] < skin.size() ? s.j[k] : 0].m;
				px += w * ( M[0] * s.p[0] + M[4] * s.p[1] + M[8] * s.p[2] + M[12] );
				py += w * ( M[1] * s.p[0] + M[5] * s.p[1] + M[9] * s.p[2] + M[13] );
				pz += w * ( M[2] * s.p[0] + M[6] * s.p[1] + M[10] * s.p[2] + M[14] );
				nx += w * ( M[0] * s.n[0] + M[4] * s.n[1] + M[8] * s.n[2] );
				ny += w * ( M[1] * s.n[0] + M[5] * s.n[1] + M[9] * s.n[2] );
				nz += w * ( M[2] * s.n[0] + M[6] * s.n[1] + M[10] * s.n[2] );
			}
			Vertex &o = scratch[v];
			o.px = px; o.py = py; o.pz = pz;
			o.nx = nx; o.ny = ny; o.nz = nz;
			o.u = s.uv[0]; o.v = s.uv[1];
		}
		glBindBuffer( GL_ARRAY_BUFFER, vbo[ring][p] );
		glBufferData( GL_ARRAY_BUFFER, (GLsizeiptr)( scratch.size() * sizeof( Vertex ) ), scratch.data(), GL_DYNAMIC_DRAW );
	}
}
