#ifndef MAP_H
#define MAP_H

#include "stdint.h"

#define MAP_WIDTH 24
#define MAP_HEIGTH 32

/* world_map holds 0 (open ground) or a wall type, 1..NUM_WALL_TYPES. Every
   wall type shows a picture: TEX_W texels across a cell and TEX_H up a wall,
   each one of TEX_COLORS colors of the type's own. Wall type t shows picture
   wall_texture[t - 1] (some types share one) in its colors wall_palettes[t -
   1]. A picture row is 2 bytes: texel u (0..7, from the left as you face the
   wall) shows color (bit u of byte 0) + 2 * (bit u of byte 1). */
#define NUM_WALL_TYPES 18
#define NUM_TEXTURES 11
#define TEX_W 8
#define TEX_H 16
#define TEX_COLORS 4

/* The guns for sale (main.c), each on a board on a wall: the rifle (wall type
   RACK_WALL) at cell (RACK_X, RACK_Y) of the guardhouse's back wall, and the
   shotgun (SHOTGUN_WALL) at cell (SHOTGUN_X, SHOTGUN_Y) of the boathouse's.
   You buy one from the cell beside it (not across a corner), facing it: each
   has just one open cell beside it, (2, 4) and (18, 2). The shotgun's board
   shows the rifle's picture in its own colors. */
#define RACK_WALL 9
#define RACK_X 1
#define RACK_Y 4
#define SHOTGUN_WALL 10
#define SHOTGUN_X 18
#define SHOTGUN_Y 1

/* More for sale, each on a wall bought from a cell beside it (main.c): the
   locked doors, DOOR_WALL (the cell wing's four, at (9, 4), (14, 4), (11, 10)
   and (12, 10): they open together) and DOOR_WALL + 1 (the chapel's two, at
   (7, 15) and (7, 16), together too); and the machines: RELOAD_WALL (faster
   reloads) at (11, 1), at the far end of the cell wing, and beside it
   RAPID_WALL (rapid fire) at (12, 1); the pack-a-punch machine PAP_WALL at
   (1, 15), at the chapel's altar, which upgrades the gun in your hands;
   SKIN_WALL (a thick skin: more health) at (1, 28), in the infirmary;
   RUN_WALL (running faster) at (11, 15), on the watch tower in the rotunda;
   and LIFE_WALL (a spare life) at (11, 30), at the far end of the mess
   wing. */
#define DOOR_WALL 11
#define NUM_DOORS 2
#define RELOAD_WALL 13
#define SKIN_WALL 14
#define PAP_WALL 15
#define RUN_WALL 16
#define RAPID_WALL 17
#define LIFE_WALL 18

extern const uint8_t world_map[MAP_WIDTH][MAP_HEIGTH];

extern const uint8_t wall_textures[NUM_TEXTURES][TEX_H][2]; /* row by row, the top row first */
extern const uint8_t wall_texture[NUM_WALL_TYPES];
extern const uint16_t wall_palettes[NUM_WALL_TYPES][TEX_COLORS];

/* What has been bought (main.c): bit d (0 or 1) set = door type DOOR_WALL + d
   is open, no wall at all any more; the upgrades and the upgraded gun use the
   bits above. */
extern uint8_t owned;

/* The wall type of cell (x, y), or 0: open ground, or a door that is open
   (map.c: one copy, for main.c and is_wall() alike) */
uint8_t map_cell(uint8_t x, uint8_t y);

/* The wall type at map position (x, y), both x256 (map_cell()): 0 = no wall */
uint8_t is_wall(int16_t x, int16_t y);
#endif