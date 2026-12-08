/** \file lcdutils.c:
 *
 *  \brief Created on: 10/19/2016
 *  Author: Eric Freudenthal & David Pruitt
 *  Derived from EduKit code by RobG
 *  Chip select: P1.0
 *  Data/Cmd: P1.4
 *  Buzzer: P2.6 (default)
 *
 *  OPTIMIZED VERSION: same functions, same pictures, less waiting.
 *   1. Keeps the SPI busy. The SPI hardware has a 1-byte waiting spot
 *      (UCB0TXBUF). The original waited for each byte to completely leave
 *      (UCBUSY) before loading the next one. This version only waits for the
 *      waiting spot to be free (UCB0TXIFG), so the next byte is ready while
 *      the current one is still going out.
 *   2. Sets the D/C pin only when switching between command and data,
 *      not before every byte.
 *   3. lcd_setArea() skips the column window or the row window when it is
 *      the same as the last call (the screen remembers it).
 *   4. New lcd_fillArea(): one color, many pixels, no per-pixel function call.
 *   5. New lcd_streamColor(): like lcd_fillArea() but for any number of
 *      pixels, so one area can be painted in several color bands.
 *
 *  Rule that keeps this correct: the D/C pin may only change after every
 *  byte has completely left (spi_finish()), because the screen reads D/C
 *  at the end of each byte.
 */

#include "util.h"
#include "msp430.h"

uint8_t _orientation = 0;

/** LCD pin definitions*/
/** SCLK & MOSI*/
#define LCD_SPI_OUT P1OUT
#define LCD_SPI_DIR P1DIR
#define LCD_SPI_SEL P1SEL
#define LCD_SPI_SEL2 P1SEL2
#define LCD_SCLK_PIN BIT5
#define LCD_MOSI_PIN BIT7

/** Chip select */
#define LCD_CS_PIN BIT0
#define LCD_CS_DIR P1DIR
#define LCD_CS_OUT P1OUT

/** CS convenience defines */
#define LCD_SELECT() LCD_CS_OUT &= ~LCD_CS_PIN
#define LCD_DESELECT()

/** Data/command */
#define LCD_DC_PIN BIT4
#define LCD_DC_DIR P1DIR
#define LCD_DC_OUT P1OUT

/** D/C convenience defines */
#define LCD_DC_LO() LCD_DC_OUT &= ~LCD_DC_PIN
#define LCD_DC_HI() LCD_DC_OUT |= LCD_DC_PIN

/** LCD driver IC specific defines */
#define SWRESET 0x01
#define SLEEPOUT 0x11
#define DISPON 0x29
#define CASETP 0x2A
#define PASETP 0x2B
#define RAMWRP 0x2C
#define MADCTL 0x36
#define COLMOD 0x3A
#define GMCTRP1 0xE0
#define GMCTRN1 0xE1

/** 1: skip the column/row window when it hasn't changed (optimization 3).
 *  If drawings ever land in the wrong place on your board, set this to 0. */
#ifndef LCD_REMEMBER_AREA
#define LCD_REMEMBER_AREA 1
#endif

#define ALWAYS_INLINE static inline __attribute__((always_inline))

static uint8_t dc_is_data; /**< 1: D/C pin says "data", 0: "command" */

static uint8_t area_known;                                 /**< 0: the window below is unknown (after init) */
static uint8_t area_col0, area_col1, area_row0, area_row1; /**< last window sent */

/** Set up onboard LCD's SPI and control pins */
static void setUpSPIforLCD()
{
    LCD_DC_OUT |= LCD_DC_PIN;
    LCD_DC_DIR |= LCD_DC_PIN;
    dc_is_data = 1; /* D/C starts high = data */

    LCD_CS_OUT |= LCD_CS_PIN;
    LCD_CS_DIR |= LCD_CS_PIN;

    LCD_SPI_OUT |= LCD_SCLK_PIN;
    LCD_SPI_DIR |= LCD_SCLK_PIN;
    LCD_SPI_OUT |= LCD_MOSI_PIN;
    LCD_SPI_DIR |= LCD_MOSI_PIN;
    LCD_SPI_SEL |= LCD_SCLK_PIN + LCD_MOSI_PIN;
    LCD_SPI_SEL2 |= LCD_SCLK_PIN + LCD_MOSI_PIN;

    UCB0CTL1 |= UCSWRST;
    UCB0CTL0 = UCCKPH + UCMSB + UCMST + UCSYNC; /**< 3-pin, 8-bit SPI master */
    UCB0CTL1 |= UCSSEL_2;                       /**< SMCLK */
    UCB0BR0 = 0x01;                             /**< 1:1 (SPI clock = SMCLK) */
    UCB0BR1 = 0;
    UCB0CTL1 &= ~UCSWRST;
    LCD_SELECT();
}

/* ------------------------------------------------------------------ */
/*  Low-level SPI                                                      */
/* ------------------------------------------------------------------ */

/** Queue one byte. Waits only until the 1-byte waiting spot is free. */
ALWAYS_INLINE void spi_put(uint8_t b)
{
    while (!(IFG2 & UCB0TXIFG))
        ; /**< waiting spot (TXBUF) free? */
    UCB0TXBUF = b;
}

