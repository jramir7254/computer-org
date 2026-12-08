#ifndef RENDERER_H
#define RENDERER_H
#include "stdint.h"
#include "sprites.h"

/* One raycaster column (COL_WIDTH wide, the 3D view's VIEW_H rows): ceiling,
   wall, then floor, sent as one LCD area. top + wall <= VIEW_H. */
void render_column(uint8_t x, uint8_t top, uint8_t wall, uint16_t color);

#endif