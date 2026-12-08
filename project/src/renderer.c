#include "renderer.h"
#include "draw.h"
#include "settings.h"

void render_column(uint8_t x, uint8_t top, uint8_t wall, uint16_t color)
{
    /* Only the 3D view, its rows 0..VIEW_H-1 (screen rows VIEW_Y and down): the
       HUD above and the status bar below are never touched.
       top + wall must be at most VIEW_H (render_world() cuts tall walls down).
       The row range is the same for every column, so lcd_setArea() only
       re-sends the column range after the first one. */
    lcd_setArea(x, VIEW_Y, x + COL_WIDTH - 1, VIEW_Y + VIEW_H - 1);
    lcd_streamColor(CEILING_COLOR, (uint16_t)top * COL_WIDTH);
    lcd_streamColor(color, (uint16_t)wall * COL_WIDTH);
    lcd_streamColor(FLOOR_COLOR, (uint16_t)(VIEW_H - top - wall) * COL_WIDTH);
}

/* render_strip() and render_sprite() are gone: the game draws every column,
   sprites and gun included, through render_world() in main.c, and the board's
   flash had no room left for code nothing calls. */

// void render_sprite(uint8_t col, uint8_t row, const Sprite *sprite, uint8_t scale)
// {
//     uint8_t r, c, start, idx;

//     for (r = 0; r < sprite->height; r++)
//     {
//         c = 0;
//         while (c < sprite->width)
//         {
//             // Manual 2D indexing: row * width + col
//             idx = sprite->mask[r * sprite->width + c];
//             start = c;

//             /* merge a run of same-colored pixels into one rectangle */
//             while (c < sprite->width && sprite->mask[r * sprite->width + c] == idx)
//                 c++;

//             if (idx != 0)
//             {
//                 fillRectangle(col + start * scale, row + r * scale,
//                               (c - start) * scale, scale,
//                               sprite->palette[idx]);
//             }
//         }
//     }
// }
