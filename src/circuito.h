// Circuito Urbano de la Carrera: pista grande (como el mapa de la playa) con conos, barreras,
// carros y motos en el camino. Comparte la línea central con Game::Track(). También compila en PC.
#pragma once
#include <vector>
#include "mathx.h"

enum CircuitKind { CK_CONE, CK_BARRIER, CK_CAR, CK_MOTO, CK_WALL, CK_COUNT };

struct CircuitPiece
{
	int kind;
	float x, z, ang, len, wid;   // wid = 0: círculo de diámetro len
	int model;                   // carro_1..4 / variante
};

namespace Circuito
{
static const float HALF_X = 38.0f, HALF_Z = 24.0f;   // límites del terreno
const std::vector<CircuitPiece> &Pieces();
bool Collide( Vec3 &pos, Vec3 &vel, float r );
// carril libre para los bots: desplazamiento lateral (desde la línea central) más cercano a 'want'
// que no choque con nada entre las muestras i y i + ahead de la pista
float FreeLane( int i, int ahead, float want );
bool LineFree( const Vec3 &a, const Vec3 &b, float r );   // camino recto sin obstáculos
}
