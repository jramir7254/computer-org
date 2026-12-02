#include <msp430.h>
#include <stdint.h>
#include <clocksTimer.h>
#include "util.h"
#include "player.h"
#include "map.h"
#include "settings.h"
#include "sprites.h"
#include "renderer.h"
#include "draw.h"
static void render(void);

Player player = {0, 0, 0, 0, 13 * FIX + FIX / 2, 9 * FIX + FIX / 2, 128};

/* ================================================================ */
/*  Rendering                                                       */
/* ================================================================ */

/* What each column showed last frame, so unchanged columns can be skipped */
static uint8_t last_top[NUM_COLS];
static uint8_t last_look[NUM_COLS];
static int first_render = 1;
static int fired = 0;

void buzzer_set_period(unsigned short cycles) /* buzzer clock = 2 MHz */
{
    CCR0 = cycles;
    CCR1 = cycles >> 1; /* switch halfway through: a clean square wave */
}

uint8_t action()
{
    static int fire_tick = 0;
    uint8_t held = ~P1IN & SW_ACTION;
    if (held && !fired)
    {
        fired = 1;
    }
    else if (fired)
    {
        fire_tick++;
    }

    if (fired && fire_tick <= 20)
    {
        buzzer_set_period(0x07FF);
        // render_sprite(GUNSHOT_SPRITE_COL, GUNSHOT_SPRITE_ROW, &gunshot_sprite, 2);

        render_sprite(GUNSHOT_SPRITE_COL, GUNSHOT_SPRITE_ROW, &gunshot_sprite, 2);
    }

    else if (fired && fire_tick <= 25)
    {
        render_sprite(GUN_SPRITE_COL, GUN_SPRITE_ROW - 5, &gun_sprite, 2);
    }
    else if (fire_tick >= 25)
    {
        render();
        buzzer_set_period(0);
        fire_tick = 0;
        fired = 0;
    }

    return held;
}

/**
 * @brief
 *
 * @note Window refers to planeX and planeY
 */
