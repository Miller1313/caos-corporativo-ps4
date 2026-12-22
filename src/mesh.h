// Geometry: vertices with position, normal and texture coordinates, built in code.
// Real models (glTF) will be loaded into the same Mesh structure in the next step.
#pragma once
#include <stdint.h>
#include <vector>
#include <GLES2/gl2.h>
#include "mathx.h"

struct Vertex { float px, py, pz, nx, ny, nz, u, v; };

struct MeshData
{
	std::vector<Vertex> v;
	std::vector<uint16_t> i;
	void AddBox( float sx, float sy, float sz, float uvScale = 1.0f );           // centered, size sx*sy*sz
	void AddCylinder( float r, float h, int seg, bool caps = true );             // base at y=0, top at y=h
	void AddSphere( float r, int rings, int seg );
	void AddPlane( float sx, float sz, float uvx, float uvz );                   // y=0, facing up
	void Transform( const Mat4 &m, size_t from );                                // vertices from index `from`
};

struct Mesh
{
	GLuint vb = 0, ib = 0;
	GLsizei count = 0;
	void Upload( const MeshData &d );
};
