#include "renderer.h"
#include "draw.h"
#include "settings.h"

void render_strip(uint8_t x, uint8_t y, uint8_t h, uint16_t color)
{
    if (h) /* fillRectangle(col, row, WIDTH, HEIGHT, color) */
        fillRectangle(x, y, COL_WIDTH, h, color);
}

void render_sprite(uint8_t col, uint8_t row, const Sprite *sprite, uint8_t scale)
{
    uint8_t r, c, start, idx;

    for (r = 0; r < sprite->height; r++)
    {
        c = 0;
        while (c < sprite->width)
        {
            // Manual 2D indexing: row * width + col
            idx = sprite->mask[r * sprite->width + c];
            start = c;

            /* merge a run of same-colored pixels into one rectangle */
            while (c < sprite->width && sprite->mask[r * sprite->width + c] == idx)
                c++;

            if (idx != 0)
            {
                fillRectangle(col + start * scale, row + r * scale,
                              (c - start) * scale, scale,
                              sprite->palette[idx]);
            }
        }
    }
}
