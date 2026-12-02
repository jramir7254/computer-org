#ifndef RENDERER_H
#define RENDERER_H
#include "stdint.h"
#include "sprites.h"

void render_strip(uint8_t x, uint8_t y, uint8_t h, uint16_t color);
void render_sprite(uint8_t col, uint8_t row, const Sprite *sprite, uint8_t scale);

#endif