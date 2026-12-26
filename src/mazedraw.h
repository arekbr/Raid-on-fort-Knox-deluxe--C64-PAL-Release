#ifndef RFK_MAZEDRAW_H
#define RFK_MAZEDRAW_H

#include "engine.h"

void md_draw(char maze, char pal);
extern const char md_blob[256];

#pragma compile("mazedraw.c")

#endif
