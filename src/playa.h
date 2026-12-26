// Mapa de Bandera en la playa (plano de Gemini): 60 x 40 m, x de -30 a 30, z negativo = norte = el mar.
// Las mismas piezas sirven para dibujar los modelos, chocar contra ellos y para que los bots encuentren camino.
// Independiente de la consola (también compila en PC).
#pragma once
#include <vector>
#include "mathx.h"

enum PlayaKind
{
	PK_FENCE,      // cerca de madera (tramo)
	PK_SANDBAG,    // muro de sacos de arena (tramo, bajo: las flechas pasan por encima)
	PK_HUT,        // cabaña central
	PK_TOWER,      // torre de salvavidas
	PK_ROCK,       // roca grande
	PK_ROCK_S,     // roca pequeña
	PK_BOAT,       // bote en la arena
	PK_CRATES,     // montón de cajas
	PK_BARREL,     // barril
	PK_PALM,       // palmera (tronco)
	PK_DOCK,       // base del muelle sobre la arena
	PK_COUNT
};

struct PlayaPiece
{
	int kind;
	float x, z;
	float ang;          // eje largo local +X apunta a (cos ang, sin ang)
	float len, wid;     // wid = 0: círculo de diámetro len
};

namespace Playa
{
static const float MIN_X = -28.3f, MAX_X = 28.3f, MIN_Z = -12.2f, MAX_Z = 16.3f;
static const float SHORE_Z = -10.9f;                  // más al norte: agua del mar (frena)
static const float LAG_X = 0.0f, LAG_Z = 11.7f, LAG_A = 6.4f, LAG_B = 2.9f;   // laguna (elipse, frena)
static const float BASE_X = 22.0f;                    // bases en (-22, 0) roja y (22, 0) azul
static const float BASE_R = 5.4f;                     // radio del anillo de sacos de la base
enum { CHESTS = 6 };

const std::vector<PlayaPiece> &Pieces();
Vec3 ChestSpot( int k );
Vec3 Entrance( int team, int k, bool inside );   // the three ways into a base (0 north-east, 1 east, 2 south-east)
Vec3 RouteVia( int route );                      // middle of the three routes (0 sea, 1 north of the hut, 2 south)
bool InWater( const Vec3 &p );                        // mar o laguna
// empuja un círculo fuera de las piezas y lo mantiene dentro del mapa; devuelve true si chocó
bool Collide( Vec3 &pos, Vec3 &vel, float r );
// choque contra una caja suelta (barricada)
bool CollideBox( Vec3 &pos, Vec3 &vel, float r, float cx, float cz, float ang, float hx, float hz );
// ¿un punto (proyectil) toca algo alto?
bool SolidAt( const Vec3 &p, float r );
bool LineFree( const Vec3 &a, const Vec3 &b );        // sin paredes entre a y b (para una silla)
// siguiente punto al que ir para llegar de 'from' a 'to' rodeando obstáculos (A* sobre una rejilla de 0.5 m)
Vec3 Steer( const Vec3 &from, const Vec3 &to );
Vec3 FreeNear( const Vec3 &p );                       // el punto libre más cercano
}
