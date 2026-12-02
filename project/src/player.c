#include "player.h"
#include "settings.h"
#include "trig.h"
#include "map.h"

void update_vectors(Player *player)
{
    player->dir_x = cos_8(player->angle);
    player->dir_y = sin_8(player->angle);
    player->plane_x = (int16_t)(((int32_t)player->dir_y * PLANE_LEN) >> 8);  /* camera plane: 90 degrees */
    player->plane_y = (int16_t)((-(int32_t)player->dir_x * PLANE_LEN) >> 8); /* from dir, 0.66 long      */
}

/* Read held buttons, move the player. Returns 1 if anything changed. */
uint8_t update_player(Player *player)
{
    uint8_t held = ~P2IN & SWITCHES; /* pressed = 0 with pull-ups, so invert */
    uint8_t moved = 0;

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
    if (moved)
        update_vectors(player);

    int16_t step = 0;
    if (held & SW_FWD)
        step = MOVE_STEP;
    if (held & SW_BACK)
        step = -MOVE_STEP;

    if (step)
    {
        int16_t nx = player->x + (int16_t)(((int32_t)player->dir_x * step) >> 8);
        int16_t ny = player->y + (int16_t)(((int32_t)player->dir_y * step) >> 8);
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