static void render(void)
{
    for (uint8_t col = 0; col < NUM_COLS; col++)
    {

        /*

        @claude: x from -256 (left edge) to +256 (right edge), middle of the column

        @note cam refers to a section of the window

        @example: camX = 2 × (col + 0.5) / 64 − 1
        - The negative 1 is so the ray goes left or right I think.
        - Nevermind its so that range goes back to -1 - 0 - 1
        - col + 0.5 is to get the middle of the strip
        - The 2 is so that section scale matches window scale
        -

        */
        int16_t camX = (int16_t)((((int32_t)col * 2 + 1) * FIX) / NUM_COLS) - FIX;

        /**
         * @brief camX is where on the window and ray x and y are the actual position coords.
         *
         */
        int16_t rayX = player.dir_x + (int16_t)(((int32_t)player.plane_x * camX) >> 8);
        int16_t rayY = player.dir_y + (int16_t)(((int32_t)player.plane_y * camX) >> 8);

        int16_t mapX = player.x >> 8, mapY = player.y >> 8;     /* which cell we're in */
        int16_t fracX = player.x & 255, fracY = player.y & 255; /* where inside that cell */

        /* distance to cross one whole cell in X / Y (x256). 65536 / ray = 256 * (256 / ray) */
        int32_t deltaX = rayX ? 65536L / (rayX < 0 ? -rayX : rayX) : 0x7FFFFFL;
        int32_t deltaY = rayY ? 65536L / (rayY < 0 ? -rayY : rayY) : 0x7FFFFFL;

        int8_t stepX, stepY;
        int32_t sideX, sideY; /* distance to the next X / Y line */
        if (rayX < 0)
        {
            stepX = -1;
            sideX = (fracX * deltaX) >> 8;
        }
        else
        {
            stepX = 1;
            sideX = ((FIX - fracX) * deltaX) >> 8;
        }
        if (rayY < 0)
        {
            stepY = -1;
            sideY = (fracY * deltaY) >> 8;
        }
        else
        {
            stepY = 1;
            sideY = ((FIX - fracY) * deltaY) >> 8;
        }

        /* DDA: hop to whichever grid line is closer until we're inside a wall */
        uint8_t side = 0, hit = 0;
        for (uint8_t i = 0; i < MAX_DDA && !hit; i++)
        {
            if (sideX < sideY)
            {
                sideX += deltaX;
                mapX += stepX;
                side = 0;
            }
            else
            {
                sideY += deltaY;
                mapY += stepY;
                side = 1;
            }
            hit = world_map[mapX][mapY];
        }
        if (hit >= NUM_WALL_COLORS)
            hit = 0;

        /* straight-ahead distance (no fisheye), x256 */
        int32_t dist = side ? sideY - deltaY : sideX - deltaX;
        if (dist < 8)
            dist = 8; /* avoid giant / divide-by-zero */

        int32_t h = ((int32_t)screenHeight * FIX) / dist; /* wall height in pixels */
        if (h > screenHeight)
            h = screenHeight;
        uint8_t wall = (uint8_t)h;
        uint8_t top = (screenHeight - wall) / 2;

        /* skip the column if it looks exactly like last frame */
        uint8_t look = (uint8_t)(hit * 2 + side);
        // if (top == last_top[col] && look == last_look[col])
        //     continue;
        last_top[col] = top;
        last_look[col] = look;

        uint16_t color = wall_colors[hit];
        if (side)
            color = (color >> 1) & 0x7BEF; /* darker: halve each of the B, G, R fields separately */

        uint8_t x = col * COL_WIDTH;
        render_strip(x, 0, top, CEILING_COLOR);
        render_strip(x, top, wall, color);

        // if (!first_render && !fired && x >= GUN_SPRITE_COL && x <= GUN_SPRITE_COL + GUN_SPRITE_W * 2)
        // {
        //     render_strip(x, top + wall, screenHeight - top - wall - GUN_SPRITE_H, FLOOR_COLOR);

        //     continue;
        // }
        render_strip(x, top + wall, screenHeight - top - wall, FLOOR_COLOR);
    }
    fillRectangle(0, GUN_SPRITE_ROW, screenWidth, 1, COLOR_RED);
    fillRectangle(GUN_SPRITE_COL, 0, 1, screenHeight, COLOR_BLUE);
    fillRectangle(GUN_SPRITE_COL + GUN_SPRITE_W * 2, 0, 1, screenHeight, COLOR_GREEN);
    // render_sprite(GUNSHOT_SPRITE_COL, GUNSHOT_SPRITE_ROW, &gunshot_sprite, 2);

    render_sprite(GUN_SPRITE_COL, GUN_SPRITE_ROW, &gun_sprite, 2);
    render_sprite(0, screenHeight / 2, &zombie_sprite, 1);
}

/* ================================================================ */
/*  Main + tick                                                     */
/* ================================================================ */

int main(void)
{
    configureClocks(); /* stop watchdog, 16 MHz CPU, 2 MHz SMCLK */
    lcd_init();

    P1OUT &= ~RED_LED; /* "CPU busy" LED */
    P1DIR |= RED_LED;

    P1DIR &= ~SW_ACTION; /* buttons: inputs with pull-ups, polled */
    P1REN |= SW_ACTION;
    P1OUT |= SW_ACTION;

    P2DIR &= ~SWITCHES; /* buttons: inputs with pull-ups, polled */
    P2REN |= SWITCHES;
    P2OUT |= SWITCHES;

    timerAUpmode();

    P2SEL2 &= ~(BIT6 | BIT7);
    P2SEL &= ~BIT7;
    P2SEL |= BIT6;
    P2DIR |= BIT6;

    clearScreen(COLOR_BLACK);

    for (uint8_t c = 0; c < NUM_COLS; c++)
        last_top[c] = 0xFF; /* force every column to draw the first time */

    update_vectors(&player);
    render();
    first_render = 0;

    enableWDTInterrupts(); /* ~250 ticks per second */

    while (1)
    {
        P1OUT &= ~RED_LED;
        __bis_SR_register(LPM0_bits | GIE); /* sleep until the tick wakes us */
        P1OUT |= RED_LED;

        if (update_player(&player))
        {
            render();
            // action();
        }
        action();

        // if((action() && !fired))
    }
}

void __interrupt_vec(WDT_VECTOR) WDT(void)
{
    static uint8_t ticks = 0;
    if (++ticks >= INPUT_TICKS)
    {
        ticks = 0;
        __bic_SR_register_on_exit(CPUOFF); /* wake main to check the buttons */
    }
}