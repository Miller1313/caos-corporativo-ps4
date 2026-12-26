#include "fx.h"
#include <stdlib.h>
#include <string.h>

Effects g_fx;

static float R( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }
static int Ri( int n ) { return rand() % n; }
static Vec3 HexV( unsigned h ) { return Vec3( ( ( h >> 16 ) & 255 ) / 255.0f, ( ( h >> 8 ) & 255 ) / 255.0f, ( h & 255 ) / 255.0f ); }
static Vec3 Rainbow( float t ) { return Vec3( 0.5f + 0.5f * sinf( t ), 0.5f + 0.5f * sinf( t + 2.094f ), 0.5f + 0.5f * sinf( t + 4.188f ) ); }

// a 3D chip (confetti, ice)
static void Chip( Vec3 p, Vec3 v, Vec3 c, float life, float size, float grav, bool glow )
{
	if ( g_fx.parts.size() > 1200 ) return;
	Particle q = { p, v, c, life, life, size, grav, R( -6, 6 ), glow, false, SP_CHIP, 0, 1 };
	g_fx.parts.push_back( q );
}

// a soft sprite from the atlas
static void Spr( int sprite, Vec3 p, Vec3 v, Vec3 c, float life, float size, float grav, bool glow, float grow = 0, float alpha = 1 )
{
	if ( g_fx.parts.size() > 1200 ) return;
	Particle q = { p, v, c, life, life, size, grav, R( -1.5f, 1.5f ), glow, false, sprite, grow, alpha };
	q.spin = R( -1.2f, 1.2f );   // turning speed of the sprite
	g_fx.parts.push_back( q );
}

void Effects::GoalBurst( const char *style, Vec3 at, Vec3 team )
{
	bool gold = !strcmp( style, "dorado" ), hearts = !strcmp( style, "corazones" ), money = !strcmp( style, "billetes" ), fire = !strcmp( style, "fuegos" );
	// the flash of the goal: a bright light with rays
	Spr( SP_CIRCLE, at + Vec3( 0, 1.2f, 0 ), Vec3(), team * 0.6f + Vec3( 0.5f, 0.5f, 0.5f ), 0.45f, 5.0f, 0, true, 0.6f );
	Spr( SP_LIGHT, at + Vec3( 0, 1.2f, 0 ), Vec3(), team, 0.7f, 7.0f, 0, true, 0.4f, 0.8f );
	if ( fire )
	{
		for ( int k = 0; k < 5; k++ )
		{
			Vec3 c = Rainbow( R( 0, 6.28f ) );
			Vec3 o = at + Vec3( R( -3, 3 ), R( 4, 7 ), R( -3, 3 ) );
			Spr( SP_CIRCLE, o, Vec3(), c, 0.35f, 3.0f, 0, true );
			for ( int i = 0; i < 34; i++ )
			{
				Vec3 d = Norm( Vec3( R( -1, 1 ), R( -1, 1 ), R( -1, 1 ) ) );
				Spr( SP_SPARK + Ri( 7 ), o, d * R( 3, 7 ), c, R( 1.0f, 1.8f ), R( 0.3f, 0.5f ), 3.0f, true );
			}
		}
		return;
	}
	for ( int i = 0; i < 150; i++ )
	{
		Vec3 c = gold ? Vec3( 1.0f, R( 0.7f, 0.9f ), 0.2f ) : hearts ? ( i & 1 ? Vec3( 1.0f, 0.25f, 0.45f ) : Vec3( 1.0f, 0.55f, 0.7f ) )
			: money ? Vec3( 0.3f, R( 0.65f, 0.85f ), 0.35f ) : ( i % 3 == 0 ? Vec3( 1, 1, 1 ) : team );
		Vec3 v( R( -4, 4 ), R( 6, 12 ), R( -4, 4 ) );
		Vec3 p = at + Vec3( R( -1, 1 ), R( 0, 2 ), R( -2, 2 ) );
		if ( gold && i % 2 == 0 ) Spr( SP_STAR + Ri( 4 ), p, v, c, R( 1.5f, 2.8f ), R( 0.35f, 0.6f ), 5.0f, true );
		else Chip( p, v, c, R( 2.0f, 3.5f ), money ? 0.2f : 0.11f, 5.0f, gold );
	}
	for ( int i = 0; i < 24; i++ )
		Spr( SP_SPARK + Ri( 7 ), at + Vec3( 0, 1, 0 ), Vec3( R( -6, 6 ), R( 2, 9 ), R( -6, 6 ) ), team * 0.5f + Vec3( 0.6f, 0.6f, 0.5f ), R( 0.5f, 0.9f ), R( 0.3f, 0.5f ), 6.0f, true );
}

