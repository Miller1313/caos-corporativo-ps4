// Textures drawn in code for the first test scene. Real image textures come with the models.
#pragma once
#include <GLES2/gl2.h>

struct Textures
{
	GLuint white, floorTile, carpet, ice, wood, fabric, ball, wall, ceiling, metal, glass;
	void Create();
};
