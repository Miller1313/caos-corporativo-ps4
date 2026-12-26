// Particles: goal celebrations, chair trails, chaos blast, special-shot fire, beach traps.
// Most are soft sprites from the Kenney Particle Pack (modelos/particulas), packed in one atlas;
// confetti and ice shards stay as little 3D chips.
#pragma once
#include <vector>
#include "mathx.h"

// cells of the particle atlas (tools/modelconv.py writes tex_particulas.ctex in this order)
enum Sprite
{
	SP_CHIP = -1,
	SP_SMOKE = 0,      // 10 variants
	SP_SPARK = 10,     // 7 variants
	SP_FLARE = 17,
	SP_LIGHT = 18,
	SP_STAR = 19,      // 4 variants
	SP_DIRT = 23,
	SP_CIRCLE = 24,
	SP_TWIRL = 25,
	SP_SCORCH = 26,
	SP_TRACE = 27,     // 7 variants
	SP_CELLS = 34
};

struct Particle
{
	Vec3 pos, vel, color;
	float life, maxLife, size, gravity, spin;
	bool glow;          // additive light (fire, sparks, flashes)
	bool puff;          // chip drawn round (old look, used when the atlas is missing)
	int sprite;         // atlas cell or SP_CHIP
	float grow;         // how much bigger it gets by the end of its life (smoke)
	float alpha;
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
