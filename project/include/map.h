#ifndef MAP_H
#define MAP_H

#include "stdint.h"

#define MAP_WIDTH 24
#define MAP_HEIGTH 32

extern const uint8_t world_map[MAP_WIDTH][MAP_HEIGTH];

extern const uint16_t wall_colors[6];

uint8_t is_wall(int16_t x, int16_t y);

#define NUM_WALL_COLORS (sizeof(wall_colors) / sizeof(wall_colors[0]))
#endif