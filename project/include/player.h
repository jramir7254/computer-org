#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>

typedef struct
{
    int16_t dir_x;
    int16_t dir_y;
    int16_t plane_x;
    int16_t plane_y;
    int16_t x;
    int16_t y;
    uint8_t angle;
} Player;

void update_vectors(Player *player);
uint8_t update_player(Player *player);
#endif