/** Wait until every queued byte has completely left the chip. */
ALWAYS_INLINE void spi_finish(void)
{
    while (!(IFG2 & UCB0TXIFG))
        ; /**< last byte moved into the shift register... */
    while (UCB0STAT & UCBUSY)
        ; /**< ...and finished shifting out */
}

/** Make sure the D/C pin says "data" (changes it only if needed). Not
 *  inlined: it runs once per area or command, never per pixel, and one copy
 *  is smaller than one in every caller. */
static __attribute__((noinline)) void data_mode(void)
{
    if (!dc_is_data)
    {
        spi_finish(); /**< the command byte must finish first */
        LCD_DC_HI();
        dc_is_data = 1;
    }
}

/** Write data to LCD */
ALWAYS_INLINE void lcd_writeData(uint8_t data)
{
    data_mode();
    spi_put(data);
}

void lcd_writeColor(uint16_t colorBGR)
{
    data_mode();
    spi_put(colorBGR >> 8); /**< high byte first, same as the original */
    spi_put(colorBGR);      /**< low byte */
}

/** Send the same color to width x height pixels (call lcd_setArea() first). */
void lcd_fillArea(uint16_t colorBGR, uint8_t width, uint8_t height)
{
    uint8_t hi = colorBGR >> 8; /**< split the color once, not per pixel */
    uint8_t lo = colorBGR;

    data_mode(); /**< set D/C once for the whole area */
    while (height--)
    { /**< rows x columns: no multiply needed */
        uint8_t n = width;
        while (n--)
        {
            spi_put(hi);
            spi_put(lo);
        }
    }
}

/** Send the same color to the next count pixels of the current area.
 *  Unlike lcd_fillArea() it does not have to cover the whole area, so
 *  several calls in a row can paint one area in bands (e.g. a raycaster
 *  column: ceiling, wall, floor) after a single lcd_setArea(). */
void lcd_streamColor(uint16_t colorBGR, uint16_t count)
{
    /* The color's high byte: swpb swaps the two bytes in one instruction,
       where >> 8 is a helper call's 8-step loop on this chip (and the game
       calls this more than a thousand times a frame) */
#ifdef __MSP430__
    uint16_t sw = colorBGR;
    __asm__("swpb %0" : "+r"(sw));
    uint8_t hi = sw;
#else
    uint8_t hi = colorBGR >> 8;
#endif
    uint8_t lo = colorBGR;

    data_mode();
    while (count--)
    {
        spi_put(hi);
        spi_put(lo);
    }
}

/** Write command to LCD (private) */
void _writeCommand(uint8_t command)
{
    if (dc_is_data)
    {
        spi_finish(); /**< the last data byte must finish first */
        LCD_DC_LO();  /**< specify sending a command */
        dc_is_data = 0;
    }
    spi_put(command); /**< send command */
}

/** Long delay (private) */
void _delay(uint8_t x10ms)
{
    while (x10ms > 0)
    {
        __delay_cycles(160000);
        x10ms--;
    }
}

/** One window command (CASET or PASET) and its first and last line, each
 *  sent as 2 bytes, high byte 0. D/C is set to "data" once for all 4 bytes.
 *  Always inlined: a call here would sit under lcd_setArea() on the game's
 *  deepest stack path. */
ALWAYS_INLINE void send_window(uint8_t command, uint8_t first, uint8_t last)
{
    _writeCommand(command);
    data_mode();
    spi_put(0);
    spi_put(first);
    spi_put(0);
    spi_put(last);
}

/** Set area to draw to.
 *  Skips the column window and/or the row window if it is the same as last
 *  time. The "start writing" command (RAMWR) is always sent: it moves the
 *  screen's write position back to the top-left corner of the window.
 */
void lcd_setArea(uint8_t colStart, uint8_t rowStart, uint8_t colEnd, uint8_t rowEnd)
{
    if (!area_known || colStart != area_col0 || colEnd != area_col1)
    {
        send_window(CASETP, colStart, colEnd);
        area_col0 = colStart;
        area_col1 = colEnd;
    }
    if (!area_known || rowStart != area_row0 || rowEnd != area_row1)
    {
        send_window(PASETP, rowStart, rowEnd);
        area_row0 = rowStart;
        area_row1 = rowEnd;
    }
    area_known = LCD_REMEMBER_AREA;
    _writeCommand(RAMWRP);
}

/** Initialize onboard LCD */
void lcd_init()
{
    area_known = 0; /**< the screen's window is unknown until we set it */
    setUpSPIforLCD();
    _writeCommand(SWRESET); /**< software reset */
    _delay(20);
    _writeCommand(SLEEPOUT); /**< exit sleep */
    _delay(20);
    _writeCommand(COLMOD); /**< Set Color Format 16bit */
    lcd_writeData(0x05);
    _writeCommand(DISPON); /**< display ON */

    _writeCommand(MADCTL);
    switch (ORIENTATION)
    {
    case ORIENTATION_HORIZONTAL:
        lcd_writeData(0x68);
        break;
    case ORIENTATION_VERTICAL_ROTATED:
        lcd_writeData(0x08);
        break;
    case ORIENTATION_HORIZONTAL_ROTATED:
        lcd_writeData(0xA8);
        break;
    default:
        lcd_writeData(0xC8);
    }
}