// Textures drawn in code for the first test scene. Real image textures come with the models.
#pragma once
#include <GLES2/gl2.h>

struct Textures
{
	GLuint adoquin, acera, calle, grama, futbol, tierra, agua, pisoAzotea, grava, letrero, balonmano, pisoOficina, paredOficina, techoOficina, quemado, pisoCafe, paredCafe, menuCafe, carrera, pisoParking, paredParking, techoParking, royale, pisoServer, paredServer, techoServer, bolos, alfombraBolera, paredBolera, techoBolera, letreroBolera, arena, mar, hieloTrampa;   // ground images from modelos/texturas (0 if missing)
	bool iceFromFile = false, basketFromFile = false;
	GLuint white, floorTile, carpet, ice, courtBasket, courtVolley, wood, fabric, ball, ballBasket, ballVolley, ballHand, wall, ceiling, metal, glass, windows;
	void Create();
};
