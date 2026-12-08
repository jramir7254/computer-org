#include "player.h"
#include "settings.h"
#include "trig.h"
#include "map.h"

_Static_assert(PLANE_LEN == 256, "the camera plane is as long as dir: a 90-degree view");
_Static_assert(256 * RUN_STEP <= INT16_MAX && 256 * MOVE_STEP <= INT16_MAX,
               "dir (at most 256 long) times a step fits in 16 bits");

void update_vectors(Player *player)
{
    player->dir_x = cos_8(player->angle);
    player->dir_y = sin_8(player->angle); /* (the camera plane: dir turned 90 degrees, as long: (dir_y, -dir_x)) */
}

/* Read held buttons, move the player. Both turn buttons held show the map
   (player->map) and turn nothing; forward and back held together don't
   move you. Returns 1 if anything changed. */
uint8_t update_player(Player *player)
{
    uint8_t held = ~P2IN & SWITCHES; /* pressed = 0 with pull-ups, so invert */
    uint8_t moved = 0;
    uint8_t map = (held & (SW_LEFT | SW_RIGHT)) == (SW_LEFT | SW_RIGHT);

    if (map != player->map)
    {
        player->map = map; /* the map comes or goes */
        moved = 1;
    }
    else if (!map)
    { /* (one turn button at most) */
        if (held & SW_LEFT)
        {
            player->angle += TURN_STEP;
            moved = 1;
        } /* uint8_t wraps around by itself */
        if (held & SW_RIGHT)
        {
            player->angle -= TURN_STEP;
            moved = 1;
        }
    }
    if (moved)
        update_vectors(player);

    int16_t step = 0, len = (owned & RUN_BIT) ? RUN_STEP : MOVE_STEP; /* the running upgrade: farther */
    if (held & SW_FWD)
        step = len;
    if (held & SW_BACK)
        step -= len; /* both: no step (together they swap the guns: main.c) */

    if (step)
    {
        int16_t nx = player->x + ((int16_t)(player->dir_x * step) >> 8); /* (16-bit math: no */
        int16_t ny = player->y + ((int16_t)(player->dir_y * step) >> 8); /* library calls)    */
        if (!is_wall(nx, player->y))
        {
            player->x = nx;
            moved = 1;
        } /* each axis separately: */
        if (!is_wall(player->x, ny))
        {
            player->y = ny;
            moved = 1;
        } /* lets you slide along walls */
    }
    return moved;
}
