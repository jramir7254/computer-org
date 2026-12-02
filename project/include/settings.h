#ifndef SETTINGS_H
#define SETTINGS_H
#include <msp430.h>
#include "util.h"

/* ================================================================ */
/*  Settings                                                        */
/* ================================================================ */

#define FIX 256                            /* Default: 256  | fixed-point: 256 means 1.0 */
#define COL_WIDTH 1                        /* Default: 2    | each ray draws a 2-pixel-wide strip */
#define NUM_COLS (screenWidth / COL_WIDTH) /* 64 rays */

#define MOVE_STEP 40 /* Default: 40    | 40/256 = ~0.16 cells per update */
#define TURN_STEP 6  /* Default: 6     | 6/256 of a full turn = ~8 degrees */
#define PLANE_LEN FIX

/* Default: 169   | 0.66 * 256: field of view (~66 degrees) */
#define MAX_DDA 64    /* Default: 64    | safety limit on grid steps per ray */
#define INPUT_TICKS 8 /* Default: 8     | check buttons every 8 WDT ticks (~30/sec) */

#define CEILING_COLOR COLOR_BLACK
#define FLOOR_COLOR COLOR_CHOCOLATE

#define RED_LED BIT6 /* on while the CPU is awake (P1.0 belongs to the LCD) */

#define SW_LEFT BIT0  /* P2.0 */
#define SW_FWD BIT1   /* P2.1 */
#define SW_BACK BIT2  /* P2.2 */
#define SW_RIGHT BIT3 /* P2.3 */
#define SWITCHES (SW_LEFT | SW_FWD | SW_BACK | SW_RIGHT)

#define SW_ACTION BIT3

#endif
