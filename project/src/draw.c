/** \file lcddraw.c
 *  \brief Adapted from RobG's EduKit
 *
 *  OPTIMIZED VERSION: same functions, same pictures.
 *   - fillRectangle() streams pixels with lcd_fillArea(): no software
 *     multiply (width * height) and no function call per pixel.
 *   - fillRectangle() with width 0 or height 0 sends nothing.
 *   - drawChar5x7() looks up its letter once instead of once per pixel.
 */
#include "util.h"
#include "draw.h"
/** Draw single pixel at x,row
 *
 *  \param col Column to draw to
 *  \param row Row to draw to
 *  \param colorBGR Color of pixel in BGR
 */
void drawPixel(uint8_t col, uint8_t row, uint16_t colorBGR)
{
    lcd_setArea(col, row, col, row);
    lcd_writeColor(colorBGR);
}

/** Fill rectangle
 *
 *  \param colMin Column start
 *  \param rowMin Row start
 *  \param width Width of rectangle
 *  \param height height of rectangle
 *  \param colorBGR Color of rectangle in BGR
 */
void fillRectangle(uint8_t colMin, uint8_t rowMin, uint8_t width, uint8_t height,
                   uint16_t colorBGR)
{
    if (width == 0 || height == 0)
        return; /* nothing to draw */
    lcd_setArea(colMin, rowMin, colMin + width - 1, rowMin + height - 1);
    lcd_fillArea(colorBGR, width, height);
}

/** Clear screen (fill with color)
 *
 *  \param colorBGR The color to fill screen
 */
void clearScreen(uint16_t colorBGR)
{
    fillRectangle(0, 0, screenWidth + 2, screenHeight + 1, colorBGR);
}

/** 5x7 font - this function draws background pixels
 *  Adapted from RobG's EduKit
 */
void drawChar5x7(uint8_t rcol, uint8_t rrow, char c,
                 uint16_t fgColorBGR, uint16_t bgColorBGR)
{
    uint8_t k = (uint8_t)(c - 0x20);
    if (k >= FONT_GLYPHS)
        k = 0;                                /* past 'Z' (or a control code): a blank */
    const unsigned char *glyph = font_5x7[k]; /* this letter's 5 columns */
    uint8_t bit = 0x01;
    uint8_t row, col;

    lcd_setArea(rcol, rrow, rcol + 4, rrow + 7); /* relative to requested col/row */
    for (row = 0; row < 8; row++, bit <<= 1)
        for (col = 0; col < 5; col++)
            lcd_writeColor((glyph[col] & bit) ? fgColorBGR : bgColorBGR);
}

/** Draw string at col,row
 *  Type:
 *  FONT_SM - small (5x8,) FONT_MD - medium (8x12,) FONT_LG - large (11x16)
 *  FONT_SM_BKG, FONT_MD_BKG, FONT_LG_BKG - as above, but with background color
 *  Adapted from RobG's EduKit
 *
 *  \param col Column to start drawing string
 *  \param row Row to start drawing string
 *  \param string The string
 *  \param fgColorBGR Foreground color in BGR
 *  \param bgColorBGR Background color in BGR
 */
void drawString5x7(uint8_t col, uint8_t row, char *string,
                   uint16_t fgColorBGR, uint16_t bgColorBGR)
{
    uint8_t cols = col;
    while (*string)
    {
        drawChar5x7(cols, row, *string++, fgColorBGR, bgColorBGR);
        cols += 6;
    }
}

/** Draw rectangle outline
 *
 *  \param colMin Column start
 *  \param rowMin Row start
 *  \param width Width of rectangle
 *  \param height Height of rectangle
 *  \param colorBGR Color of rectangle in BGR
 */
void drawRectOutline(uint8_t colMin, uint8_t rowMin, uint8_t width, uint8_t height,
                     uint16_t colorBGR)
{
    /**< top & bot */
    fillRectangle(colMin, rowMin, width, 1, colorBGR);
    fillRectangle(colMin, rowMin + height, width, 1, colorBGR);

    /**< left & right */
    fillRectangle(colMin, rowMin, 1, height, colorBGR);
    fillRectangle(colMin + width, rowMin, 1, height, colorBGR);
}