#ifndef SETTINGS_H
#define SETTINGS_H
#include <msp430.h>
#include "util.h"

/* ================================================================ */
/*  Settings                                                        */
/* ================================================================ */

#define FIX 256                            /* Default: 256  | fixed-point: 256 means 1.0 */
#define COL_WIDTH 2                        /* Default: 2    | each ray draws a 2-pixel-wide strip */
#define NUM_COLS (screenWidth / COL_WIDTH) /* 64 rays */

/* The screen is split in three: the HUD strip at the top, the 3D view under
   it, the status bar at the bottom. The 3D view's rows are counted from its
   own top (0 .. VIEW_H - 1) and sent to the screen VIEW_Y rows lower. Walls,
   world sprites, the gun and the red bars all stay inside it, so nothing ever
   draws over the HUD or the status bar (main.c draws them). */
#define HUD_H 10                              /* Default: 10   | HUD rows at the top of the screen */
#define BAR_H 26                              /* Default: 26   | status bar rows at the bottom of the screen */
#define VIEW_Y HUD_H                          /* the 3D view's top row on the screen */
#define VIEW_H (screenHeight - HUD_H - BAR_H) /* 124 rows of 3D view */
#define BAR_Y (VIEW_Y + VIEW_H)               /* 134: the status bar's top row */
#define WALL_SCALE 160                        /* Default: 160  | a wall 1 cell away is 160 px tall; the view shows its middle VIEW_H rows */

#define MOVE_STEP 40 /* Default: 40    | 40/256 = ~0.16 cells per update */
#define RUN_STEP 60  /* Default: 60    | with the running upgrade (main.c): half as far again */
#define TURN_STEP 6  /* Default: 6     | 6/256 of a full turn = ~8 degrees */
#define PLANE_LEN FIX

/* Default: 169   | 0.66 * 256: field of view (~66 degrees) */
#define MAX_DDA 64                /* Default: 64    | safety limit on grid steps per ray */
#define BOSS_SIGHT (FIX * 11 / 2) /* Default: 5.5 cells | in a boss fight (main.c): black past this far ahead */
#define GROWL_RANGE (FIX * 2)     /* Default: 2 cells | a zombie this close (in x and y) that you can't see growls (main.c) */
#define INPUT_TICKS 2             /* Default: 2     | check buttons every 2 WDT ticks (244/2 = ~122/sec) */

#define CEILING_COLOR BGR(16, 20, 36) /* night sky, overcast */
#define FLOOR_COLOR BGR(44, 48, 54)   /* wet stone */

#define RED_LED BIT6 /* on while the CPU is awake (P1.0 belongs to the LCD) */

#define SW_LEFT BIT0  /* P2.0 */
#define SW_FWD BIT1   /* P2.1 */
#define SW_BACK BIT2  /* P2.2 */
#define SW_RIGHT BIT3 /* P2.3 */
#define SWITCHES (SW_LEFT | SW_FWD | SW_BACK | SW_RIGHT)

#define SW_ACTION BIT3

#endif
// https://audio-twin.vercel.app/r/MnUXqnmYtT1SkcOSCpnptm-6WSUcZQ7P