void Effects::Trail( const char *style, Vec3 at, float time )
{
	if ( !strcmp( style, "ninguna" ) ) return;
	Vec3 p = at + Vec3( R( -0.2f, 0.2f ), 0.15f, R( -0.2f, 0.2f ) ), v( R( -0.4f, 0.4f ), R( 0.3f, 1.0f ), R( -0.4f, 0.4f ) );
	if ( !strcmp( style, "chispas" ) ) Spr( SP_SPARK + Ri( 7 ), p, v * 1.5f, HexV( 0xffd166 ), R( 0.3f, 0.6f ), R( 0.25f, 0.4f ), 2.0f, true );
	else if ( !strcmp( style, "humo" ) ) Spr( SP_SMOKE + Ri( 10 ), p, v * 0.6f, HexV( 0xb8c4ce ), R( 0.8f, 1.3f ), R( 0.35f, 0.55f ), -0.4f, false, 2.2f, 0.55f );
	else if ( !strcmp( style, "fuego" ) )
	{
		Spr( SP_CIRCLE, p, v, Vec3( 1.0f, R( 0.35f, 0.55f ), 0.08f ), R( 0.25f, 0.45f ), R( 0.5f, 0.8f ), -1.5f, true, -0.5f );
		if ( Ri( 3 ) == 0 ) Spr( SP_SMOKE + Ri( 10 ), p + Vec3( 0, 0.3f, 0 ), v * 0.5f, Vec3( 0.25f, 0.22f, 0.2f ), R( 0.6f, 1.0f ), 0.4f, -0.8f, false, 2.0f, 0.4f );
	}
	else if ( !strcmp( style, "electrica" ) ) Spr( SP_SPARK + Ri( 7 ), p, v * 2.0f, HexV( 0x00e5ff ), R( 0.15f, 0.3f ), R( 0.3f, 0.5f ), 0, true );
	else Spr( SP_STAR + Ri( 4 ), p, v, Rainbow( time * 4.0f ), R( 0.4f, 0.8f ), R( 0.25f, 0.4f ), -0.5f, true );
}

void Effects::Blast( Vec3 at, Vec3 color )
{
	Spr( SP_CIRCLE, at + Vec3( 0, 0.6f, 0 ), Vec3(), color + Vec3( 0.3f, 0.3f, 0.3f ), 0.35f, 4.0f, 0, true, 0.8f );
	for ( int i = 0; i < 46; i++ )
	{
		float a = i / 46.0f * 6.2831f;
		Spr( SP_SPARK + Ri( 7 ), at + Vec3( 0, 0.4f, 0 ), Vec3( cosf( a ), R( 0.1f, 0.6f ), sinf( a ) ) * R( 8, 11 ), color, 0.55f, R( 0.35f, 0.55f ), 0, true );
	}
	for ( int i = 0; i < 10; i++ )
		Spr( SP_SMOKE + Ri( 10 ), at + Vec3( R( -0.5f, 0.5f ), 0.3f, R( -0.5f, 0.5f ) ), Vec3( R( -2, 2 ), R( 0.5f, 1.5f ), R( -2, 2 ) ), color * 0.4f + Vec3( 0.3f, 0.3f, 0.3f ), R( 0.6f, 1.0f ), 0.8f, -0.3f, false, 1.5f, 0.45f );
}

void Effects::Fire( Vec3 at )
{
	for ( int i = 0; i < 2; i++ )
		Spr( SP_CIRCLE, at + Vec3( R( -0.15f, 0.15f ), R( -0.15f, 0.15f ), R( -0.15f, 0.15f ) ), Vec3( R( -0.6f, 0.6f ), R( 0.5f, 1.5f ), R( -0.6f, 0.6f ) ),
			 Vec3( 1.0f, R( 0.3f, 0.55f ), 0.06f ), R( 0.25f, 0.4f ), R( 0.5f, 0.8f ), -1.0f, true, -0.4f );
}

// a mine: flash, fire ball, black smoke rising, sand thrown everywhere and burning bits
void Effects::Explosion( Vec3 at )
{
	at.y = 0.1f;
	Spr( SP_CIRCLE, at + Vec3( 0, 1.0f, 0 ), Vec3(), Vec3( 1.0f, 0.9f, 0.6f ), 0.3f, 7.0f, 0, true, 0.5f );
	Spr( SP_LIGHT, at + Vec3( 0, 1.0f, 0 ), Vec3(), Vec3( 1.0f, 0.6f, 0.2f ), 0.5f, 9.0f, 0, true, 0.3f );
	for ( int i = 0; i < 30; i++ )
	{
		Vec3 d = Norm( Vec3( R( -1, 1 ), R( 0.2f, 1.2f ), R( -1, 1 ) ) );
		float hot = R( 0, 1 );
		Spr( SP_CIRCLE, at + d * 0.3f, d * R( 2, 6 ), Vec3( 1.0f, 0.35f + 0.45f * hot, 0.05f + 0.15f * hot ), R( 0.35f, 0.7f ), R( 1.0f, 1.8f ), -1.5f, true, 0.5f );
	}
	for ( int i = 0; i < 26; i++ )
		Spr( SP_SMOKE + Ri( 10 ), at + Vec3( R( -0.8f, 0.8f ), R( 0.3f, 1.2f ), R( -0.8f, 0.8f ) ), Vec3( R( -1.5f, 1.5f ), R( 1.5f, 4.0f ), R( -1.5f, 1.5f ) ),
			 Vec3( 1, 1, 1 ) * R( 0.08f, 0.2f ), R( 2.0f, 3.5f ), R( 1.2f, 2.0f ), -0.8f, false, 1.8f, 0.85f );
	for ( int i = 0; i < 40; i++ )
	{
		float a = R( 0, 6.283f );
		Spr( SP_DIRT, at, Vec3( cosf( a ) * R( 2, 8 ), R( 4, 10 ), sinf( a ) * R( 2, 8 ) ), Vec3( 0.86f, 0.76f, 0.56f ) * R( 0.8f, 1.05f ), R( 0.8f, 1.5f ), R( 0.4f, 0.8f ), 14.0f, false, 0.5f );
		Chip( at, Vec3( cosf( a ) * R( 2, 9 ), R( 4, 10 ), sinf( a ) * R( 2, 9 ) ), Vec3( 0.86f, 0.76f, 0.56f ), R( 0.8f, 1.4f ), 0.08f, 14.0f, false );
	}
	for ( int i = 0; i < 24; i++ )
	{
		float a = R( 0, 6.283f );
		Spr( SP_SPARK + Ri( 7 ), at + Vec3( 0, 0.4f, 0 ), Vec3( cosf( a ) * R( 4, 10 ), R( 3, 9 ), sinf( a ) * R( 4, 10 ) ), Vec3( 1.0f, R( 0.4f, 0.8f ), 0.1f ), R( 0.6f, 1.2f ), 0.3f, 9.0f, true );
	}
}

