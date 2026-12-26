// Particles: goal celebrations, chair trails, chaos blast, special-shot fire.
#pragma once
#include <vector>
#include "mathx.h"

struct Particle
{
	Vec3 pos, vel, color;
	float life, maxLife, size, gravity, spin;
	bool glow;
	bool puff;    // round puff (smoke, fire ball) instead of a flat chip
};

struct Effects
{
	std::vector<Particle> parts;
	void GoalBurst( const char *style, Vec3 at, Vec3 teamColor );
	void Trail( const char *style, Vec3 at, float time );
	void Blast( Vec3 at, Vec3 color );
	void Fire( Vec3 at );
	// trampas de la playa
	void Explosion( Vec3 at );
	void IceBurst( Vec3 at );
	void Dust( Vec3 at, Vec3 color, int n, float speed );
	void Smoke( Vec3 at, float size );
	void Spark( Vec3 at, Vec3 color );
	void Update( float dt );
	void Clear() { parts.clear(); }
};

extern Effects g_fx;
