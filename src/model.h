// Characters with skeleton: loads the .cmdl / .canim files made by tools/modelconv.py,
// plays animations and deforms the mesh on the CPU every frame.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>
#include <GLES2/gl2.h>
#include "mathx.h"
#include "mesh.h"

enum KeyBone { KB_HIPS, KB_CHEST, KB_HEAD, KB_LUPLEG, KB_LLEG, KB_RUPLEG, KB_RLEG, KB_RFOOT, KB_COUNT };

struct Quat { float x, y, z, w; };

struct ModelMaterial { float color[4]; float shine, shininess; int tex; };

struct ModelJoint
{
	int parent;
	Mat4 invBind, pre;
	Vec3 t, s;
	Quat r;
};

struct SkinVertex { float p[3], n[3], uv[2]; uint8_t j[4], w[4]; };

struct ModelPart
{
	int material;
	std::vector<SkinVertex> src;
	std::vector<uint16_t> idx;   // kept on the CPU too, to bake static objects into scenes
	GLuint ib = 0;
	GLsizei indexCount = 0;
};

struct Model
{
	bool ok = false;
	float scale = 1, minY = 0;
	Vec3 bmin, bmax;   // bounds of the mesh as stored (static objects)
	int key[KB_COUNT];
	std::vector<ModelMaterial> mats;
	std::vector<GLuint> textures;
	std::vector<ModelJoint> joints;
	std::vector<ModelPart> parts;
	bool Load( const char *path );
};

struct Anim
{
	bool ok = false;
	int frames = 0;
	float fps = 30;
	std::vector<std::vector<Quat>> tracks;   // per joint; empty = keep rest rotation
	bool Load( const char *path );
	float Duration() const { return frames > 1 ? ( frames - 1 ) / fps : 0; }
};

// one character on screen: its own pose and its own deformed vertex buffers
struct SkinnedInstance
{
	const Model *model = nullptr;
	std::vector<Mat4> global, skin;
	std::vector<Vertex> scratch;
	std::vector<GLuint> vbo[3];           // three buffers per part, used in turn
	int ring = 0;

	void Init( const Model *m );
	// pose: base animation at time t, optionally blended into an overlay animation (weight w),
	// plus a kick swing of the right leg (0..1)
	void Pose( const Anim *base, float t, const Anim *overlay, float to, float w, float kick );
	Vec3 JointPos( int j ) const { return Vec3( global[j].m[12], global[j].m[13], global[j].m[14] ); }
	void Skin();                          // writes the deformed vertices into the next buffer
	GLuint PartVbo( size_t part ) const { return vbo[ring][part]; }
};
