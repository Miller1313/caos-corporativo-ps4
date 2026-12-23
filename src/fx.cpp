#include "fx.h"
#include <stdlib.h>
#include <string.h>

Effects g_fx;

static float R( float a, float b ) { return a + ( b - a ) * ( rand() / (float)RAND_MAX ); }
static Vec3 HexV( unsigned h ) { return Vec3( ( ( h >> 16 ) & 255 ) / 255.0f, ( ( h >> 8 ) & 255 ) / 255.0f, ( h & 255 ) / 255.0f ); }
static Vec3 Rainbow( float t )
{
	return Vec3( 0.5f + 0.5f * sinf( t ), 0.5f + 0.5f * sinf( t + 2.094f ), 0.5f + 0.5f * sinf( t + 4.188f ) );
}

static void Add( Vec3 p, Vec3 v, Vec3 c, float life, float size, float grav, bool glow )
{
	if ( g_fx.parts.size() > 900 ) return;
	Particle q = { p, v, c, life, life, size, grav, R( -6, 6 ), glow };
	g_fx.parts.push_back( q );
}

void Effects::GoalBurst( const char *style, Vec3 at, Vec3 team )
{
	bool gold = !strcmp( style, "dorado" ), hearts = !strcmp( style, "corazones" ), money = !strcmp( style, "billetes" ), fire = !strcmp( style, "fuegos" );
	if ( fire )
	{
		for ( int k = 0; k < 5; k++ )
		{
			Vec3 c = Rainbow( R( 0, 6.28f ) );
			Vec3 o = at + Vec3( R( -3, 3 ), R( 4, 7 ), R( -3, 3 ) );
			for ( int i = 0; i < 40; i++ )
			{
				Vec3 d = Norm( Vec3( R( -1, 1 ), R( -1, 1 ), R( -1, 1 ) ) );
				Add( o, d * R( 3, 7 ), c, R( 1.2f, 2.0f ), 0.12f, 3.0f, true );
			}
		}
		return;
	}
	for ( int i = 0; i < 160; i++ )
	{
		Vec3 c = gold ? Vec3( 1.0f, R( 0.7f, 0.9f ), 0.2f ) : hearts ? ( i & 1 ? Vec3( 1.0f, 0.25f, 0.45f ) : Vec3( 1.0f, 0.55f, 0.7f ) )
			: money ? Vec3( 0.3f, R( 0.65f, 0.85f ), 0.35f ) : ( i % 3 == 0 ? Vec3( 1, 1, 1 ) : team );
		Vec3 v( R( -4, 4 ), R( 6, 12 ), R( -4, 4 ) );
		Add( at + Vec3( R( -1, 1 ), R( 0, 2 ), R( -2, 2 ) ), v, c, R( 2.0f, 3.5f ), money ? 0.2f : 0.11f, 5.0f, gold );
	}
}

void Effects::Trail( const char *style, Vec3 at, float time )
{
	if ( !strcmp( style, "ninguna" ) ) return;
	Vec3 c;
	bool glow = true;
	float grav = -0.5f, size = 0.09f;
	if ( !strcmp( style, "chispas" ) ) c = HexV( 0xffd166 );
	else if ( !strcmp( style, "humo" ) ) { c = HexV( 0xb8c4ce ); glow = false; size = 0.16f; grav = -1.2f; }
	else if ( !strcmp( style, "fuego" ) ) c = Vec3( 1.0f, R( 0.3f, 0.6f ), 0.05f );
	else if ( !strcmp( style, "electrica" ) ) c = HexV( 0x00e5ff );
	else c = Rainbow( time * 4.0f );
	Add( at + Vec3( R( -0.2f, 0.2f ), 0.1f, R( -0.2f, 0.2f ) ), Vec3( R( -0.5f, 0.5f ), R( 0.3f, 1.0f ), R( -0.5f, 0.5f ) ), c, R( 0.4f, 0.8f ), size, grav, glow );
}

void Effects::Blast( Vec3 at, Vec3 color )
{
	for ( int i = 0; i < 70; i++ )
	{
		float a = i / 70.0f * 6.2831f;
		Add( at + Vec3( 0, 0.4f, 0 ), Vec3( cosf( a ), R( 0.1f, 0.6f ), sinf( a ) ) * R( 8, 11 ), color, 0.6f, 0.13f, 0, true );
	}
}

void Effects::Fire( Vec3 at )
{
	for ( int i = 0; i < 3; i++ )
		Add( at + Vec3( R( -0.15f, 0.15f ), R( -0.15f, 0.15f ), R( -0.15f, 0.15f ) ), Vec3( R( -0.6f, 0.6f ), R( 0.5f, 1.5f ), R( -0.6f, 0.6f ) ),
			 Vec3( 1.0f, R( 0.25f, 0.6f ), 0.05f ), R( 0.3f, 0.5f ), 0.12f, -1.0f, true );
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