void Effects::IceBurst( Vec3 at )
{
	for ( int i = 0; i < 46; i++ )
	{
		Vec3 d = Norm( Vec3( R( -1, 1 ), R( 0.1f, 1.3f ), R( -1, 1 ) ) );
		Chip( at + Vec3( R( -0.4f, 0.4f ), R( 0.3f, 1.6f ), R( -0.4f, 0.4f ) ), d * R( 2, 6 ), Vec3( 0.7f, 0.9f, 1.0f ) * R( 0.85f, 1.1f ), R( 0.6f, 1.2f ), R( 0.08f, 0.22f ), 9.0f, false );
	}
	for ( int i = 0; i < 12; i++ )
		Spr( SP_STAR + Ri( 4 ), at + Vec3( R( -0.6f, 0.6f ), R( 0.4f, 1.8f ), R( -0.6f, 0.6f ) ), Vec3( R( -1, 1 ), R( 0, 2 ), R( -1, 1 ) ), Vec3( 0.7f, 0.9f, 1.0f ), R( 0.3f, 0.6f ), R( 0.3f, 0.6f ), 0, true );
	Spr( SP_SMOKE + Ri( 10 ), at + Vec3( 0, 0.8f, 0 ), Vec3( 0, 0.5f, 0 ), Vec3( 0.85f, 0.95f, 1.0f ), 0.8f, 1.4f, 0, false, 1.0f, 0.5f );
}

void Effects::Dust( Vec3 at, Vec3 color, int n, float speed )
{
	for ( int i = 0; i < n; i++ )
	{
		float a = R( 0, 6.283f );
		Spr( i % 3 == 0 ? SP_DIRT : SP_SMOKE + Ri( 10 ), at + Vec3( R( -0.3f, 0.3f ), R( 0.05f, 0.3f ), R( -0.3f, 0.3f ) ),
			 Vec3( cosf( a ) * R( 0.5f, 1 ) * speed, R( 0.5f, 1.5f ) * speed * 0.6f, sinf( a ) * R( 0.5f, 1 ) * speed ), color * R( 0.85f, 1.1f ),
			 R( 0.5f, 1.1f ), R( 0.35f, 0.7f ), 2.5f, false, 1.2f, 0.7f );
	}
}

void Effects::Smoke( Vec3 at, float size )
{
	Spr( SP_SMOKE + Ri( 10 ), at + Vec3( R( -0.1f, 0.1f ), 0, R( -0.1f, 0.1f ) ), Vec3( R( -0.3f, 0.3f ), R( 0.4f, 1.0f ), R( -0.3f, 0.3f ) ), Vec3( 1, 1, 1 ) * R( 0.2f, 0.4f ),
		 R( 0.8f, 1.3f ), size * 2.0f, -0.6f, false, 1.5f, 0.7f );
}

void Effects::Spark( Vec3 at, Vec3 color )
{
	Spr( SP_SPARK + Ri( 7 ), at, Vec3( R( -0.4f, 0.4f ), R( -0.2f, 0.4f ), R( -0.4f, 0.4f ) ), color, R( 0.2f, 0.4f ), R( 0.18f, 0.3f ), 0, true );
}

void Effects::Update( float dt )
{
	for ( size_t i = 0; i < parts.size(); )
	{
		Particle &q = parts[i];
		q.life -= dt;
		if ( q.life <= 0 ) { parts[i] = parts.back(); parts.pop_back(); continue; }
		q.vel.y -= q.gravity * dt;
		q.vel *= ( 1.0f - 0.8f * dt );
		q.pos += q.vel * dt;
		if ( q.pos.y < 0.03f ) { q.pos.y = 0.03f; q.vel = Vec3( q.vel.x * 0.3f, 0, q.vel.z * 0.3f ); }
		i++;
	}
}
