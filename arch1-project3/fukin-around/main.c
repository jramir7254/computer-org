/* simpledemo.c — a stripped-down version of wakedemo
 *
 * A white square slides left to right across a blue screen.
 * Hold SW1 (P2.0) on the LCD board to turn it yellow.
 *
 * Same idea as wakedemo:
 *   - the watchdog interrupt does the quick math and says "redraw"
 *   - main does the slow drawing, then goes back to sleep
 */

#include <msp430.h>
#include <libTimer.h>
#include "lcdutils.h"
#include "lcddraw.h"
#include <stdint.h>

#define SW1 BIT0 /* first button on the LCD board: P2.0 */
#define SIZE 10  /* square is 10 x 10 pixels */
#define ROW 70   /* square stays on this row */

/* Shared between the interrupt and main, so they must be volatile */
volatile int squareCol = 0; /* where the square SHOULD be */
volatile u_int squareColor = COLOR_WHITE;
volatile int needRedraw = 1; /* 1 = main has drawing to do */

static const uint8_t gun[25][25] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 4, 3, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 4, 3, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 2, 3, 2, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 5, 3, 4, 2, 5, 5, 2, 3, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 5, 3, 4, 4, 2, 2, 3, 3, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 5, 2, 4, 4, 4, 4, 3, 3, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 5, 2, 3, 4, 4, 3, 3, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 5, 5, 3, 2, 2, 2, 1, 1, 5, 7, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 8, 5, 5, 2, 5, 5, 5, 1, 1, 5, 7, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 8, 9, 9, 5, 5, 5, 5, 5, 1, 1, 11, 7, 7, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 8, 9, 10, 7, 1, 1, 1, 1, 1, 1, 7, 7, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 8, 9, 10, 10, 10, 7, 6, 6, 6, 6, 7, 8, 8, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 8, 9, 9, 10, 10, 10, 9, 9, 9, 8, 8, 8, 8, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 8, 8, 9, 10, 10, 10, 10, 9, 9, 9, 8, 8, 8, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 8, 8, 7, 9, 10, 9, 9, 9, 9, 8, 8, 8, 8, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 8, 8, 8, 8, 9, 9, 8, 8, 8, 8, 8, 8, 7, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 7, 7, 7, 7, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 4, 4, 3, 4, 4, 3, 4, 7, 7, 7, 7, 7, 4, 4, 3, 4, 3, 0, 0, 0, 0, 0},
    {0, 0, 0, 4, 4, 4, 3, 3, 3, 2, 7, 7, 7, 7, 2, 3, 4, 4, 4, 3, 3, 0, 0, 0, 0},
    {0, 0, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2, 2, 2, 3, 3, 4, 4, 3, 3, 2, 2, 0, 0, 0},
    {0, 3, 4, 4, 3, 3, 3, 2, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 3, 4, 4, 3, 2, 0, 0},
    {0, 3, 4, 3, 3, 3, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 3, 3, 4, 4, 3, 3, 2, 2, 0},
    {2, 4, 4, 3, 3, 2, 2, 2, 3, 3, 3, 4, 4, 3, 3, 3, 3, 4, 3, 3, 3, 2, 2, 2, 2},
};

/* Hand / brown ramp, darkest to lightest */
#define COLOR_DEEP_BROWN 0x1169     /* #4A2C10 */
#define COLOR_DARK_BROWN 0x19CD     /* #6A3A18 */
#define COLOR_HAND_SHADOW 0x2AD5    /* #A85A28 */
#define COLOR_HAND 0x43DA           /* #D07840 */
#define COLOR_HAND_LIGHT 0x64DC     /* #E09860 */
#define COLOR_HAND_HIGHLIGHT 0x9DDD /* #E8B898 */

static const u_int slime_palette[12] = {
    WHITE,                // 0  background / transparent
    BLACK,                // 1  black
    COLOR_DARK_GRAY,      // 2  dark gray
    COLOR_MID_GRAY,       // 3  mid gray
    COLOR_GRAY,           // 4  light gray
    BLACK,                // 5  near-black (helmet outline)
    COLOR_DARK_BROWN,     // 6  brown, mouth          (was COLOR_SIENNA)
    COLOR_HAND_SHADOW,    // 7  dark orange           (was COLOR_CHOCOLATE)
    COLOR_HAND,           // 8  orange, body          (was COLOR_DARK_ORANGE)
    COLOR_HAND_LIGHT,     // 9  light orange          (was COLOR_ORANGE)
    COLOR_HAND_HIGHLIGHT, // 10 peach highlight       (was COLOR_TAN)
    COLOR_DEEP_BROWN,     // 11 dark brown            (was COLOR_BROWN)
};

