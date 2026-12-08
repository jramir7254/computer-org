#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>

typedef struct
{
    int16_t dir_x; /* (the camera plane: (dir_y, -dir_x), as long: PLANE_LEN == 256) */
    int16_t dir_y;
    int16_t x;
    int16_t y;
    uint8_t angle;
    uint8_t map; /* both turn buttons held: the island map shows in place of the 3D view */
} Player;

#define RUN_BIT 0x20 /* bit of owned (map.h): the running upgrade is yours (main.c) */
void update_vectors(Player *player);
uint8_t update_player(Player *player);
#endif