#define SLIME_W 25
#define SLIME_H 25

/* Put slime[25][25], slime_palette[12] and the gray #defines here (or in a header) */

/** Draw slime sprite with index 0 transparent
 *
 *  \param col   Left column on screen
 *  \param row   Top row on screen
 *  \param scale Size of each sprite pixel (1 = 25x25, 2 = 50x50, ...)
 */
void drawSlime(u_char col, u_char row, u_char scale)
{
    u_char r, c, start, idx;

    for (r = 0; r < SLIME_H; r++)
    {
        c = 0;
        while (c < SLIME_W)
        {
            idx = gun[r][c];
            start = c;

            /* merge a run of same-colored pixels into one rectangle */
            while (c < SLIME_W && gun[r][c] == idx)
                c++;

            if (idx != 0)
            {
                fillRectangle(col + start * scale, row + r * scale,
                              (c - start) * scale, scale,
                              slime_palette[idx]);
            }
        }
    }
}

/** Draw slime sprite in one pass (faster, no transparency)
 *
 *  \param col        Left column on screen
 *  \param row        Top row on screen
 *  \param scale      Size of each sprite pixel
 *  \param bgColorBGR Color used for index 0 pixels
 */
void drawSlimeOpaque(u_char col, u_char row, u_char scale, u_int bgColorBGR)
{
    u_char r, c, sx, sy, idx;
    u_int color;

    lcd_setArea(col, row,
                col + SLIME_W * scale - 1,
                row + SLIME_H * scale - 1);

    for (r = 0; r < SLIME_H; r++)
    {
        for (sy = 0; sy < scale; sy++)
        { /* repeat each sprite row */
            for (c = 0; c < SLIME_W; c++)
            {
                idx = gun[r][c];
                color = idx ? slime_palette[idx] : bgColorBGR;
                for (sx = 0; sx < scale; sx++) /* repeat each sprite pixel */
                    lcd_writeColor(color);
            }
        }
    }
}

int main(void)
{
    /* ---- Step 1: setup ---- */
    configureClocks(); /* 16 MHz CPU, stop watchdog */
    lcd_init();        /* start the screen */
    clearScreen(COLOR_BLUE);

    P2REN |= SW1;  /* button: pull-up resistor on */
    P2OUT |= SW1;  /*   (reads 1 when not pressed) */
    P2DIR &= ~SW1; /*   input */

    enableWDTInterrupts(); /* ~250 interrupts per second */
    or_sr(0x8);            /* GIE: allow interrupts */

    int drawnCol = squareCol; /* where the square IS on screen */

    drawSlimeOpaque(50, 50, 2, BLACK);

    /* ---- Step 2: draw when told to, otherwise sleep ---- */
    while (1)
    {
        // if (needRedraw)
        // {
        //     needRedraw = 0;
        //     fillRectangle(drawnCol, ROW, SIZE, SIZE, COLOR_BLUE); /* erase old */
        //     drawnCol = squareCol;
        //     fillRectangle(drawnCol, ROW, SIZE, SIZE, squareColor); /* draw new */
        // }
        or_sr(0x10); /* CPU off until the interrupt wakes us */
    }
}

/* ---- Step 3: the watchdog interrupt (about 250 times per second) ---- */
void __interrupt_vec(WDT_VECTOR) WDT()
{
    static int ticks = 0;
    if (++ticks < 25) /* only act every 25 ticks (~10 per second) */
        return;       /* returning here: CPU goes back to sleep */
    ticks = 0;

    /* move the square right; wrap to the left edge at the end */
    squareCol += 2;
    if (squareCol > screenWidth - SIZE)
        squareCol = 0;

    /* button pressed reads 0 */
    if (P2IN & SW1)
        squareColor = COLOR_WHITE;
    else
        squareColor = COLOR_YELLOW;

    needRedraw = 1;
    __bic_SR_register_on_exit(CPUOFF); /* wake main up when we return */
}
