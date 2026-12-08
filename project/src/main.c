#include <msp430.h>
#include <stdint.h>
#include <string.h> /* memset() */
#include <clocksTimer.h>
#include "util.h"
#include "player.h"
#include "map.h"
#include "settings.h"
#include "sprites.h"
#include "renderer.h"
#include "draw.h"
#include "buzzer.h" /* say(gunshot), speech_tick(): add buzzer.c to the build */

/* Tables that live in the chip's information flash, outside the 16 KB of main
   flash, which leaves that for code: its segments D, C and B (0x1000-0x10BF,
   192 bytes), which the Makefile's linker script gives the section ".infoD"
   and `make load` erases before writing. Segment A holds the chip's clock
   calibration and is never touched. On the PC (host_test), ordinary tables. */
#ifdef __MSP430__
#define INFO_FLASH __attribute__((section(".infoD")))
#else
#define INFO_FLASH
#endif

#define AT(cell) ((cell) * FIX + FIX / 2) /* middle of a cell, x256 */

/* The cell a position (x256) is in, along one axis: its high byte, read as
   one byte. (This CPU shifts by more than 4 bits in a library loop, a step a
   bit, and GCC writes v >> 8 as one.) */
#define CELL(v) (((const uint8_t *)&(v))[1])
#define LOW(v) (((const uint8_t *)&(v))[0]) /* ...and where inside it (0..255) */

/* Keep x in a register as it is here: an empty instruction that GCC must
   assume changes x. Put after a conditional change of x, it keeps that a
   jump: GCC would otherwise work out the condition as a value with a shift
   by 15 (a 15-step library loop), as it does |x|. */
#define KEEP(x) __asm__("" : "+r"(x))

#define START_X (3 * FIX + FIX / 2) /* inside the guardhouse, cell (3, 4) */
#define START_Y (4 * FIX + FIX / 2)
#define START_ANGLE 0 /* facing +x, toward the guardhouse door at (5, 4) */

/* {dir_x, dir_y, x, y, angle}: start in the guardhouse */
Player player = {0, 0, START_X, START_Y, START_ANGLE};

/* ================================================================ */
/*  What is on the screen right now                                 */
/* ================================================================ */

/* What each column showed last frame, so unchanged columns can be skipped:
   its wall's height (0 .. WALL_SCALE) and look (below), in two bytes. Wall
   types up to 15: the height in last_wall, the look in last_look. Types 16
   and up, whose looks are 9 bits: WALL_SCALE + 1 + height / 2 in last_wall,
   and in last_look the look's low 7 bits (type - 16, u and side) with the
   height's low bit on top. last_wall says which of the two it is, and no two
   pictures share both bytes. last_wall holds the wall HEIGHT, not the top:
   two heights 1 pixel apart can share the same top, and then the bottom edge
   would never be redrawn. 0xFF = "redraw this column" (no picture stores it). */
static uint8_t last_wall[NUM_COLS];
static uint8_t last_look[NUM_COLS];

/* A column's look: which wall type its ray hit (hit, 1..NUM_WALL_TYPES; 0 = no
   wall in reach), which column of that type's picture (u, 0..TEX_W-1) and
   which side of the cell (side: 1 = a y side, one step darker), as
   hit << 4 | u << 1 | side. With the wall's height, which sets its size and
   its fog (wall_fog()), that is everything a column shows: the same look and
   the same height still mean the same column. */
_Static_assert(NUM_WALL_TYPES < 16 + 8 && TEX_W <= 8 && WALL_SCALE + 1 + WALL_SCALE / 2 < 0xFF,
               "last_look holds type - 16 in 3 bits and u in 3; last_wall never reaches 0xFF");

/* How far away is a wall `h` px tall (cast_ray()'s height), in 1/8 cells?
   height = WALL_SCALE * 256 / dist, so dist / 32 = WALL_SCALE * 8 / height =
   1280 / height: the height is all it takes, which saves the old wall_dist[]
   array's 64 bytes of RAM. Walls closer than 1 cell all show as height 160 (1
   cell away), so a sprite less than 1 1/8 cells away is never hidden by a
   wall: one standing just behind a wall corner right next to you can show
   through it. */
static uint16_t wall_dist8(uint8_t h)
{
    if (h == 0)
        return 0xFFFF; /* no wall in reach */
    return (WALL_SCALE * 8U) / h;
}

/* Force the 3D columns under screen x0 .. x1-1 to redraw on the next render() */
static void invalidate_x(int16_t x0, int16_t x1)
{
    if (x0 < 0)
        x0 = 0;
    if (x1 > screenWidth)
        x1 = screenWidth;
    for (int16_t c = x0 / COL_WIDTH; c * COL_WIDTH < x1; c++)
        last_wall[c] = 0xFF;
}

/* ================================================================ */
/*  Game state: health, ammo, round, points, the guns for sale      */
/* ================================================================ */

#define MAX_HP 3   /* full health: 3 bites, */
#define SKIN_HP 5  /* or 5 with the thick skin (health comes back on its own: update_zombies()) */
#define MAG_SIZE 6 /* 6 shots, then reload */

/* Points: every hit earns POINTS_HIT, and the hit that kills POINTS_KILL more.
   They buy what the walls offer (map.h). Stand in the cell next to one (not
   across a corner), face it and press fire with no zombie in the crosshair
   (not during the round music):
     - the guns that hang on the walls, each bought from the one open cell
       beside it: the rifle on the guardhouse's back wall (RACK_WALL, at
       cell (RACK_X, RACK_Y)) and the shotgun on the boathouse's
       (SHOTGUN_WALL, at (SHOTGUN_X, SHOTGUN_Y)). It takes the place of the
       gun in your hands, with a full magazine. Then every shot takes its
       damage, and a magazine holds its rounds, until you buy another gun or
       the game ends;
     - the locked doors: the cell wing's four (DOOR_WALL) open together, and
       the chapel's two (DOOR_WALL + 1) on their own. An open door is no wall
       at all any more, for you and the zombies alike, until the game ends;
     - the upgrades, each from a machine in its own color, kept until the
       game ends: at the far end of the cell wing (RELOAD_WALL), reloads
       twice as fast; in the infirmary (SKIN_WALL), a thick skin: full health
       is SKIN_HP bites, not MAX_HP (health comes back up to it on its own);
       on the watch tower in the rotunda (RUN_WALL), you run half as fast
       again (RUN_STEP: player.c); beside the fast-reload machine
       (RAPID_WALL), the muzzle flash and the kick last half as long, so
       every gun fires faster; at the end of the mess wing (LIFE_WALL), a
       spare life: the bite that would end the game puts you back on your
       feet with full health instead, once (then it is for sale again);
     - the pack-a-punch machine at the chapel's altar (PAP_WALL): it upgrades
       the gun in your hands, whichever it is. Every shot takes twice its
       damage and the magazine holds twice its rounds (it comes full), and the
       gun shows in its own colors, glowing violet, flash and all, until it
       leaves your hands (another gun, from a rack or the crate) or the game
       ends.
   The supply crate in the lighthouse, at cell (CRATE_X, CRATE_Y), is a gamble:
   in a cell beside it, facing it, a press pays CRATE_PRICE for a random gun,
   one of 4, or for nothing at all, a fifth of the time each: the rifle, the
   shotgun, or one found nowhere else, the submachine gun (it keeps firing
   while fire is held, a shot every 5 wakes: update_gun()) or the harpoon gun
   (its harpoon goes through every zombie in the crosshair, one behind the
   other, and hurts them all: shoot()). A gun you already hold comes with a
   full magazine, and stays upgraded. */
#define POINTS_HIT 10
#define POINTS_KILL 50
#define RIFLE_PRICE 500 /* points: about five rounds' worth */
#define RIFLE_DAMAGE 2  /* the pistol takes 1 */
#define RIFLE_MAG 10
#define SHOTGUN_PRICE 2500 /* about fifteen rounds' worth */
#define SHOTGUN_DAMAGE 5   /* one shot kills any zombie but a brute up to round 15 */
#define SHOTGUN_MAG 2      /* its two barrels */
#define SMG_DAMAGE 1
#define SMG_MAG 24
#define HARPOON_DAMAGE 6 /* one harpoon kills every zombie it goes through up to round 16 */
#define HARPOON_MAG 1
#define DOORS_PRICE 750   /* the cell wing's doors: about six rounds' worth */
#define DOOR_PRICE 1000   /* the chapel's doors: about eight */
#define RELOAD_PRICE 1500 /* faster reloads: about ten */
#define SKIN_PRICE 2500   /* the thick skin: about fifteen */
#define PAP_PRICE 3000    /* the upgraded gun: about eighteen */
#define RUN_PRICE 1500    /* running faster: about ten */
#define RAPID_PRICE 2500  /* firing faster: about fifteen */
#define LIFE_PRICE 2000   /* a spare life: about twelve */
#define CRATE_PRICE 950   /* about eight rounds' worth: a long shot at an early shotgun */
#define RESTART_POINTS 0  /* the points you start with after GAME OVER (at power-on: 0) */
#define CRATE_X 18        /* the supply crate in the lighthouse (props[]) */
#define CRATE_Y 27
#define XSTR(x) #x
#define STR(x) XSTR(x) /* STR(RIFLE_PRICE) = "500" */

enum
{
    PISTOL, /* the gun you start with (from the crate: nothing) */
    SMG,    /* the crate's own two guns, */
    HARPOON,
    RIFLE, /* then the racks' */
    SHOTGUN,
    NUM_GUNS,
    CELL_DOORS = NUM_GUNS, /* for_sale(): the others for sale: the cell wing's doors, */
    LIGHT_DOOR,            /* the chapel's doors, */
    FAST_RELOAD,           /* the machines' faster reloads, */
    THICK_SKIN,            /* thick skin (more health), */
    PAP,                   /* the pack-a-punch machine's upgraded gun, */
    RUN_FASTER,            /* the other machines' running, */
    RAPID_FIRE,            /* firing */
    SPARE_LIFE,            /* and spare life, */
    CRATE,                 /* and the crate's random gun */
    NUM_OFFERS
};
static const uint8_t gun_damage[NUM_GUNS] = {1, SMG_DAMAGE, HARPOON_DAMAGE, RIFLE_DAMAGE, SHOTGUN_DAMAGE};
static const uint8_t gun_mag[NUM_GUNS] = {MAG_SIZE, SMG_MAG, HARPOON_MAG, RIFLE_MAG, SHOTGUN_MAG};
static const uint16_t price[NUM_OFFERS] = {0, 0, 0, RIFLE_PRICE,
                                           SHOTGUN_PRICE, DOORS_PRICE, DOOR_PRICE, RELOAD_PRICE,
                                           SKIN_PRICE, PAP_PRICE, RUN_PRICE, RAPID_PRICE,
                                           LIFE_PRICE, CRATE_PRICE}; /* by for_sale() */
/* Wall types RACK_WALL .. LIFE_WALL sell RIFLE .. SPARE_LIFE, in that order */
#define SOLD_AT(t) ((t) - RACK_WALL + RIFLE)
_Static_assert(SOLD_AT(SHOTGUN_WALL) == SHOTGUN && SOLD_AT(DOOR_WALL) == CELL_DOORS &&
                   SOLD_AT(DOOR_WALL + 1) == LIGHT_DOOR && SOLD_AT(RELOAD_WALL) == FAST_RELOAD &&
                   SOLD_AT(SKIN_WALL) == THICK_SKIN && SOLD_AT(PAP_WALL) == PAP &&
                   SOLD_AT(RUN_WALL) == RUN_FASTER && SOLD_AT(RAPID_WALL) == RAPID_FIRE &&
                   SOLD_AT(LIFE_WALL) == SPARE_LIFE && LIFE_WALL == NUM_WALL_TYPES,
               "the wall types that sell something come last, in the order of what they sell");
/* What you own of CELL_DOORS .. SPARE_LIFE: bit kind - CELL_DOORS of owned
   (map.h: the doors' bits come first, in the order of their wall types).
   PAP's bit says that the gun in your hands is upgraded. */
#define OWNS(kind) (1 << ((kind) - CELL_DOORS))
_Static_assert(OWNS(LIGHT_DOOR) == 1 << (DOOR_WALL + 1 - DOOR_WALL) && NUM_DOORS == 2, "the doors' bits, as map.h has them");
_Static_assert(OWNS(RUN_FASTER) == RUN_BIT && OWNS(SPARE_LIFE) == 0x80, "player.c's bit, and all of them in owned's 8");
/* Full health: what health comes back up to, and what a spare life gives */
#define FULL_HP (owned & OWNS(THICK_SKIN) ? SKIN_HP : MAX_HP)
/* The crate's roll, wdt_ticks % NUM_GUNS, gives each gun (PISTOL: nothing) a
   fair share: the game only wakes every INPUT_TICKS ticks, so the clock it
   reads has one parity, and an odd NUM_GUNS still reaches every gun. */
_Static_assert(NUM_GUNS % 2 == 1 && INPUT_TICKS == 2, "the crate's roll needs an odd number of guns");

/* row_bit[i] = 1 << i (a shift by a variable amount costs a loop on this CPU) */
static const uint8_t row_bit[8] = {1, 2, 4, 8, 16, 32, 64, 128};

/* (GCC places these in RAM last first: in this order no padding byte goes
   in before the 16-bit ones or after the 1-byte ones.) */
static uint16_t round_num = 0; /* current round: 1, 2, 3, ... (the status bar shows these three) */
static uint16_t points;        /* earned by hits (stops at 65535), spent on what is for sale */
enum
{
    GAME_PLAYING,
    GAME_OVER
};
static uint16_t label_row; /* (the status bar's, below: declared here, before the 1-byte variables that
                              start with a value, so that they sit together in RAM with no byte left over:
                              GCC places variables in reverse order of their first declaration) */
static uint8_t game_state = GAME_PLAYING;
static uint8_t player_hp = MAX_HP;
static uint8_t ammo = MAG_SIZE;
static uint8_t gun_kind;           /* the gun in your hands: PISTOL until you buy one */
#define NO_GUN 0xFF                /* other_gun: none (yet) */
static uint8_t other_gun = NO_GUN; /* the gun on your back (PISTOL .. SHOTGUN, | OWNS(PAP) when it is upgraded) */
static uint8_t other_ammo;         /* ...and its rounds */
uint8_t owned;                     /* the doors opened and the upgrades bought, until the game ends (map.h),
                                      and whether the gun in your hands is upgraded */
static volatile uint8_t wdt_ticks; /* +1 every watchdog tick (WDT handler); wraps around */

/* Power-ups (update_zombies()). A zombie that has sunk into the floor leaves
   one in its place a fifth of the time (POWER_ROLL), drawn there as a little
   glowing gold crate (sprites.c). Walk onto it (as close as a bite) to take
   it: a full magazine at once, or for BOOST_SECONDS double points or one-shot
   kills (the label row counts them down). One at a time:
   none comes while one lies there, or for BOOST_SECONDS after one is taken.
   Left lying, it is gone after PICKUP_SECONDS, and till then the round
   doesn't end, so a new zombie never needs its place. The boss always leaves
   one, of a kind the clock picks too (% POWER_KILLS), even while a boost
   runs: that boost ends there. */
enum
{
    POWER_AMMO = 1, /* a full magazine at once */
    POWER_DOUBLE,   /* double points */
    POWER_KILLS     /* one-shot kills: any hit kills */
};
#define ON_GROUND(i) row_bit[(i) + 2] /* power: lying in zombie i's place (bits 0 and 1: its kind) */
#define ANY_ON_GROUND 0x7C            /* ON_GROUND(0) | ... | ON_GROUND(4) */
#define POWER_ROLL 15                 /* wdt_ticks % 15: 0, 1, 2 = the kinds; 3..14 = none */
#define PICKUP_SECONDS 15
#define BOOST_SECONDS 15
static uint8_t power;      /* 0, ON_GROUND(i) | a kind lying there, or the kind taken (BOOST_SECONDS) */
static uint8_t power_time; /* its seconds left (256 watchdog ticks: 1.05 s each) */

/* Health comes back on its own (update_zombies()): a point a second, up to
   full, once REGEN_DELAY of those seconds have gone by without a bite
   (update_health()): from the bite, ~2 to 3 s to the first point. */
#define REGEN_DELAY 3
static uint8_t regen_wait;    /* the seconds still to wait */
static uint8_t bite_cooldown; /* wakes until a bite can hurt again (update_health()) */

static uint8_t firing_allowed(void); /* no shooting during the round music or game over */
static uint8_t shoot(void);          /* hit the zombie in the crosshair; 1 = hit */
static void say_reload(void);        /* the reload's click, but not over the round music */

/* What is for sale where you stand (RIFLE .. CRATE), or 0: what the wall in
   the cell next to you sells (not across a corner), if you face it, give or
   take 45 degrees (the way to it, plus or minus 32: angle 0 = +x, 64 = +y),
   and it isn't yours yet (the gun in your hands; an upgrade; the upgraded
   gun; an open door is no wall at all); the crate from a cell beside it. (A
   gun's rack has just one open cell beside it: map.h.) */
static uint8_t for_sale(void)
{
    uint8_t x = CELL(player.x), y = CELL(player.y);
    int8_t dx = 1, dy = 0;          /* the way to the cell beside you: +x, then +y, -x and -y */
    for (uint8_t to = 0;; to += 64) /* (that way's angle) */
    {
        if ((uint8_t)(player.angle - to + 32) <= 64)
        { /* facing that way */
            uint8_t cx = x + dx, cy = y + dy;
            if (cx == CRATE_X && cy == CRATE_Y)
                return CRATE;
            uint8_t kind = SOLD_AT(map_cell(cx, cy)); /* (not a kind: no wall that sells anything) */
            if ((uint8_t)(kind - RIFLE) < CRATE - RIFLE)
            { /* (written as jumps: GCC would work out a test's 0 or 1 with a 15-step shift) */
                if (kind >= CELL_DOORS)
                {
                    if (!(owned & row_bit[kind - CELL_DOORS]))
                        return kind;
                }
                else if (kind != gun_kind && kind != (uint8_t)(other_gun & ~OWNS(PAP)))
                    return kind;
            }
        }
        if (to == 192)
            return 0;
        int8_t turn = dx; /* a quarter turn on */
        dx = -dy;
        dy = turn;
    }
}

/* ================================================================ */
/*  The gun (part of the 3D view, cut off at the status bar)        */
/* ================================================================ */

#define GUN_SCALE 2
#define FLASH_WAKES 3      /* muzzle flash on screen for 3 wakes (~0.1 s) */
#define RECOIL_WAKES 5     /* then the gun kicks up for 5 wakes */
#define SMG_RECOIL_WAKES 1 /* the submachine gun's kick: 1 wake, then (fire held) the next shot */
/* With the rapid-fire upgrade the flash and the kick last half as many wakes
   (rounded down; a state lasts at least 1): a press can fire every 4 wakes,
   not 9, and the submachine gun fires every 3, not 5. */
#define HOLD_TO_RELOAD 15                    /* empty: hold fire ~0.5 s to start reloading */
#define RELOAD_WAKES 40                      /* the gun is lowered (not drawn) for ~1 s while reloading */
#define FAST_RELOAD_WAKES (RELOAD_WAKES / 2) /* with the fast-reload machine's upgrade */

enum
{
    GUN_IDLE,
    GUN_FLASH,
    GUN_RECOIL,
    GUN_RELOAD
};

#define SWAP_KEYS (SW_FWD | SW_BACK) /* (P2) pressed together: swap the guns (update_gun()) */
#define SWAP_HELD 1                  /* held_before's bit for those two held (fire: SW_ACTION's own) */
_Static_assert((SW_ACTION & SWAP_HELD) == 0, "fire's bit and the swap keys' apart");

static uint8_t gun_state = GUN_IDLE;
static uint8_t held_before = 0xFF; /* the buttons held last wake (all: ignore a press held from before) */

/* The screen x range any gun picture can cover: the gun's own (the flash is inside it) */
#define GUN_X0 (GUN_SPRITE_COL)
#define GUN_X1 (GUN_X0 + GUN_SPRITE_W * GUN_SCALE)
_Static_assert((GUNSHOT_SPRITE_COL) >= GUN_X0 && (GUNSHOT_SPRITE_COL) + GUNSHOT_SPRITE_W * GUN_SCALE <= GUN_X1,
               "the muzzle flash is inside the gun's columns");

/* Shooting: the crosshair is the middle of the 3D view, x = 64. A shot hits the
   nearest living zombie that the frame on screen shows there: in front of the
   wall, and not through a see-through part of its picture (props and sinking
   zombies don't stop bullets). sprites_in_column() notes that zombie while it
   draws, so the hit test uses exactly the drawing's own numbers. */
#define CROSSHAIR_X (screenWidth / 2)
#define CROSSHAIR_Y (VIEW_H / 2) /* the crosshair: x 63..64, the 3D view's rows 61..62 (screen rows 71..72) */
#define NO_ZOMBIE 0xFF
static uint8_t aim_zombie = NO_ZOMBIE; /* the zombie under the crosshair in the frame on screen */
static uint8_t aim_all;                /* every zombie under it there, the farther ones too: bit i for zombie i */

/* The gun is not painted on top of the 3D view: it is part of it. Where the gun
   is solid, its color goes to the LCD in place of the ceiling, wall or floor
   (draw_walls()), and the world sprites leave those pixels alone
   (fill_behind_gun()). So a gun pixel is only ever sent in the gun's color:
   the gun never blinks. The picture is drawn twice as big and starts on a
   column edge, so each 2-px column holds one column of the picture. */
_Static_assert(GUN_SCALE == COL_WIDTH, "each 3D column holds one column of the gun picture");
_Static_assert((GUN_SPRITE_COL) % COL_WIDTH == 0 && (GUNSHOT_SPRITE_COL) % COL_WIDTH == 0,
               "the gun pictures start on a column edge");

/* The rifle has a picture of its own, held in the gun's hand: an olive-drab
   rifle seen from behind (front sight, barrel, the handguard with the other
   hand's thumb and fingers on it, the rear sight, the receiver). Its rows go
   from RIFLE_RAISE picture rows above the gun's top down to the hand; below
   them it is the gun's picture from row RIFLE_HAND on (the same hand and
   sleeve, in the same colors). So only the rifle's own rows are stored, as
   runs, column by column from the top: rows << 4 | color. rifle_runs starts
   with where each column's runs begin (two columns with the same runs share
   them); only columns RIFLE_COL0 .. RIFLE_COL0 + RIFLE_COLS - 1 have any, the
   others are see-through there. */
#define RIFLE_RAISE 8                        /* it reaches 16 px higher than the gun */
#define RIFLE_HAND 11                        /* the gun's rows from here down are the rifle's too */
#define RIFLE_OWN (RIFLE_RAISE + RIFLE_HAND) /* 19 rows of its own */
#define RIFLE_COL0 6
#define RIFLE_COLS 11
static const uint8_t rifle_runs[] = {
    11,
    16,
    24,
    31,
    35,
    43,
    54,
    31,
    63,
    70,
    11, /* where each column starts */
    0xE0,
    0x1F,
    0x1E,
    0x2D,
    0x1C, /* column 6 (and 16) */
    0xA0,
    0x18,
    0x17,
    0x10,
    0x2F,
    0x2E,
    0x1D,
    0x1C, /* column 7 */
    0x90,
    0x29,
    0x18,
    0x1C,
    0x2F,
    0x3E,
    0x1D, /* column 8 */
    0x80,
    0x5D,
    0x5E,
    0x1D, /* column 9 (and 13) */
    0x32,
    0x20,
    0x13,
    0x7E,
    0x22,
    0x2E,
    0x13,
    0x1D, /* column 10 */
    0x10,
    0x11,
    0x22,
    0x13,
    0x12,
    0x7F,
    0x11,
    0x12,
    0x1E,
    0x23,
    0x1D, /* column 11 */
    0x32,
    0x20,
    0x13,
    0x2D,
    0x5E,
    0x22,
    0x2E,
    0x13,
    0x1D, /* column 12 */
    0x90,
    0x28,
    0x17,
    0x1C,
    0x2F,
    0x3E,
    0x1D, /* column 14 */
    0xA0,
    0x27,
    0x10,
    0x2F,
    0x2E,
    0x1D,
    0x1C, /* column 15 */
};
/* The shotgun is drawn in the rifle's frame (its RIFLE_OWN rows, columns
   RIFLE_COL0 .. RIFLE_COL0 + RIFLE_COLS - 1, the same hand below them, and
   rifle_palette, which starts with the gun's own colors: gun_looks[]): a
   double-barreled shotgun seen from behind, in the gun's colors only. Two
   dark steel barrels with a bead between their tips, the other hand's thumb
   and fingers on the walnut forend, the silver action with its top lever.
   Its runs are laid out like rifle_runs. */
static const uint8_t shotgun_runs[] = {
    11,
    20,
    30,
    35,
    39,
    44,
    39,
    35,
    30,
    20,
    48, /* where each column starts */
    0x90,
    0x19,
    0x18,
    0x17,
    0x26,
    0x1B,
    0x13,
    0x22,
    0x11, /* column 6 */
    0x80,
    0x17,
    0x16,
    0x19,
    0x18,
    0x27,
    0x16,
    0x14,
    0x13,
    0x22, /* column 7 (and 15) */
    0x10,
    0xE2,
    0x14,
    0x23,
    0x12, /* column 8 (and 14) */
    0xF3,
    0x14,
    0x23,
    0x12, /* column 9 (and 13) */
    0x10,
    0xE2,
    0x24,
    0x13,
    0x12, /* column 10 (and 12) */
    0x14,
    0xE1,
    0x34,
    0x12, /* column 11 */
    0x90,
    0x28,
    0x17,
    0x26,
    0x1B,
    0x13,
    0x22,
    0x11, /* column 16 */
};
/* The crate's submachine gun, drawn the same way in the gun's colors: a
   hooded front sight and a perforated barrel shroud far ahead, then the
   black receiver, the rear sight in the middle of it, the other hand's
   fingers on both sides. It is shorter than the rifle: nothing in its
   top two rows. */
static const uint8_t smg_runs[] = {
    11,
    16,
    21,
    23,
    34,
    50,
    34,
    23,
    21,
    16,
    11, /* where each column starts */
    0xD0,
    0x29,
    0x18,
    0x17,
    0x20, /* column 6 (and 16) */
    0xC0,
    0x17,
    0x28,
    0x17,
    0x30, /* column 7 (and 15) */
    0xB0,
    0x85, /* column 8 (and 14) */
    0x50,
    0x15,
    0x12,
    0x13,
    0x12,
    0x13,
    0x12,
    0x15,
    0x13,
    0x52,
    0x15, /* column 9 (and 13) */
    0x30,
    0x11,
    0x12,
    0x13,
    0x11,
    0x14,
    0x11,
    0x14,
    0x11,
    0x15,
    0x13,
    0x24,
    0x12,
    0x13,
    0x12,
    0x15, /* column 10 (and 12) */
    0x20,
    0x11,
    0x13,
    0x11,
    0x12,
    0x14,
    0x12,
    0x14,
    0x12,
    0x14,
    0x15,
    0x13,
    0x11,
    0x14,
    0x12,
    0x13,
    0x12,
    0x15, /* column 11 */
};
/* The crate's harpoon gun, the same way in the gun's colors: the barbed
   harpoon head far ahead, its shaft running back along the barrel between
   the black rubber bands that drive it, and the wooden stock, the other
   hand's fingers on both sides. */
static const uint8_t harpoon_runs[] = {
    11,
    16,
    21,
    29,
    39,
    49,
    39,
    29,
    21,
    16,
    11, /* where each column starts */
    0xD0,
    0x29,
    0x18,
    0x17,
    0x20, /* column 6 (and 16) */
    0xC0,
    0x17,
    0x28,
    0x17,
    0x30, /* column 7 (and 15) */
    0x40,
    0x13,
    0x12,
    0x50,
    0x21,
    0x10,
    0x26,
    0x3B, /* column 8 (and 14) */
    0x30,
    0x23,
    0x40,
    0x21,
    0x20,
    0x11,
    0x16,
    0x1B,
    0x26,
    0x1B, /* column 9 (and 13) */
    0x10,
    0x33,
    0x12,
    0x30,
    0x11,
    0x12,
    0x36,
    0x1B,
    0x46,
    0x1B, /* column 10 (and 12) */
    0x54,
    0x73,
    0x14,
    0x33,
    0x26,
    0x1B, /* column 11 */
};
/* Each bought gun's own rows, SMG .. SHOTGUN */
static const uint8_t *const gun_runs[NUM_GUNS - 1] = {smg_runs, harpoon_runs, rifle_runs, shotgun_runs};
static const uint8_t rifle_clear[] = {15 << 4, (RIFLE_OWN - 15) << 4}; /* the other columns: see-through */
static const uint16_t rifle_palette[16] = {
    0,
    BLACK,
    COLOR_DARK_GRAY,
    COLOR_MID_GRAY,
    COLOR_GRAY,
    BLACK, /* 0-11: the gun's own colors */
    COLOR_DARK_BROWN,
    COLOR_HAND_SHADOW,
    COLOR_HAND,
    COLOR_HAND_LIGHT, /*       (its hand's too) */
    COLOR_HAND_HIGHLIGHT,
    COLOR_DEEP_BROWN,
    BGR(20, 26, 14),   /* 12 the darkest olive */
    BGR(58, 72, 38),   /* 13 dark olive */
    BGR(92, 112, 58),  /* 14 olive drab */
    BGR(150, 166, 96), /* 15 worn edges */
};
/* Its height says how gun_at() reads it: RIFLE_RUNS (a bit no picture's own
   height has), with its own rows as runs; then the gun's rows from mask. */
#define RIFLE_RUNS 0x80
_Static_assert(GUN_SPRITE_H < RIFLE_RUNS && RIFLE_OWN > 15 && RIFLE_OWN <= 30,
               "the bought guns' height; rifle_clear's two runs cover their own rows");

/* An upgraded gun (owned & OWNS(PAP)) shows these colors in place of its
   own: its steel turns violet and the rifle's olive cyan, while the hands
   and the wood (6-11) stay as they are, and its muzzle flash burns violet. */
static const uint16_t pap_palette[16] = {
    0,
    BGR(36, 12, 64),    /* 1, 5 black: deep violet */
    BGR(96, 36, 156),   /* 2 dark gray: violet */
    BGR(156, 84, 224),  /* 3 mid gray: light violet */
    BGR(216, 180, 255), /* 4 light gray: lilac */
    BGR(36, 12, 64),
    COLOR_DARK_BROWN,
    COLOR_HAND_SHADOW,
    COLOR_HAND,
    COLOR_HAND_LIGHT,
    COLOR_HAND_HIGHLIGHT,
    COLOR_DEEP_BROWN,
    BGR(12, 44, 60), /* 12-15, the rifle's olive: cyan */
    BGR(24, 100, 124),
    BGR(48, 168, 188),
    BGR(150, 240, 248),
};
static const uint16_t pap_flash_palette[4] = {
    0,
    BGR(240, 224, 255), /* the hot core */
    BGR(176, 96, 255),  /* the flame */
    BGR(80, 220, 255),  /* the sparks */
};
/* The gun's pictures: the pistol and the muzzle flash as sprites.c has them,
   the bought guns (their own rows as runs, then the pistol's hand, in
   rifle_palette, which starts with the pistol's colors), and the same three
   upgraded, NUM_LOOKS further on */
enum
{
    LOOK_PISTOL,
    LOOK_FLASH,
    LOOK_BOUGHT,
    NUM_LOOKS
};
static const Sprite gun_looks[2 * NUM_LOOKS] = {
    {GUN_SPRITE_W, GUN_SPRITE_H, 12, &gun_sprite_mask[0][0], gun_sprite_palette},
    {GUNSHOT_SPRITE_W, GUNSHOT_SPRITE_H, 4, &gunshot_sprite_mask[0][0], gunshot_sprite_palette},
    {GUN_SPRITE_W, RIFLE_RUNS | RIFLE_OWN, 16, &gun_sprite_mask[RIFLE_HAND][0], rifle_palette},
    {GUN_SPRITE_W, GUN_SPRITE_H, 12, &gun_sprite_mask[0][0], pap_palette},
    {GUNSHOT_SPRITE_W, GUNSHOT_SPRITE_H, 4, &gunshot_sprite_mask[0][0], pap_flash_palette},
    {GUN_SPRITE_W, RIFLE_RUNS | RIFLE_OWN, 16, &gun_sprite_mask[RIFLE_HAND][0], pap_palette},
};

/* Where each gun state's picture goes (GUN_RELOAD: lowered out of view, none) */
static const struct
{
    const Sprite *s;
    uint8_t x, y; /* its top-left corner on the screen */
} gun_pictures[GUN_RELOAD] = {
    {&gun_looks[LOOK_PISTOL], GUN_SPRITE_COL, GUN_SPRITE_ROW},        /* GUN_IDLE: at rest */
    {&gun_looks[LOOK_FLASH], GUNSHOT_SPRITE_COL, GUNSHOT_SPRITE_ROW}, /* GUN_FLASH: the muzzle flash alone */
    {&gun_looks[LOOK_PISTOL], GUN_SPRITE_COL, GUN_SPRITE_ROW - 5},    /* GUN_RECOIL: kicked up 5 px */
};

/* One column of the gun picture, read top to bottom */
typedef struct
{
    const Sprite *s;
    const uint8_t *p; /* the current picture row's pixel in this column (the rifle's own rows: its run) */
    int16_t y;        /* the 3D view's row where that row (or run) starts */
    uint8_t rows;     /* picture rows left, the current one included */
    uint8_t col;      /* which column of the picture */
} GunColumn;

/* Is there a gun picture in screen column x (2 px wide), in the gun's current
   state? Yes: returns 1 and sets g to the top of that picture column. */
static uint8_t gun_column(uint8_t x, GunColumn *g)
{
    if (gun_state == GUN_RELOAD)
        return 0; /* no gun anywhere */
    const Sprite *s = gun_pictures[gun_state].s;
    uint8_t col = (uint8_t)(x - gun_pictures[gun_state].x) / GUN_SCALE; /* left of the picture: >= 99 */
    if (col >= s->width)
        return 0; /* (the rifle is as wide as the gun) */
    int16_t y = gun_pictures[gun_state].y;
    const uint8_t *p = s->mask + col;
    if (gun_kind)
    {
        y -= RIFLE_RAISE * GUN_SCALE; /* a bought gun, and so its muzzle flash, reach higher */
        if (s == &gun_looks[LOOK_PISTOL])
        { /* the bought gun in its place: its own rows first */
            const uint8_t *runs = gun_runs[gun_kind - 1];
            s = &gun_looks[LOOK_BOUGHT];
            p = rifle_clear;
            if ((uint8_t)(col - RIFLE_COL0) < RIFLE_COLS)
                p = runs + runs[col - RIFLE_COL0];
        }
    }
    if (owned & OWNS(PAP))
        s += NUM_LOOKS; /* upgraded: the same picture in its colors */
    g->s = s;
    g->p = p;
    g->col = col;
    g->y = y;
    g->rows = s->height; /* the rifle: RIFLE_RUNS | its own rows (gun_at()) */
    return 1;
}

/* Is the gun solid at the 3D view's row y of its column g? Ask top to bottom: g moves
   down the picture as y goes down, and never back up.
   Solid: returns 1, *color = the gun's color there, *end = the row after that
   picture row (or run). See-through: returns 0, *end = the next row where the
   gun is solid, or INT16_MAX if it is see-through from y down. *end > y either
   way: a caller that stops at the smaller of *end and its own end always
   moves on. */
static uint8_t gun_at(GunColumn *g, int16_t y, uint16_t *color, int16_t *end)
{
    for (;;)
    {
        uint8_t rows = g->rows;
        if (!rows)
        {
            *end = INT16_MAX; /* see-through from y down */
            return 0;
        }
        const uint8_t *p = g->p;
        uint8_t idx = *p, len = 1;
        if (rows & RIFLE_RUNS)
        { /* the rifle's own rows: a run of len rows in color idx */
            len = idx >> 4;
            idx &= 15;
            p++;
        }
        else
            p += g->s->width; /* the picture row below */
        int16_t top = g->y, stop = top + len * GUN_SCALE;
        if (stop > y && idx && idx < g->s->palette_size)
        { /* solid, and not above y */
            *end = top;
            if (y < top)
                return 0; /* the next solid row is lower down */
            *color = g->s->palette[idx];
            *end = stop;
            return 1;
        }
        g->y = stop; /* above y, or see-through (0, or a bad index): on down */
        rows -= len;
        if (rows == RIFLE_RUNS)
        { /* the rifle's own rows are done: on into the gun's rows (the hand) */
            rows = GUN_SPRITE_H - RIFLE_HAND;
            p = g->s->mask + g->col;
        }
        g->p = p;
        g->rows = rows;
    }
}

/* Bought: a till's clack, then a bell that rings out */
static const Sound buy_sound[] = {
    /* start   end   ticks  noise   fade */
    {3000, 3000, 3, 0x00FF, 0},
    {1124, 1124, 45, 0, 1},
    {0, 0, 0},
};

/* A full magazine of the gun in your hands: twice as many rounds upgraded.
   noinline: one copy for its uses. */
static __attribute__((noinline)) uint8_t full_mag(void)
{
    unsigned n = gun_mag[gun_kind];
    if (owned & OWNS(PAP))
        n += n;
    return n;
}

/* The gun in your hands for the one on your back: each keeps its rounds and
   its upgrade (owned's PAP bit is the one in your hands'). With nothing on
   your back (NO_GUN), the gun in your hands goes there, and nothing is in
   them until the caller puts a gun there. noinline: one copy for its uses. */
static __attribute__((noinline)) void swap_guns(void)
{
    uint8_t g = other_gun, a = other_ammo;
    other_gun = gun_kind | (owned & OWNS(PAP));
    other_ammo = ammo;
    owned ^= (owned ^ g) & OWNS(PAP); /* g's PAP bit */
    gun_kind = g & ~OWNS(PAP);
    ammo = a;
}

/* Fire button + gun timing. One shot per press (the submachine gun: a shot
   every 5 wakes while fire is held, as soon as it is back at rest); where
   something is for sale (for_sale()), a press buys it instead (but, like a
   shot, not during the round music). Forward and back pressed together, with
   a gun on your back, swap it for the one in your hands (with the gun at
   rest, or stopping a reload). Returns 1 if the gun, the points or what you
   own changed (needs a render). noinline: keeps main()'s own stack frame
   small (see update_zombies()). */
static __attribute__((noinline)) uint8_t update_gun(void)
{
    static uint8_t wakes = 0;         /* wakes spent in the current state (idle and empty: with fire held) */
    uint8_t held = ~P1IN & SW_ACTION; /* held now: fire (SW_ACTION), */
    if (!(P2IN & SWAP_KEYS))
        held |= SWAP_HELD;             /* forward and back together */
    uint8_t now = held & ~held_before; /* pressed just now (not held) */
    uint8_t pressed = held & SW_ACTION, clicked = now & SW_ACTION;
    uint8_t next = gun_state;
    held_before = held;

    if ((now & SWAP_HELD) && other_gun != NO_GUN && (uint8_t)(gun_state - GUN_FLASH) >= 2)
    { /* the swap: at rest or reloading (the gun goes on your back as it is) */
        swap_guns();
        say_reload();
        gun_state = GUN_IDLE;
        wakes = 0;
        goto redraw; /* the gun in hand, and its rounds */
    }
    switch (gun_state)
    {
    case GUN_IDLE:
        if (!firing_allowed())
            break;
        uint8_t kind = clicked && aim_zombie == NO_ZOMBIE ? for_sale() : 0;
        if (kind)
        { /* a press where something is for sale is never a shot: it buys it,
             if the points are there (if not, a puzzled sound) */
            if (points < price[kind])
            {
                say(huh);
                return 0;
            }
            points -= price[kind];
            if (kind == CRATE)
            { /* a random gun: the watchdog clock at the press picks it */
                kind = wdt_ticks % NUM_GUNS;
                if (kind == PISTOL)
                { /* the crate was empty */
                    say(uh_oh);
                    return 1; /* (render() shows the points left) */
                }
            }
            say(buy_sound);
            if (kind >= CELL_DOORS)
            { /* a door opens, or an upgrade: yours until the game ends. (The
                 walls a door took away redraw themselves: their rays change.)
                 The thick skin adds no health at once: health comes up to
                 its new full on its own. The upgraded gun: until it leaves
                 your hands, and it comes with a full magazine. */
                owned |= row_bit[kind - CELL_DOORS];
                if (kind != PAP)
                    return 1;
                kind = gun_kind;
            }
            else if (kind != gun_kind)
            { /* a gun not in your hands: the one on your back (from the crate)
                 comes to them; or else into them, and the one there goes on
                 your back if nothing is there yet */
                if (other_gun == NO_GUN || (uint8_t)(other_gun & ~OWNS(PAP)) == kind)
                    swap_guns();
                if (kind != gun_kind)
                    owned &= ~OWNS(PAP); /* another gun: not upgraded */
            }
            gun_kind = kind;
            ammo = full_mag();
            goto redraw; /* the gun in hand (render() redraws the label row) */
        }
        if (ammo == 0)
        {
            if (clicked)
                say(click_sound); /* dry fire */
            wakes = pressed ? wakes + 1 : 0;
            if (wakes >= HOLD_TO_RELOAD)
                next = GUN_RELOAD; /* kept holding: reload (wakes starts over below) */
        }
        else if (clicked || (pressed && gun_kind == SMG))
            next = GUN_FLASH;
        break;
    default: /* the flash, the kick and the reload each last so many wakes */
    {
        static const uint8_t lasts[GUN_RELOAD + 1] INFO_FLASH = {0, FLASH_WAKES, RECOIL_WAKES, RELOAD_WAKES};
        uint8_t last = lasts[gun_state];
        if (gun_state == GUN_RELOAD)
        {
            if (owned & OWNS(FAST_RELOAD))
                last = FAST_RELOAD_WAKES; /* the fast-reload machine's upgrade */
        }
        else
        {
            if (gun_state == GUN_RECOIL && gun_kind == SMG)
                last = SMG_RECOIL_WAKES;
            if (owned & OWNS(RAPID_FIRE))
                last >>= 1; /* the rapid-fire upgrade */
        }
        if (++wakes < last)
            break;
        next = gun_state == GUN_FLASH ? GUN_RECOIL : GUN_IDLE;
        if (gun_state == GUN_RELOAD)
        {
            ammo = full_mag();
            say_reload();
        }
    }
    }
    if (next == gun_state)
        return 0;

    gun_state = next;
    wakes = 0;
    if (next == GUN_FLASH)
    {
        ammo--;
        say(shoot() ? gunshot_hit : gunshot); /* bang, plus a thud if it hit */
    }
redraw:
    invalidate_x(GUN_X0, GUN_X1); /* redraw the gun's columns, with the new picture in them */
    return 1;
}

/* ================================================================ */
/*  Status bar and HUD: fixed panels under and over the 3D view     */
/* ================================================================ */
/* Rows BAR_Y..159 belong to the status bar alone, and rows 0..HUD_H-1 to the
   HUD: the walls, the world sprites, the gun and the red bars all stay inside
   the 3D view, so nothing paints over either and neither ever has to be put
   back on top. Both are drawn whole once (at power-on, and after the GAME
   OVER screen), and from then on only a number that changed is redrawn, in
   place, every pixel sent once in its new color: nothing in them ever blinks.

     rows 0-8       HUD panel: PTS and your points on the left, a symbol for
                    each upgrade on the right (5x7, rows 1-7)
     row  9         light edge line
     rows 10-133    the 3D view
     row  134       light edge line
     rows 135-143   panel, with the labels  ROUND  HEALTH  AMMO  (5x7 font,
                    rows 136-143), or where something is for sale its price
                    (draw_label_row())
     rows 144-159   three sunken boxes; the numbers in them are the 5x7 font
                    drawn twice as big (10 x 14 px), rows 145-158 */
#define BOX_Y (BAR_Y + 10)                                       /* 144: the boxes' top edge; they are 16 rows tall */
#define BOX_W 40                                                 /* 3 boxes, 40 px wide, 2 px apart: x 2, 44, 86 */
#define BOX_X(b) (2 + (b) * (BOX_W + 2))                         /* box b's left edge */
#define LABEL_X(b, len) (BOX_X(b) + (BOX_W + 1 - (len) * 6) / 2) /* a label centered over box b */
#define NUM_Y (BOX_Y + 1)                                        /* 145: the numbers' top row */
#define NUM_W (BOX_W - 2)                                        /* 38: inside a box, between its edges */
#define BIG_W 12                                                 /* a big digit: 10 px, then a 2-px gap */
#define BIG_H 14                                                 /* the font's 7 rows, each drawn twice */

/* The HUD: "PTS" and your points at x 2 (up to 5 digits: to x 55), and on
   the right the upgrades bought from the machines, a symbol each
   (perk_icons): a lightning bolt for fast reload, a shield for the thick
   skin, a boot for running, a muzzle flash for rapid fire, a heart for the
   spare life. One you own is in its machine's glow color (the fourth of its
   wall type's colors: green, red, yellow, orange, light blue), one you
   don't is dim. (The gun upgrade is not among them: the gun shows it in its
   own colors.) */
#define HUD_Y 1                           /* the HUD's text row: letters are 7 rows (1..7) */
#define PERKS_X (screenWidth - 5 * 6 - 1) /* 97: the first upgrade symbol; the last one ends at x 125 */
#define PERK_BITS (OWNS(FAST_RELOAD) | OWNS(THICK_SKIN) | OWNS(RUN_FASTER) | OWNS(RAPID_FIRE) | OWNS(SPARE_LIFE))

#define EDGE_COLOR BGR(150, 160, 180)  /* light edges: the top line, the boxes' bottom and right */
#define PANEL_COLOR BGR(58, 66, 88)    /* the panel: dark steel blue */
#define SHADOW_COLOR BGR(24, 27, 38)   /* the boxes' top and left edges; an upgrade you don't own */
#define BOX_COLOR BGR(8, 10, 18)       /* inside the boxes */
#define LABEL_COLOR BGR(200, 206, 220) /* ROUND, HEALTH, AMMO */

/* The numbers the status bar and the HUD show: the boxes', then the HUD's */
enum
{
    BOX_ROUND,
    BOX_HEALTH,
    BOX_AMMO,
    NUM_BOXES,
    SHOWN_POINTS = NUM_BOXES, /* the HUD's points */
    SHOWN_OWNED,              /* ...and its upgrade symbols (owned) */
    NUM_SHOWN
};

static uint8_t bar_drawn;         /* 0 = draw the whole status bar and HUD at the next render() */
static uint16_t shown[NUM_SHOWN]; /* the number each one shows now */

/* What the label row shows now (draw_label_row()) */
#define LABEL_Y (BAR_Y + 2)              /* 136: its top row; a letter is 8 rows (the font's last one blank) */
#define ROW_LABELS 0xFFFF                /* ROUND  HEALTH  AMMO */
#define ROW_UNKNOWN 0xFFFD               /* nothing yet: draw it at the next render() */
static uint16_t label_row = ROW_UNKNOWN; /* one of those, or price << 4 | what for_sale() offers, or
                                            that alone (its price in red: not enough points), or
                                            n << 4 | BOOST_LABELS + 0 or 1 (a boost, n seconds left) */
#define BOOST_LABELS NUM_OFFERS          /* the boosts' labels: POWER_DOUBLE's, then POWER_KILLS' */
_Static_assert(BOOST_LABELS + 2 <= 16 && (uint32_t)PAP_PRICE * 16 + 15 < ROW_UNKNOWN && PAP_PRICE >= RIFLE_PRICE &&
                   PAP_PRICE >= SHOTGUN_PRICE && PAP_PRICE >= DOORS_PRICE && PAP_PRICE >= DOOR_PRICE &&
                   PAP_PRICE >= RELOAD_PRICE && PAP_PRICE >= SKIN_PRICE && PAP_PRICE >= CRATE_PRICE &&
                   PAP_PRICE >= RUN_PRICE && PAP_PRICE >= RAPID_PRICE && PAP_PRICE >= LIFE_PRICE,
               "what is for sale shows is never a ROW_ value");

/* s (not empty) in the 5x7 font at (x, y), in fg on bg: each letter its 5 x 7
   px and the gap column after it, the whole text one LCD window, every pixel
   sent once; with x | BIG, twice as big (each pixel 2 x 2: a letter 12 x 14,
   the gap 2 px wide). Returns the x after the last gap. The row under the
   letters (the font's blank 8th) is left alone: where text goes, it is
   always the background's. Characters 1 .. NUM_ICONS are the HUD's upgrade
   symbols (perk_icons). (drawChar5x7() and drawString5x7() send a window
   per letter and leave the gaps alone.) noinline: one copy for its uses. */
#define BIG 0x80 /* (x < 128: its top bit is free) */
#define NUM_ICONS 5
static const uint8_t perk_icons[NUM_ICONS][5] = {
    /* 5 columns each, bit 0 = the top row, as in font_5x7 */
    {0x48, 0x6C, 0x3E, 0x1B, 0x09}, /* 1 a lightning bolt: fast reload */
    {0x1F, 0x3F, 0x7F, 0x3F, 0x1F}, /* 2 a shield: the thick skin */
    {0x60, 0x7F, 0x3F, 0x70, 0x70}, /* 3 a boot, its heel on the left: running */
    {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, /* 4 a muzzle flash: rapid fire */
    {0x0E, 0x1E, 0x3C, 0x1E, 0x0E}, /* 5 a heart: the spare life */
};
static __attribute__((noinline)) unsigned text_at(unsigned x, unsigned y, const char *s, uint16_t fg, uint16_t bg)
{
    unsigned px = 1, step = 6, bottom = y + 6; /* pixel size, letter width, last row */
    if (x & BIG)
    {
        x -= BIG;
        px = 2;
        step = 12;
        bottom = y + 13;
    }
    unsigned end = x;
    for (const char *c = s; *c; c++)
        end += step;
    lcd_setArea(x, y, end - 1, bottom);
    for (unsigned bit = 1; bit < 0x80; bit <<= 1) /* the font's 7 rows, top first */
        for (unsigned again = px; again; again--) /* (twice as big: each one twice) */
            for (const char *c = s; *c; c++)
            {
                /* 5 columns, bit 0 = the top row: the font's glyph, or below
                   ' ' an upgrade symbol (one sum for both: a table's address,
                   less 5 bytes for each character before its first, plus 5 a
                   character) */
                unsigned ch = (uint8_t)*c;
                uintptr_t table = (uintptr_t)font_5x7 - 5 * ' ';
                if (ch < ' ')
                    table = (uintptr_t)perk_icons - 5;
                const uint8_t *glyph = (const uint8_t *)(table + 5 * ch);
                for (unsigned col = 0; col < 6; col++) /* (column 5: the gap) */
                    lcd_streamColor(col < 5 && (glyph[col] & bit) ? fg : bg, px);
            }
    return end;
}

/* The panels and the boxes' edges: everything but the numbers, the labels
   and the upgrade symbols. Painted in layers (panel, then each box, then its
   number), so some pixels get painted twice, but only here: at power-on and
   after GAME OVER. */
static void draw_bar_frame(void)
{
    fillRectangle(0, 0, screenWidth, HUD_H - 1, PANEL_COLOR);         /* the HUD's panel */
    fillRectangle(0, HUD_H - 1, screenWidth, 1, EDGE_COLOR);          /* its light bottom line */
    fillRectangle(0, BAR_Y, screenWidth, 1, EDGE_COLOR);              /* the status bar's light top line */
    fillRectangle(0, BAR_Y + 1, screenWidth, BAR_H - 1, PANEL_COLOR); /* the panel */
    label_row = ROW_UNKNOWN;                                          /* the labels go on top (draw_label_row()) */
    for (uint8_t x = BOX_X(0); x < screenWidth; x += BOX_W + 2)
    { /* a sunken box: dark top and left edges, light bottom and right ones */
        fillRectangle(x, BOX_Y, BOX_W, screenHeight - BOX_Y, SHADOW_COLOR);
        fillRectangle(x + 1, NUM_Y, BOX_W - 1, screenHeight - NUM_Y, EDGE_COLOR);
    }
}

/* Box b's number, centered, in color: the box color left and right of the
   digits, then the digits, so every pixel inside the box is sent exactly once */
static unsigned make_text(char *text, const char *label, uint16_t v);

static void draw_box_number(uint8_t b, uint16_t v, uint16_t color)
{
    char digits[4];
    unsigned n = make_text(digits, "", v > 999 ? 999 : v); /* room for 3 digits */

    uint8_t x0 = BOX_X(b) + 1;                              /* inside the left edge */
    uint8_t x = x0 + (uint8_t)(NUM_W + 2 - n * BIG_W) / 2u; /* centered (the last gap doesn't count) */
    fillRectangle(x0, NUM_Y, x - x0, BIG_H, BOX_COLOR);
    x = text_at(x | BIG, NUM_Y, digits, color, BOX_COLOR);
    fillRectangle(x, NUM_Y, x0 + NUM_W - x, BIG_H, BOX_COLOR);
}

/* The HUD's points, in yellow: "PTS 1250", then spaces to 5 digits' room
   (over the digits a bigger number left there) */
static void draw_points(uint16_t v)
{
    char text[10]; /* "PTS 65535" and the 0 */
    unsigned n = make_text(text, "PTS ", v);
    while (n < 9)
        text[n++] = ' ';
    text[9] = 0;
    text_at(2, HUD_Y, text, COLOR_YELLOW, PANEL_COLOR);
}

/* The HUD's upgrade symbols, owned's bits FAST_RELOAD .. SPARE_LIFE but PAP's,
   each in its machine's glow color if you own it, dim if not */
static void draw_perks(unsigned own)
{
    const uint16_t *glow = &wall_palettes[RELOAD_WALL - 1][3]; /* the fast-reload machine's green, then the next one's */
    const char *icon = "\1\0\2\0\0\0\3\0\4\0\5";               /* each one a text of its own (PAP's: none) */
    unsigned x = PERKS_X;
    for (uint8_t k = FAST_RELOAD - CELL_DOORS; k < 8; k++, glow += TEX_COLORS, icon += 2)
    {
        if (k == PAP - CELL_DOORS)
            continue;
        x = text_at(x, HUD_Y, icon, (own & row_bit[k]) ? *glow : SHADOW_COLOR, PANEL_COLOR);
    }
}
_Static_assert(SOLD_AT(RELOAD_WALL) == FAST_RELOAD && SOLD_AT(LIFE_WALL) == SPARE_LIFE &&
                   SPARE_LIFE - CELL_DOORS == 7 && LIFE_WALL - RELOAD_WALL == SPARE_LIFE - FAST_RELOAD,
               "the upgrades' machines in a row, in the order of owned's bits");

/* The status bar and the HUD: all of them if they aren't on the screen, then
   each number that changed since it was drawn; an unchanged number costs
   nothing. Low numbers are red: health 1 (a bite from the end), ammo 0.
   Called by every render().
   noinline: its locals then live only in its own stack frame, not in
   render()'s, which sits under the sprite drawing (the deepest stack). */
static __attribute__((noinline)) void draw_status_bar(void)
{
    /* (owned: only the upgrades the HUD shows, so a door or a gun swap
       doesn't redraw them) */
    uint16_t value[NUM_SHOWN] = {round_num, player_hp, ammo, points, owned & PERK_BITS};
    if (!bar_drawn)
    {
        draw_bar_frame();
        bar_drawn = 1;
        for (uint8_t b = 0; b < NUM_SHOWN; b++)
            shown[b] = ~value[b]; /* no number on the screen yet: draw them all */
    }
    for (uint8_t b = 0; b < NUM_SHOWN; b++)
    {
        uint16_t v = value[b];
        if (v == shown[b])
            continue;
        shown[b] = v;
        if (b == SHOWN_POINTS)
            draw_points(v);
        else if (b == SHOWN_OWNED)
            draw_perks(v);
        else
        {
            uint8_t low = (b == BOX_HEALTH && v <= 1) || (b == BOX_AMMO && v == 0);
            draw_box_number(b, v, low ? COLOR_RED : COLOR_WHITE);
        }
    }
}

/* Copy s into text, without the 0 at its end; returns its length.
   noinline: one copy for its two uses. */
static __attribute__((noinline)) unsigned copy_text(char *text, const char *s)
{
    char *t = text;
    while (*s)
        *t++ = *s++;
    return t - text;
}

/* Build "LABEL 12" into text: the label, then v's digits (no zeros in front);
   returns its length. Each digit by subtracting (no division calls). */
static unsigned make_text(char *text, const char *label, uint16_t v)
{
    static const uint16_t tens[4] INFO_FLASH = {10000, 1000, 100, 10};
    unsigned len = copy_text(text, label);
    uint8_t k = 0, any = 0;
    do
    {
        char d = '0';
        while (v >= tens[k])
        {
            v -= tens[k];
            d++;
        }
        any |= d - '0'; /* a digit other than 0 so far */
        if (any)
            text[len++] = d;
    } while (++k < 4);
    text[len++] = '0' + v;
    text[len] = 0;
    return len;
}

/* In the label row: the panel from x0 up to x (x0 < x), then s at x in color.
   Returns the x after the last gap. */
static uint8_t label_text(uint8_t x0, uint8_t x, const char *s, uint16_t color)
{
    fillRectangle(x0, LABEL_Y, x - x0, 8, PANEL_COLOR);
    return text_at(x, LABEL_Y, s, color, PANEL_COLOR);
}

/* The label row (rows LABEL_Y .. LABEL_Y + 7): ROUND, HEALTH and AMMO over
   their boxes, or what is for sale where you stand (for_sale()) and its price:
   in yellow with the points for it ("FIRE: BUY RIFLE 500", "FIRE:FAST RELOAD
   1500": the row holds 21 letters), in red without ("BUY RIFLE 500": the HUD
   shows the points you have); or else a boost that is running (power) and its
   seconds left, in yellow ("DOUBLE POINTS 9"). Redrawn only when that
   changes, every pixel once (the text, then the panel color around it), so it
   never blinks.
   noinline: its text stays out of render()'s stack frame. */
static __attribute__((noinline)) void draw_label_row(void)
{
    static const struct
    {
        uint8_t x;
        char s[7];
    } labels[NUM_BOXES] = {
        {LABEL_X(BOX_ROUND, 5), "ROUND"}, {LABEL_X(BOX_HEALTH, 6), "HEALTH"}, {LABEL_X(BOX_AMMO, 4), "AMMO"}};
    /* RIFLE .. CRATE, then the boosts: the text before the price or the
       seconds, in yellow after "FIRE:" (with a space after it where the row
       has room), in red without "FIRE:" nor that space */
    static const char *const names[BOOST_LABELS + 2 - RIFLE] = {
        " BUY RIFLE ", "BUY SHOTGUN ", " OPEN DOORS ", " OPEN DOOR ", "FAST RELOAD ", " THICK SKIN ",
        "UPGRADE GUN ", " RUN FASTER ", " RAPID FIRE ", " SPARE LIFE ", " RANDOM GUN ",
        "DOUBLE POINTS ", "ONE-SHOT KILLS "};
    uint8_t kind = for_sale();
    uint16_t n = price[kind];
    uint8_t poor = points < n;
    if (!kind && (uint8_t)(power - POWER_DOUBLE) < 2)
    { /* nothing for sale here, and a boost running */
        kind = power - POWER_DOUBLE + BOOST_LABELS;
        n = power_time;
    }
    uint16_t want = ROW_LABELS;
    if (kind)
    {
        want = kind; /* (in red: the price is kind's own) */
        if (!poor)
            want |= n << 4;
    }
    if (want == label_row)
        return;
    label_row = want;

    uint8_t x = 0;
    if (!kind)
        for (uint8_t b = 0; b < NUM_BOXES; b++)
            x = label_text(x, labels[b].x, labels[b].s, LABEL_COLOR);
    else
    {
        char text[22]; /* 21 letters and the 0 */
        unsigned len = 0;
        const char *name = names[kind - RIFLE];
        if (poor)
        {
            if (*name == ' ')
                name++;
        }
        else if (kind < BOOST_LABELS)
            len = copy_text(text, "FIRE:");
        len += make_text(text + len, name, n);
        x = label_text(0, (uint8_t)(screenWidth + 1 - len * 6) / 2u, text,
                       poor ? COLOR_RED : COLOR_YELLOW); /* centered (the last gap doesn't count) */
    }
    fillRectangle(x, LABEL_Y, screenWidth - x, 8, PANEL_COLOR);
}

/* ================================================================ */
/*  World sprites                                                   */
/* ================================================================ */

/* ---- Fog: things get darker with distance (sea fog: it closes in fast) ----
   In a boss fight it closes in to half these distances, 2, 3 1/2 and 5 cells:
   sprites_in_column() counts a sprite twice as far away, and wall_look() a
   wall half as tall (start_round() redraws every column as a round starts).
   And past BOSS_SIGHT ahead it is black then (cast_ray()). */
#define FOG_NEAR (4 * FIX) /* past 4 cells: one step darker */
#define FOG_MID (7 * FIX)  /* past 7 cells: two steps        */
#define FOG_FAR (10 * FIX) /* past 10 cells: three steps     */
#define LIT_WALL 6         /* map.c's whitewash (rotunda, chapel, lighthouse) is floodlit: never shaded */

/* Halve the brightness `steps` times (each B, G, R field separately) */
static uint16_t darken(uint16_t color, uint8_t steps)
{
    while (steps--)
        color = (color >> 1) & 0x7BEF;
    return color;
}

/* How many fog steps at this distance (x256) */
static uint8_t fog_steps(int32_t dist)
{
    if (dist > FOG_FAR)
        return 3;
    if (dist > FOG_MID)
        return 2;
    if (dist > FOG_NEAR)
        return 1;
    return 0;
}

/* The same for a wall, from its height: a wall `wall` px tall is WALL_SCALE /
   wall cells away, so it is past a fog line at distance d (x256) when it is
   shorter than FOG_H(d), the height of a wall right on that line (rounded up) */
#define FOG_H(d) ((uint8_t)(((int32_t)WALL_SCALE * FIX + (d) - 1) / (d)))
static uint8_t wall_fog(uint8_t wall)
{
    if (wall < FOG_H(FOG_FAR))
        return 3;
    if (wall < FOG_H(FOG_MID))
        return 2;
    if (wall < FOG_H(FOG_NEAR))
        return 1;
    return 0;
}

#define FX_FLIP 1              /* draw mirrored (walking animation) */
#define FX_WHITE 2             /* draw every pixel white (just got hit) */
#define FX_SHADE(s) ((s) << 2) /* s steps darker (fog), but not the colors that glow */
#define SINK_WAKES 12          /* a dead zombie sinks into the floor over ~0.4 s */

/* The world sprites are not painted over the walls either. A 3D column with a
   world sprite in it goes to the LCD with every pixel sent once, in its final
   color: the nearest sprite there fills its rows first, a farther one only the
   rows still free, and the walls (and the gun) the rest (render_world()).
   taken[] says which rows of the column being drawn a sprite already filled:
   one bit per row, row y is bit y & 7 of taken[y >> 3]. */
static uint8_t taken[(VIEW_H + 7) / 8]; /* (row_bit[]: at the top) */

/* The LCD window for the 3D view's rows y0 .. y1-1 (y0 < y1) of the column at
   screen x (COL_WIDTH wide): VIEW_Y rows lower on the screen. noinline: three
   arguments at its calls, not lcd_setArea()'s four. In draw_walls() that keeps
   a register free, so its stack frame is smaller by more than the 2 bytes this
   call's return address adds. */
static __attribute__((noinline)) void column_area(uint8_t x, uint8_t y0, uint8_t y1)
{
    lcd_setArea(x, VIEW_Y + y0, x + COL_WIDTH - 1, VIEW_Y + y1 - 1);
}

/* The first row from y on, before `end`, that is taken (want = 1) or free
   (want = 0); `end` if there is none */
static uint8_t next_row(uint8_t y, uint8_t end, uint8_t want)
{
    uint8_t other = want ? 0x00 : 0xFF; /* 8 rows with none of the kind wanted */
    while (y < end)
    {
        uint8_t b = taken[y >> 3];
        if ((y & 7) == 0 && b == other)
            y += 8; /* skip those 8 rows at once */
        else if ((b ^ other) & row_bit[y & 7])
            return y; /* row y is of the kind wanted */
        else
            y++;
    }
    return end;
}

/* Fill rows y0 .. y1-1 of the column at screen x with color c, except the rows
   already taken; the rows it fills are taken from now on. */
static void claim_rows(uint8_t x, uint8_t y0, uint8_t y1, uint16_t c)
{
    uint8_t e = y0, bit = row_bit[e & 7], *t = &taken[e >> 3]; /* row e is bit `bit` of *t */
    for (;;)
    {
#ifdef __MSP430__
        /* What the C below does, in 13 cycles a taken row and 17 a free one
           (GCC's C took 28-37) */
        __asm__("1: cmp.b %[y1], %[e]\n\t"
                "jc 2f\n\t"
                "bit.b %[bit], 0(%[t])\n\t"
                "jz 2f\n\t"
                "inc.b %[e]\n\t"
                "rla.b %[bit]\n\t"
                "jnc 1b\n\t"
                "mov.b #1, %[bit]\n\t"
                "inc %[t]\n\t"
                "jmp 1b\n"
                "2: mov.b %[e], %[y0]\n"
                "3: cmp.b %[y1], %[e]\n\t"
                "jc 4f\n\t"
                "bit.b %[bit], 0(%[t])\n\t"
                "jnz 4f\n\t"
                "bis.b %[bit], 0(%[t])\n\t"
                "inc.b %[e]\n\t"
                "rla.b %[bit]\n\t"
                "jnc 3b\n\t"
                "mov.b #1, %[bit]\n\t"
                "inc %[t]\n\t"
                "jmp 3b\n"
                "4:"
                : [e] "+r"(e), [bit] "+r"(bit), [t] "+r"(t), [y0] "=&r"(y0), [tk] "+m"(taken)
                : [y1] "r"(y1));
#else
        while (e < y1 && (*t & bit))
        { /* past the taken rows... */
            e++;
            bit <<= 1;
            if (!bit)
            {
                bit = 1;
                t++;
            }
        }
        y0 = e;
        while (e < y1 && !(*t & bit))
        { /* ...then the free rows after them, taken as it goes */
            *t |= bit;
            e++;
            bit <<= 1;
            if (!bit)
            {
                bit = 1;
                t++;
            }
        }
#endif
        if (e == y0)
            return; /* no free row left before y1 */
        /* (fillRectangle(), one call less deep) */
        column_area(x, y0, e);
        lcd_streamColor(c, (uint16_t)(e - y0) * COL_WIDTH);
    }
}

/* A world sprite's run of rows y0 .. y1-1 in the column at screen x, in color c:
   claim_rows(), but not where the gun is solid (the gun is in front of
   everything). g = the gun's picture column here (gun_column()), or 0 for none.
   Runs must come top to bottom. Returns 1 if any of the run is not behind the
   gun, whether or not a nearer sprite took those rows already. */
static uint8_t fill_behind_gun(GunColumn *g, uint8_t x, int16_t y0, int16_t y1, uint16_t c)
{
    uint8_t drew = 0;
    while (y0 < y1)
    {
        uint16_t gun_color;
        int16_t end = y1;
        uint8_t hidden = 0;
        if (g && y1 > g->y)                           /* (not above the gun's next picture row) */
            hidden = gun_at(g, y0, &gun_color, &end); /* the gun is in front here */
        if (end > y1)
            end = y1;
        if (!hidden)
        {
            claim_rows(x, y0, end, c);
            drew = 1;
        }
        y0 = end;
    }
    return drew;
}

/* Where a world sprite shows up on the screen this frame (project()) */
typedef struct
{
    int16_t left, width; /* its left edge and its width, px */
    int16_t top;         /* the row its top image row starts on (can be far off the screen) */
    uint16_t step;       /* screen rows per image row, x256 */
    uint16_t fwd;        /* how far ahead of you it is, x256 */
    uint8_t bottom;      /* the floor, or the bottom of the 3D view: it stops above this row */
    uint8_t i;           /* which world sprite (the zombies, then props[]) */
} Seen;

/* Where does a sprite standing at map position (sx, sy), both x256, show up?
   texels = how many image rows make one wall height (the sprite's scale; 8 or
   more). sunk = 0 standing ... SINK_WAKES = fully under the floor.
   Fills in all of *e but e->i. Returns 0 if it can't be seen: behind you,
   closer than 1/8 cell, or too far away to be a pixel. */
static uint8_t project(int16_t sx, int16_t sy, const Sprite *spr, uint8_t texels, uint8_t sunk, Seen *e)
{
    /* Step 3: arrow from you to the sprite */
    int16_t relX = sx - player.x;
    int16_t relY = sy - player.y;

    /* Step 4: forward and sideways (right = (dirY, -dirX)) */
    int32_t forward = ((int32_t)relX * player.dir_x + (int32_t)relY * player.dir_y) >> 8;
    int32_t sideways = ((int32_t)relX * player.dir_y - (int32_t)relY * player.dir_x) >> 8;
    if (forward < 32) /* behind you, or closer than 1/8 cell */
        return 0;

    /* Step 5: where on screen, and how big. A wall is `cell` pixels tall here, and
       `texels` image rows make one wall height, so the size follows the image's shape. */
    int16_t cell = (int16_t)(((int32_t)WALL_SCALE * 256) / forward);
    int16_t height = (int16_t)(((int32_t)cell * spr->height) / texels);
    int16_t width = (int16_t)((97L * 256 * spr->width) / ((int32_t)texels * forward));
    if (width < 1 || height < 1)
        return 0; /* too far away to see */
    /* screen px per image row, x256: at most cell * 256 / texels = 1280 * 256 / 8, so it fits */
    e->step = (uint16_t)(((int32_t)height << 8) / spr->height);
    /* where the walls' rays put it: same camera plane (PLANE_LEN) as render_world() */
    int16_t centerX = 64 + (int16_t)((16384L * sideways) / ((int32_t)PLANE_LEN * forward));
    e->left = centerX - (width >> 1); /* (width / 2: width > 0) */
    e->width = width;
    /* where the walls meet the floor: (VIEW_H - cell) / 2 + cell, the division
       rounding toward 0 (up, when cell > VIEW_H), worked out on VIEW_H + cell,
       which is never negative (a signed / 2 costs a 15-step shift here) */
    uint16_t sum = VIEW_H + cell;
    if (cell > VIEW_H)
        sum++;
    int16_t floor_y = sum >> 1;
    int16_t top = floor_y - height; /* stand ON the floor */
    if (sunk)
        top += (int16_t)(((int32_t)height * sunk) / SINK_WAKES); /* dying: sink into it */
    e->top = top;
    e->bottom = (floor_y < VIEW_H) ? floor_y : VIEW_H; /* the floor, or the status bar */
    e->fwd = (uint16_t)forward;                        /* (on a 24 x 32 cell map: at most ~10,300) */
    return 1;
}

/* Draw the 2-px column at screen x of world sprite e (picture spr): behind the
   gun, and only in rows no nearer sprite took (claim_rows()). fx = FX_FLIP |
   FX_WHITE | FX_SHADE(fog steps). Returns 1 if part of this column is solid, on
   the screen and not behind the gun (also where a nearer sprite covers it:
   aiming looks at each zombie on its own). noinline: its frame is on the
   stack only while one sprite's column is drawn. */
static __attribute__((noinline)) uint8_t sprite_column(uint8_t x, const Seen *e, const Sprite *spr, uint8_t fx)
{
    /* spr's fields are read where they are needed, not copied into locals: the
       copies ended up in this frame, the deepest one under a column's LCD calls */
    uint8_t drew = 0;
    GunColumn gun;
    GunColumn *g = gun_column(x, &gun) ? &gun : 0; /* the runs go top to bottom, as gun_at() needs */
    int16_t dx = x - e->left;                      /* -1 .. width - 1 */
    uint8_t u = 0;                                 /* which image column */
    if (dx > 0)                                    /* 16 bits are enough: dx * w < 16,000 here (the PC test checks every world sprite) */
        u = (uint16_t)dx * spr->width / (uint16_t)e->width;
    if (u >= spr->width)
        u = spr->width - 1;
    if (fx & FX_FLIP)
        u = spr->width - 1 - u; /* mirrored: read the image right to left */

    const uint8_t *p = spr->mask + u; /* top pixel of that image column */
    /* The top of the current image row on the screen, x65536: the row itself is
       the high word (a shift by 8 is a helper call's loop on this chip) */
    uint32_t y = (uint32_t)(uint16_t)e->top << 16;
    uint8_t rows = spr->height; /* image rows still to go */
    do
    {
        uint8_t idx = *p;
        int16_t y0 = (int16_t)(y >> 16); /* the run's first row */
#ifdef __MSP430__
        /* The run of one color, going DOWN the column, as the C below does: 10
           cycles an image row (GCC kept its values on the stack: 39). lo:hi =
           e->step x256: screen rows per image row, x65536 */
        uint16_t ylo = (uint16_t)y, yhi = (uint16_t)(y >> 16), w = spr->width, lo, hi;
        __asm__("mov %[st], %[lo]\n\t"
                "swpb %[lo]\n\t"
                "mov.b %[lo], %[hi]\n\t" /* hi = e->step >> 8 */
                "sub %[hi], %[lo]\n"     /* lo = e->step << 8 */
                "1: add %[lo], %[ylo]\n\t"
                "addc %[hi], %[yhi]\n\t"
                "dec.b %[rows]\n\t"
                "jz 2f\n\t"
                "add %[w], %[p]\n\t"
                "cmp.b @%[p], %[idx]\n\t"
                "jz 1b\n"
                "2:"
                : [ylo] "+r"(ylo), [yhi] "+r"(yhi), [rows] "+r"(rows), [p] "+r"(p), [lo] "=&r"(lo), [hi] "=&r"(hi)
                : [st] "m"(e->step), [w] "r"(w), [idx] "r"(idx));
        y = (uint32_t)yhi << 16 | ylo;
#else
        uint32_t step = (uint32_t)e->step << 8; /* screen rows per image row, x65536 */
        do
        {              /* run of one color, going DOWN the column */
            y += step; /* add, don't divide */
            if (!--rows)
                break;
            p += spr->width; /* next row: no multiply */
        } while (*p == idx);
#endif

        if (idx == 0 || idx >= spr->palette_size) /* transparent, or a bad index */
            continue;
        int16_t y1 = (int16_t)(y >> 16);
        if (y0 < 0)
        {
            y0 = 0; /* clip to the screen */
            KEEP(y0);
        }
        if (y1 > e->bottom)
            y1 = e->bottom; /* clip at the floor (sinking) / the bottom of the 3D view */
        if (y1 > y0)
        {
            uint16_t c = spr->palette[idx];
            if (fx & FX_WHITE)
                c = COLOR_WHITE; /* hit flash */
            else if (fx >= FX_SHADE(1) && !(spr->glow & (1UL << idx)))
                c = darken(c, fx >> 2); /* fades in the fog (FX_SHADE()), unless that color glows */
            drew |= fill_behind_gun(g, x, y0, y1, c);
        }
    } while (rows);
    return drew;
}

/* ================================================================ */
/*  The island: who stands where                                    */
/* ================================================================ */

/* The world sprites: the zombies first (0 .. NUM_ZOMBIES - 1, where they are:
   zombie_pos[], below), then the props, which never move. */
#define NUM_ZOMBIES 5 /* never more than 5 zombies at once */
_Static_assert(ANY_ON_GROUND == (1 << (NUM_ZOMBIES + 2)) - 4 && POWER_KILLS < 4,
               "power: its kind in bits 0 and 1, ON_GROUND(i) in bit i + 2, every zombie's in 8 bits");
#define ZOMBIE_TEXELS 36 /* image rows per wall height: the 36-row zombie is wall-tall */

/* Never changes: lives in flash */
typedef struct
{
    int16_t x, y; /* position, x256 */
    const Sprite *spr;
    uint8_t texels; /* image rows per wall height: 16 = an 8-row crate is half a wall tall */
} WorldSprite;

static const WorldSprite props[] = {
    {AT(7), AT(9), &lamp_sprite, 8},               /* lamp post on the parade ground, past your door */
    {AT(2), AT(21), &lamp_sprite, 8},              /* lamp post in the exercise yard                 */
    {AT(CRATE_X), AT(CRATE_Y), &crate_sprite, 16}, /* supply crate in the lighthouse: a random gun   */
    {AT(19), AT(9), &crate_sprite, 16},            /* supply crate on the boat slip                  */
};
#define NUM_WORLD (NUM_ZOMBIES + sizeof(props) / sizeof(props[0]))
#define PROP(i) props[(i) - NUM_ZOMBIES] /* world sprite i, a prop */

typedef struct
{
    int16_t x, y;
} Pos;
static Pos zombie_pos[NUM_ZOMBIES]; /* RAM: where each zombie is now */

/* Where zombies come from: at the start of a round each of its zombies
   stands in the middle of one of these cells, at random (start_round()).
   Open ground all over the island, none behind a locked door, no two within
   2 cells of each other in both x and y. */
#define NUM_SPAWNS 7
_Static_assert(NUM_SPAWNS - 2 >= NUM_ZOMBIES, "a cell for every zombie, two near you left out (start_round())");
static const Pos spawns[NUM_SPAWNS] = {
    {AT(8), AT(4)},   /* the parade ground outside your door (the first round's, at power-on) */
    {AT(13), AT(16)}, /* the rotunda, below the watch tower */
    {AT(8), AT(23)},  /* below the exercise yard's fence */
    {AT(17), AT(9)},  /* the boat slip */
    {AT(18), AT(21)}, /* the lighthouse point */
    {AT(10), AT(28)}, /* the far end of the mess wing */
    {AT(22), AT(4)},  /* the quay below the boathouse */
};

/* Zombies chase you, by the clock (not per frame), so they keep the same pace
   however long a frame takes: every ZOMBIE_TICKS watchdog ticks, each living
   zombie steps up to its kind's speed (zombie_speed[]; most: ZOMBIE_SPEED)
   toward you in x and in y.
   8 ticks -> 244 / 8 = ~30 steps a second; x 6/256 = ~0.7 cells a second each way. */
#define ZOMBIE_TICKS 8
#define ZOMBIE_SPEED 6     /* x256 cells per step (you're faster) */
#define ZOMBIE_RADIUS 64   /* keep 1/4 cell away from walls */
#define BITE_RANGE 128     /* closer than 1/2 cell (in x and y): it bites */
static uint8_t clock_used; /* watchdog ticks (wdt_ticks) already turned into zombie steps */

static uint8_t zombie_hp[NUM_ZOMBIES];    /* hits left; 0 = dead / not in this round */
static uint8_t zombie_flash[NUM_ZOMBIES]; /* wakes left to draw it white (hit) */
static uint8_t zombie_sink[NUM_ZOMBIES];  /* wakes left of sinking into the floor (dead) */

/* How each zombie gets round a wall (zombie_step()): 0 while it heads for
   you; ALONG_X or ALONG_Y while it slides along the wall that way (the + way;
   with BACK, the - way), its way to you on the other axis blocked; CROSSING |
   ALONG_X or ALONG_Y once past the wall's end, while it steps on the other
   axis only, toward you */
#define ALONG_X 1 /* (also bit 0 of zombie_step()'s steps taken: x...) */
#define ALONG_Y 2 /* (...bit 1: y) */
#define BACK 4
#define CROSSING 8
static uint8_t zombie_slide[NUM_ZOMBIES];

/* Zombie kinds, picked by start_round(): from round RUNNERS_FROM on, the
   round's last zombie is a runner, twice as fast; in round 5, 15, 25, ...
   (BRUTE_EVERY), zombie 0 is a brute, slower but with three times the health
   (those rounds are the ones with all NUM_ZOMBIES: the brute, three more and
   a runner). Every BOSS_EVERY-th round (10, 20, 30, ...) is a boss fight: one
   zombie alone, the boss, as fast as a runner and with a brute's health. Its
   own music comes before it (boss_tune), and for as long as its round lasts
   (BOSS_FIGHT) the fog closes in and nothing past BOSS_SIGHT shows.
   The same picture, in each kind's own colors (sprites.c). */
enum
{
    NORMAL,
    RUNNER,
    BRUTE,
    BOSS
};
#define RUNNERS_FROM 5
#define BRUTE_EVERY 5
#define BOSS_EVERY (2 * BRUTE_EVERY) /* (start_round(): the brutes' rounds are the others that BRUTE_EVERY divides) */
static uint16_t kinds;               /* zombie i's kind is in bits 2i and 2i + 1 */
/* A boss fight: kinds is BOSS then (zombie 0 the boss, and no other zombie
   in the round), and in no other round */
#define BOSS_FIGHT (kinds == BOSS)
static const uint8_t zombie_speed[4] = {ZOMBIE_SPEED, 2 * ZOMBIE_SPEED, ZOMBIE_SPEED * 2 / 3, 2 * ZOMBIE_SPEED}; /* by kind */
/* by kind, then a power-up's (world_look()) */
#define PICKUP_LOOK 4
static const Sprite *const zombie_look[PICKUP_LOOK + 1] = {&zombie_sprite, &runner_sprite, &brute_sprite, &boss_sprite,
                                                           &pickup_sprite};
#define PICKUP_TEXELS 32 /* a power-up's 8-row crate is a quarter of a wall tall */

static __attribute__((noinline)) unsigned zombie_kind(unsigned i)
{
    uint16_t k = kinds;
    while (i--)
        k >>= 2;
    return k & 3;
}

/* Walking animation: each zombie's picture is mirrored every FLIP_STEPS steps of
   the zombies' clock: 6 x 8 ticks = 48 ticks = ~0.2 s, about 5 times a second.
   (Counted on the clock, not in wakes: a wake takes 8 to 40 ms, depending on
   how much it draws, and the picture should mirror at a steady pace.) */
#define FLIP_STEPS 6
static uint8_t anim; /* clock steps: 0 .. 2 * FLIP_STEPS - 1, then back to 0 */

/* Mirrored this step? Neighbours step out of sync so they don't march in lockstep. */
static uint8_t zombie_flip(uint8_t i)
{
    return (anim >= FLIP_STEPS) ^ (i & 1);
}

/* d, but no further than lim from 0. noinline: one copy for its two uses
   (zombie_step()) */
static __attribute__((noinline)) int16_t clamp16(int16_t d, int16_t lim)
{
    return d > lim ? lim : d < -lim ? -lim
                                    : d;
}

/* Is zombie i close enough to bite? */
static uint8_t in_bite_range(unsigned i)
{
    /* -BITE_RANGE < d < BITE_RANGE, as one unsigned test each */
    return (uint16_t)(player.x - zombie_pos[i].x + BITE_RANGE - 1) < 2 * BITE_RANGE - 1 &&
           (uint16_t)(player.y - zombie_pos[i].y + BITE_RANGE - 1) < 2 * BITE_RANGE - 1;
}

/* Living zombie i takes a step (update_zombies()), up to its kind's speed
   toward where it heads, in x, then in y (like the player: blocked in one,
   it slides in the other), if the cell ZOMBIE_RADIUS past the step is open
   ground. It heads for you, unless it is getting round a wall
   (zombie_slide[]). Blocked both ways, it slides along the wall: along x if
   its way in y is blocked, else along y, the + way first and back the other
   way at a corner, still trying to step toward you across the wall. Once
   that step is free (past the wall's end), it keeps on across, toward you
   and not along, for as long as it can, then heads for you again; so it
   does too when it is level with you (nothing to cross).
   noinline: update_zombies() would run out of registers. */
static __attribute__((noinline)) void zombie_step(unsigned i)
{
    Pos *z = &zombie_pos[i];
    int16_t speed = zombie_speed[zombie_kind(i)];
    uint8_t st = zombie_slide[i];
    int16_t sx = clamp16(player.x - z->x, speed); /* its steps toward you */
    int16_t sy = clamp16(player.y - z->y, speed);
    int16_t to_you = sy; /* across the wall it is getting round, if any */
    if (st)
    { /* along the wall, or crossing: no step along it */
        int16_t v = speed;
        if (st & BACK)
            v = -v;
        if (st & CROSSING)
            v = 0;
        if (st & ALONG_Y)
        {
            to_you = sx;
            sy = v;
        }
        else
            sx = v;
    }
    unsigned m = 0; /* the steps it took: ALONG_X, ALONG_Y */
    if (sx)
    {
        int16_t e = sx + ZOMBIE_RADIUS; /* look ahead: ZOMBIE_RADIUS past the step */
        if (sx < 0)
            e = sx - ZOMBIE_RADIUS;
        if (!is_wall(z->x + e, z->y))
        {
            z->x += sx;
            m = ALONG_X;
        }
    }
    if (sy)
    {
        int16_t e = sy + ZOMBIE_RADIUS;
        if (sy < 0)
            e = sy - ZOMBIE_RADIUS;
        if (!is_wall(z->x, z->y + e))
        {
            z->y += sy;
            m |= ALONG_Y;
        }
    }
    unsigned along = st & (ALONG_X | ALONG_Y);
    if (!along)
    {
        if (!m)
        { /* stuck: slide along x if the way in y is blocked, else along y */
            st = ALONG_X;
            if (!sy)
                st = ALONG_Y;
        }
    }
    else if (m & (along ^ (ALONG_X | ALONG_Y)))
        st = CROSSING | along; /* the way to you across the wall was free: on across */
    else if ((st & CROSSING) || !to_you)
        st = 0; /* blocked while crossing, or nothing to cross: head for you */
    else if (!(m & along))
        st ^= BACK; /* a corner: back the other way */
    zombie_slide[i] = st;
}

/* Living zombies step toward you, getting round walls (zombie_step()), one
   step per clock step, and stop when close enough to bite.
   Also counts down the hit flash and the sinking, once per wake, and on the
   clock the power-up's seconds (power) and the wait before your health
   comes back (regen_wait), then brings it back; a zombie that has sunk may
   leave a power-up, and walking onto it takes it.
   Returns 1 if anything changed on screen (a standing zombie too, when its
   picture mirrors).
   noinline: keeps main()'s own stack frame, which sits under every call, small. */
static __attribute__((noinline)) uint8_t update_zombies(void)
{
    unsigned steps = 0; /* (unsigned: no masking to a byte) */
    uint8_t flipped = 0, changed = 0, second = 0;
    while ((uint8_t)(wdt_ticks - clock_used) >= ZOMBIE_TICKS)
    { /* uint8_t math stays right when wdt_ticks wraps around */
        if ((uint8_t)(clock_used += ZOMBIE_TICKS) < ZOMBIE_TICKS)
            second = 1; /* the clock went round (256 ticks: once at most per wake) */
        steps++;
        if (++anim >= 2 * FLIP_STEPS)
            anim = 0;
        if (anim == 0 || anim == FLIP_STEPS)
            flipped = 1; /* the pictures mirror now */
    }
    if (second)
    {
        if (power_time)
        { /* a second of the power-up's gone: redraw, even with nothing moving,
             for the label row's count of a boost's seconds */
            changed = 1;
            if (!--power_time)
                power = 0; /* its last one */
        }
        unsigned wait = regen_wait;
        if (wait)
            regen_wait = wait - 1;
        else if (player_hp < FULL_HP)
        { /* no bite for a while: a point of health back */
            player_hp++;
            changed = 1;
        }
    }

    for (uint8_t i = 0; i < NUM_ZOMBIES; i++)
    {
        if (zombie_flash[i])
        {
            zombie_flash[i]--;
            changed = 1;
        }
        if (zombie_sink[i])
        { /* dead and sinking: no walking */
            if (!--zombie_sink[i] && (!power || BOSS_FIGHT))
            { /* sunk: sometimes it leaves a power-up in its place, none while one
                 lies about or a boost runs; the boss always does, in place of a boost */
                uint8_t roll = (uint16_t)wdt_ticks % (uint16_t)(BOSS_FIGHT ? POWER_KILLS : POWER_ROLL);
                if (roll <= POWER_KILLS - 1)
                {
                    power = ON_GROUND(i) | (roll + 1);
                    power_time = PICKUP_SECONDS;
                }
            }
            changed = 1;
            continue;
        }
        if (zombie_hp[i] == 0)
        { /* dead or not in this round */
            if ((power & ON_GROUND(i)) && in_bite_range(i))
            { /* you walked onto its power-up: yours (a full magazine at once;
                 power keeps its kind for BOOST_SECONDS either way, so the
                 next one can't drop sooner) */
                power &= 3;
                power_time = BOOST_SECONDS;
                if (power == POWER_AMMO)
                { /* both guns' magazines full */
                    ammo = full_mag();
                    if (other_gun != NO_GUN)
                    {
                        swap_guns();
                        ammo = full_mag();
                        swap_guns();
                    }
                }
                say(buy_sound);
                changed = 1;
            }
            continue;
        }
        if (flipped)
            changed = 1; /* its picture mirrors now: redraw, even standing still */
        for (unsigned s = 0; s < steps && !in_bite_range(i); s++)
        { /* close enough: stand and bite */
            zombie_step(i);
            changed = 1;
        }
    }
    return changed;
}

/* Where is world sprite i right now? Zombies: RAM. Props: flash. */
static Pos world_pos(uint8_t i)
{
    if (i < NUM_ZOMBIES)
        return zombie_pos[i];
    Pos p = {PROP(i).x, PROP(i).y};
    return p;
}

/* The picture world sprite i shows now: a zombie's in its kind's colors (as
   it sinks too), a power-up lying in a zombie's place, or a prop's own.
   noinline: one copy for its two uses, and its frame is gone again before a
   column is drawn. */
static __attribute__((noinline)) const Sprite *world_look(uint8_t i)
{
    if (i >= NUM_ZOMBIES)
        return PROP(i).spr;
    return zombie_look[(power & ON_GROUND(i)) ? PICKUP_LOOK : zombie_kind(i)];
}

/* This frame's world sprites that can be seen, nearest first (of two just as
   far away, the later one first: it is the one in front). Worked out
   once per frame, before any column is drawn. There is room for MAX_SEEN
   (RAM): every zombie, then the nearest props that fit. With more on the
   screen at once, the farthest props are left out. */
#define MAX_SEEN 6
_Static_assert(MAX_SEEN > NUM_ZOMBIES, "every zombie fits, and a prop");
static Seen seen[MAX_SEEN];
static uint8_t n_seen;

/* A zombie you can't see, close by (see_world_sprites()): a rough, low growl
   that rises, then sinks away as it fades, and a quiet end, so the next growl
   can't come sooner than ~0.94 s (230 ticks) after this one began. An original
   sound, like round_tune. */
static const Sound zombie_growl[] INFO_FLASH = {
    /* start   end    ticks  noise   fade */
    {12000, 9000, 25, 0x07FF},    /* a rough growl, rising from ~167 to ~222 Hz */
    {9000, 15000, 45, 0x0FFF, 1}, /* ...sinking away to ~133 Hz as it fades */
    {0, 0, 160},                  /* quiet for ~0.65 s: no other growl yet */
    {0, 0, 0},
};

/* World sprite i can't be seen this frame (see_world_sprites()): behind you,
   or the middle of it off the side of the screen (a wall in between doesn't
   count). If it is a living zombie within GROWL_RANGE of you, in x and in y,
   it growls (zombie_growl), but never over another sound: a wake draws its
   frame after everything else it does, so a growl waits till every other
   sound has ended, and the growl's own quiet end spaces the growls out.
   noinline: one copy for its two uses, and see_world_sprites() keeps its
   registers for the projection math. */
static __attribute__((noinline)) void unseen(uint8_t i)
{
    if (i < NUM_ZOMBIES && zombie_hp[i] &&
        (uint16_t)(zombie_pos[i].x - player.x + GROWL_RANGE - 1) < 2 * GROWL_RANGE - 1 &&
        (uint16_t)(zombie_pos[i].y - player.y + GROWL_RANGE - 1) < 2 * GROWL_RANGE - 1 && !is_talking())
        say(zombie_growl);
}

/* Where is every world sprite on the screen this frame? Fills seen[], and
   lets a zombie close by that you can't see growl (unseen()).
   noinline: its frame (the projection math) is gone again before the columns
   are drawn. */
static __attribute__((noinline)) void see_world_sprites(void)
{
    n_seen = 0;
    for (uint8_t i = 0; i < NUM_WORLD; i++)
    {
        uint8_t sunk = 0, texels = ZOMBIE_TEXELS;
        if (i >= NUM_ZOMBIES)
            texels = PROP(i).texels; /* props never move or sink */
        else
        {
            if (power & ON_GROUND(i))
                texels = PICKUP_TEXELS; /* a power-up lies in its place */
            else if (zombie_hp[i] == 0 && zombie_sink[i] == 0)
                continue; /* dead (and done sinking) or not in this round: not drawn */
            if (zombie_sink[i])
                sunk = SINK_WAKES - zombie_sink[i];
        }
        Pos p = world_pos(i);
        Seen e;
        if (!project(p.x, p.y, world_look(i), texels, sunk, &e))
        {
            unseen(i); /* behind you */
            continue;
        }
        if ((uint16_t)(e.left + (e.width >> 1)) >= screenWidth)
            unseen(i); /* off the side of the screen */
        if ((uint16_t)(e.left + e.width - 1) > (uint16_t)(e.width + screenWidth - 2))
            continue; /* none of it on the screen (left >= 128, or left + width <= 0): no room needed */
        e.i = i;
        uint8_t n = n_seen;
        Seen *s = &seen[n]; /* insertion sort: near -> far (a pointer: an index costs a * 12 each time) */
        if (n == MAX_SEEN)
        { /* full: the zombies come first, and fit, so this is a prop. It takes
             the place of the farthest prop, unless that one is nearer. */
            do
                s--;
            while (s->i < NUM_ZOMBIES);
            if (s->fwd < e.fwd)
                continue;
        }
        else
            n_seen = n + 1;
        while (s != seen && s[-1].fwd >= e.fwd)
        {
            *s = s[-1];
            s--;
        }
        *s = e;
    }
}

/* Draw the world sprites in 3D column col, nearest first (see taken[]), where
   they are in front of its wall, `wall` px tall (this frame's cast_ray()).
   Returns 1 if any is: then taken[] says which rows they filled, and the walls
   get the rest. Notes the nearest living zombie seen in the crosshair's column,
   and every living zombie whose picture is there (the harpoon's targets).
   noinline (and draw_walls() too): inlined, they would make render_world()'s
   frame big, under cast_ray()'s. */
static __attribute__((noinline)) uint8_t sprites_in_column(uint8_t col, uint8_t wall_h)
{
    uint8_t x = col * COL_WIDTH, any = 0;
    uint16_t wall = wall_dist8(wall_h);
    for (uint8_t k = 0; k < n_seen; k++)
    {
        const Seen *e = &seen[k];
        if (x < (e->left & ~1) || x >= e->left + e->width || wall < (e->fwd >> 5))
            continue; /* not in this column, or the wall is in front of it here */
        if (!any)
        {
            memset(taken, 0, sizeof taken); /* a new column: no row taken yet */
            any = 1;
        }
        uint16_t fwd = e->fwd;
        if (BOSS_FIGHT)
            fwd <<= 1;                                   /* the boss's fog: twice as far (at most ~20,600) */
        uint8_t i = e->i, fx = FX_SHADE(fog_steps(fwd)); /* farther = darker */
        const Sprite *spr = world_look(i);
        if (i < NUM_ZOMBIES)
        { /* props never move (a power-up's crate looks the same mirrored) */
            if (zombie_flip(i))
                fx |= FX_FLIP;
            if (zombie_flash[i])
                fx |= FX_WHITE;
        }
        if (sprite_column(x, e, spr, fx) && i < NUM_ZOMBIES && zombie_hp[i] && x <= CROSSHAIR_X &&
            CROSSHAIR_X < x + COL_WIDTH)
        { /* only a living zombie can be shot: the dead sink through */
            if (aim_zombie == NO_ZOMBIE)
                aim_zombie = i;
            aim_all |= row_bit[i];
        }
    }
    return any;
}

/* ================================================================ */
/*  Rounds and shooting                                             */
/* ================================================================ */
/* Round 1: 1 zombie, round 2: 2, and so on up to 5 in round 5, then it cycles
   back to 1 zombie, and every cycle the zombies take one more hit: rounds 6-10
   need 2 shots each, rounds 11-15 need 3, and so on. Never more than 5 zombies
   (NUM_ZOMBIES). From round 5 on, runners and brutes join them, and every 10th
   round is a boss fight (kinds). */

enum
{
    ROUND_PLAYING,
    ROUND_BREAK, /* every zombie gone: the round music waits for the last sound to end */
    ROUND_MUSIC  /* the round music plays, then the next round starts */
};
static uint8_t round_state = ROUND_PLAYING;

/* The round music (about 1.6 s): an original tune in the spirit of the classic
   zombie-game round change, slow and dark, each note plucked like a music box
   (it fades). A wail rises to D and sighs down to C sharp; D again, then a
   drop of a tritone to G sharp, up to A, and down: F slipping to E, then a low
   D that sags toward C sharp as it fades, never quite home. Bigger period =
   lower pitch: 2,000,000 / period = Hz; one tick is ~4.1 ms. (Replaces
   buzzer.c's round_jingle, which is no longer played.) */
static const Sound round_tune[] INFO_FLASH = {
    /* start   end   ticks  noise   fade */
    {9091, 3405, 24},        /* a wail, rising from A3 to D5 */
    {3405, 3608, 40, 0, 1},  /* D5, sighing down to C#5 */
    {3405, 3405, 22, 0, 1},  /* D5 */
    {4816, 4816, 52, 0, 1},  /* G#4: a tritone down */
    {4545, 4545, 32, 0, 1},  /* A4 */
    {5727, 6067, 56, 0, 1},  /* F4, slipping to E4 */
    {6811, 7216, 160, 0, 1}, /* D4, sagging toward C#4 as it fades out */
    {0, 0, 0},
};

/* The boss's music (about 1.5 s), in place of the round music before every
   boss fight: the island's alarm. A siren wails up from A3 to E5 and back
   down, two notes ring out a tritone apart (G sharp, then D: the round
   music's tritone, turned upside down), and a low A sinks to D in a rough
   growl as it fades: the warden is out. An original tune, like round_tune. */
static const Sound boss_tune[] INFO_FLASH = {
    /* start   end    ticks  noise   fade */
    {9091, 3034, 80},              /* the siren, rising from A3 to E5 */
    {3034, 9091, 80},              /* ...and falling back */
    {4816, 4816, 30, 0, 1},        /* G#4 */
    {6811, 6811, 30, 0, 1},        /* D4: a tritone down */
    {9091, 13621, 150, 0x03FF, 1}, /* A3, sinking to D3 in a growl as it fades */
    {0, 0, 0},
};

/* A new round: its zombies, their kinds and health, and where each comes
   from. That is one of spawns[] at random, never one another of them took,
   nor one within 2 cells of you (in x and in y), where it would be on you at
   once. The dice are the watchdog clock as the round starts, which depends on
   when you cleared the round before (or pressed fire to restart): its digits
   in base NUM_SPAWNS pick the cells, zombie 0's first. At power-on the clock
   still reads 0, so the first zombie comes from the parade ground outside your
   door. */
static void start_round(void)
{
    round_num++;
    uint16_t r = round_num - 1, b = round_num;
    uint8_t hp = 1; /* 1, 1, 1, 1, 1, 2, 2, ... */
    while (r >= NUM_ZOMBIES)
    { /* (round_num - 1) / 5 and % 5 without the division calls, once a round */
        r -= NUM_ZOMBIES;
        hp++;
    }
    while (b >= BOSS_EVERY)
        b -= BOSS_EVERY;            /* round_num % BOSS_EVERY: 0 = the boss's round, BRUTE_EVERY = a brute's */
    uint8_t count = (uint8_t)r + 1; /* 1, 2, 3, 4, 5, 1, 2, ... */
    if (b == 0)
        count = 1; /* the boss, alone */
    uint8_t brute_hp = hp > 255 / 3 ? 255 : hp * 3;

    uint16_t kd = 0; /* kinds, put together here (shorter code than on kinds itself) */
    for (uint8_t i = NUM_ZOMBIES; i-- > 0;)
    { /* last to first: each kind goes in at the bottom, so zombie 0's ends up in bits 0 and 1 */
        uint8_t kind = NORMAL, h = hp;
        if (i == count - 1 && round_num >= RUNNERS_FROM)
            kind = RUNNER;
        if (i == 0 && (b == 0 || b == BRUTE_EVERY))
        {
            kind = b ? BRUTE : BOSS;
            h = brute_hp;
        }
        kd = kd << 2 | kind;
        zombie_hp[i] = (i < count) ? h : 0;
        zombie_flash[i] = 0;
        zombie_sink[i] = 0;
        zombie_slide[i] = 0;
    }
    kinds = kd;

    unsigned dice = wdt_ticks, used = 0; /* the spawn cells taken: bit k for spawns[k] */
    for (unsigned i = 0; i < NUM_ZOMBIES; i++)
    { /* every zombie, those not in this round too: out of play, they still stand on open ground */
        unsigned k = dice, rest = 0;
        while (k >= NUM_SPAWNS)
        { /* k = dice % NUM_SPAWNS, the rest of the dice for the next zombie */
            k -= NUM_SPAWNS;
            rest++;
        }
        dice = rest;
        for (;;)
        { /* (there are always cells enough: no 5 x 5 cells hold more than 2 of the 7, which leaves 5) */
            const Pos *s = &spawns[k];
            if (!(used & row_bit[k]) && ((unsigned)(CELL(s->x) - CELL(player.x) + 2) > 4 ||
                                         (unsigned)(CELL(s->y) - CELL(player.y) + 2) > 4))
                break; /* free, and not close to you */
            if (++k == NUM_SPAWNS)
                k = 0;
        }
        used |= row_bit[k];
        zombie_pos[i] = spawns[k];
    }
    invalidate_x(0, screenWidth); /* every column redrawn: the boss's fog and darkness may come or go
                                     (and after power-on or a restart, the whole 3D view is new) */
    round_state = ROUND_PLAYING;  /* the status bar shows the new number at the next render() */
}

static uint8_t firing_allowed(void)
{
    return round_state == ROUND_PLAYING && game_state == GAME_PLAYING;
}

/* The reload's click (the swap's too), but not over the round music: any
   other sound ends it, and the next round starts as it stops (a reload begun
   while the last zombie sank can end during it). noinline: one copy for its
   two uses. */
static __attribute__((noinline)) void say_reload(void)
{
    if (round_state != ROUND_MUSIC)
        say(reload_sound);
}

/* Is any zombie still alive, or still sinking, or a power-up lying in a
   zombie's place? */
static uint8_t zombies_around(void)
{
    if (power & ANY_ON_GROUND)
        return 1;
    for (uint8_t i = 0; i < NUM_ZOMBIES; i++)
        if (zombie_hp[i] || zombie_sink[i])
            return 1;
    return 0;
}

/* Called every wake. Returns 1 if a new round started (needs a render).
   noinline: keeps main()'s own stack frame small (see update_zombies()). */
static __attribute__((noinline)) uint8_t update_rounds(void)
{
    if (round_state == ROUND_PLAYING)
    {
        if (!zombies_around())
            round_state = ROUND_BREAK; /* everyone's dead and gone: round over */
        return 0;
    }
    if (is_talking())
        return 0; /* the last gunshot, or the music, still playing */
    if (round_state == ROUND_BREAK)
    { /* the last sound is over: the round music, or the boss's before a boss fight */
        uint16_t b = round_num + 1;
        while (b >= BOSS_EVERY)
            b -= BOSS_EVERY; /* the next round % BOSS_EVERY, as start_round() works it out: 0 = the boss's */
        say(b ? round_tune : boss_tune);
        round_state = ROUND_MUSIC;
        return 0;
    }
    start_round(); /* music done: next round */
    return 1;
}

/* One shot = the gun's damage (the pistol: 1; upgraded, twice its own) to
   the zombie in the crosshair, and points for it; the harpoon's to every
   zombie in the crosshair, the points for each. aim_zombie and aim_all are
   what the frame on screen when you fired shows there (sprites_in_column()
   noted them), so a shot can't hit what you can't see: a zombie behind a
   wall, beside the crosshair, or seen through a gap in its picture. While a
   boost runs, every hit kills, or earns twice the points. Returns 1 on a hit. */
static uint8_t shoot(void)
{
    uint8_t targets = aim_all, hit = 0;
    unsigned damage = gun_damage[gun_kind];
    if (owned & OWNS(PAP))
        damage += damage;
    if (power == POWER_KILLS)
        damage = 255; /* more than any zombie's health */
    if (gun_kind != HARPOON)
        targets = aim_zombie == NO_ZOMBIE ? 0 : row_bit[aim_zombie]; /* the nearest alone */
    for (uint8_t z = 0; targets; z++, targets >>= 1)
    {
        uint8_t hp = zombie_hp[z];
        if (!(targets & 1) || hp == 0)
            continue; /* not in the crosshair, or dead: missed */
        uint16_t earned = POINTS_HIT;
        hp = hp > damage ? hp - damage : 0;
        zombie_hp[z] = hp;
        if (hp == 0)
        {
            zombie_sink[z] = SINK_WAKES; /* dead: sink into the floor (no longer shootable) */
            zombie_flash[z] = 0;
            earned += POINTS_KILL;
        }
        else
            zombie_flash[z] = 2; /* hurt: flash white for 2 wakes */
        if (power == POWER_DOUBLE)
            earned += earned;
        earned += points;
        points = earned < points ? 0xFFFF : earned; /* stops at 65535 */
        hit = 1;
    }
    return hit;
}

/* ================================================================ */
/*  Your health, the damage flash, game over                        */
/* ================================================================ */

#define BITE_COOLDOWN 30 /* after a bite, ~1 s before the next one can hurt */
#define HURT_WAKES 6     /* red bars at the edges of the 3D view for ~0.2 s: the cooldown's first 6 wakes */
#define EDGE_W 4         /* red bars: 4 px wide (2 columns) on each side */
/* The red bars are up */
#define HURTING (bite_cooldown > BITE_COOLDOWN - HURT_WAKES)

/* A line of the GAME OVER screen: "label *n" (n = 0: the label alone), centered at row y */
static __attribute__((noinline)) void over_line(uint8_t y, const char *label, const uint16_t *n, uint16_t color)
{
    char text[13]; /* the longest: "POINTS " and 5 digits (65535), then 0 */
    unsigned len = make_text(text, label, n ? *n : 0);
    if (!n)
        text[--len] = 0; /* no number: cut the 0 off */
    text_at((uint8_t)(screenWidth - len * 6) / 2u, y, text, color, COLOR_BLACK);
}

static void game_over(void)
{
    game_state = GAME_OVER;
    held_before = 0xFF; /* fire must be let go before a press restarts */
    say(game_over_sound);
    clearScreen(COLOR_BLACK);
    bar_drawn = 0; /* this screen covers the status bar and the HUD too: draw them whole after the restart */
    over_line(60, "GAME OVER", 0, COLOR_RED);
    over_line(76, "ROUND ", &round_num, COLOR_WHITE);
    over_line(88, "POINTS ", &points, COLOR_WHITE);
    over_line(100, "PRESS FIRE", 0, COLOR_WHITE);
}

/* Back to round 1 with full health and ammo, RESTART_POINTS points, the
   pistol and nothing else bought; the whole screen gets redrawn. */
static void restart_game(void)
{
    player.x = START_X;
    player.y = START_Y;
    player.angle = START_ANGLE;
    update_vectors(&player);
    player_hp = MAX_HP;
    ammo = MAG_SIZE;
    points = RESTART_POINTS;
    gun_kind = PISTOL;
    other_gun = NO_GUN; /* the pistol alone */
    owned = 0;          /* the doors locked again, no upgrades */
    power = 0;          /* no power-up, nor its seconds */
    power_time = 0;
    player.map = 0;
    bite_cooldown = 0; /* (and no red bars) */
    regen_wait = 0;
    gun_state = GUN_IDLE;
    held_before = 0xFF;     /* the press that restarted doesn't fire */
    clock_used = wdt_ticks; /* the zombies' clock ran on during game over: no catching up */
    round_num = 0;
    game_state = GAME_PLAYING;
    start_round(); /* round 1, every column redrawn (the gun is drawn in them) */
}

/* Game over screen: wait for fire to be let go, then pressed. Returns 1 on restart.
   noinline: keeps main()'s own stack frame small (see update_zombies()). */
static __attribute__((noinline)) uint8_t update_game_over(void)
{
    uint8_t held = ~P1IN & SW_ACTION, now = held & ~held_before;
    held_before = held;
    if (!now)
        return 0;
    restart_game();
    return 1;
}

/* Bites, cooldown, red-bar countdown. Returns 1 if the screen needs a render.
   noinline: keeps main()'s own stack frame small, and game_over()'s text out of it. */
static __attribute__((noinline)) uint8_t update_health(void)
{
    uint8_t changed = 0;

    unsigned cooldown = bite_cooldown;
    if (cooldown)
        bite_cooldown = --cooldown;
    if (cooldown >= BITE_COOLDOWN - HURT_WAKES)
    { /* the red bars were up */
        changed = 1;
        if (cooldown == BITE_COOLDOWN - HURT_WAKES)
        { /* bars done: redraw under them */
            invalidate_x(0, EDGE_W);
            invalidate_x(screenWidth - EDGE_W, screenWidth);
        }
    }
    if (cooldown == 0)
    {
        for (uint8_t i = 0; i < NUM_ZOMBIES; i++)
        {
            if (zombie_hp[i] && in_bite_range(i))
            { /* a living zombie is on you */
                player_hp--;
                bite_cooldown = BITE_COOLDOWN; /* (the red bars too) */
                regen_wait = REGEN_DELAY;      /* no health back for a while */
                say(hurt_sound);
                changed = 1;
                if (player_hp == 0)
                {
                    if (owned & OWNS(SPARE_LIFE))
                    { /* the spare life: back on your feet, with full health */
                        owned &= ~OWNS(SPARE_LIFE);
                        player_hp = FULL_HP;
                        say(buy_sound);
                    }
                    else
                        game_over();
                }
                break; /* one bite at a time */
            }
        }
    }
    return changed;
}

/* ================================================================ */
/*  Rendering: walls, sprites, gun, red bars, crosshair, bar, HUD   */
/* ================================================================ */

/* The ray math (cast_ray()) and the sprite math (see_world_sprites()) are kept
   out of line (noinline), so their big stack frames are gone again before a
   column is drawn and never sit under the LCD calls.
   RAM is 512 bytes for data + bss + stack together. */

/* 65536 / |r| rounded down, for any r but 0 (|-32768| too), with a 16-bit
   division (the 32-bit one costs about three times as much): 65535 / |r| is
   one less than that exactly when |r| divides 65536, that is when |r| is a
   power of two. noinline: one copy for cast_ray()'s two rays. */
static __attribute__((noinline)) uint32_t inverse(int16_t r)
{
    uint16_t a = r;
    if (r < 0)
    {
        a = -a;
        KEEP(a);
    }
    uint32_t q = 65535U / a;
    if (!(a & (a - 1)))
        q++;
    return q;
}

/* f * d / 256 rounded down, for f = 0..256 and f * d under 2^31: shift and add
   over f's 9 bits (the library's 32-bit multiply goes over up to 32). */
static int32_t times_frac(uint16_t f, uint32_t d)
{
    uint32_t p = 0;
    for (; f; f >>= 1, d <<= 1)
        if (f & 1)
            p += d;
    return (int32_t)(p >> 8);
}

_Static_assert(FIX == 4 * NUM_COLS && PLANE_LEN == FIX, "cast_ray()'s 16-bit ray math");
_Static_assert((uint32_t)WALL_SCALE *FIX <= 0xFFFF, "cast_ray()'s 16-bit height division");

/* The boss's darkness (cast_ray()): the height of a wall BOSS_SIGHT away */
#define DARK_H ((uint8_t)((uint32_t)WALL_SCALE * FIX / BOSS_SIGHT))
_Static_assert(BOSS_SIGHT > FIX && DARK_H > 0, "the boss's darkness starts past 1 cell, where walls still show");

/* Cast the ray of 3D column col: returns its wall's look (hit << 4 | u << 1 |
   side, above: 9 bits) << 16 | its height in pixels (at most WALL_SCALE). */
static __attribute__((noinline)) uint32_t cast_ray(uint8_t col)
{
    /* The ray: dir + plane * camX / 256, where camX = (2 col + 1) * 256 / NUM_COLS
       - 256 (-252 at the left .. +252 at the right) says where on the window
       this column looks. That is 4 * c, c = 2 col + 1 - NUM_COLS, so plane * camX
       / 256 = plane * c / 64, the same rounded down: a 16-bit multiply, since
       |plane| <= 256 and |c| <= 63. The camera plane is dir turned 90 degrees,
       as long (PLANE_LEN == 256: player.c): (dir_y, -dir_x). */
    int8_t c = (int8_t)(2 * col + 1 - NUM_COLS);
    int16_t rayX = player.dir_x + ((int16_t)(player.dir_y * c) >> 6);
    int16_t rayY = player.dir_y + ((int16_t)(-player.dir_x * c) >> 6);

    int16_t mapX = CELL(player.x), mapY = CELL(player.y); /* which cell we're in */

    /* distance to cross one whole cell in X / Y (x256). 65536 / ray = 256 * (256 / ray) */
    int32_t deltaX = rayX ? inverse(rayX) : 0x7FFFFFL;
    int32_t deltaY = rayY ? inverse(rayY) : 0x7FFFFFL;

    /* the way to step, and how far it is to the cell's edge that way: where
       inside the cell we are (the low byte), or what is left of the cell */
    int8_t stepX = 1, stepY = 1;
    uint16_t toX = FIX - LOW(player.x), toY = FIX - LOW(player.y);
    if (rayX < 0)
    {
        stepX = -1;
        toX = LOW(player.x);
    }
    if (rayY < 0)
    {
        stepY = -1;
        toY = LOW(player.y);
    }
    int32_t sideX = times_frac(toX, deltaX), sideY = times_frac(toY, deltaY); /* distance to the next X / Y line */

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
        hit = map_cell(mapX, mapY); /* (an open door: no wall) */
    }
    if (hit > NUM_WALL_TYPES)
        hit = 0; /* not a wall type */

    /* straight-ahead distance (no fisheye), x256 */
    int32_t dist = side ? sideY - deltaY : sideX - deltaX;
    if (dist < 8)
        dist = 8;      /* avoid giant / divide-by-zero */
    uint16_t look = 0; /* no wall in reach */
    if (hit)
    { /* where across the cell the ray hit says which column of the picture: the
         low byte (0..255) of the spot's y on an x line, of its x on a y line. A
         low byte needs only the low 16 bits of dist * ray: a 16-bit multiply. */
        uint8_t at = (side ? LOW(player.x) : LOW(player.y)) +
                     (uint8_t)(((unsigned)(uint16_t)dist * (uint16_t)(side ? rayX : rayY)) >> 8);
        uint8_t u = at / (256 / TEX_W);
        int16_t mirror = rayX; /* > 0: from this side the cell's low end is on your right */
        if (side)
            mirror = -rayY;
        if (mirror > 0)
        {
            u = TEX_W - 1 - u; /* so mirror the picture */
            KEEP(u);
        }
        look = (uint16_t)hit << 4 | u << 1 | side;
    }
    /* wall height in pixels: WALL_SCALE * FIX / dist, at most WALL_SCALE, which
       it is up to dist = FIX; past that a 16-bit division gives it (0 from 65536 on) */
    uint8_t h = WALL_SCALE;
    if (dist > FIX)
        h = dist < 65536L ? (uint16_t)((uint32_t)WALL_SCALE * FIX) / (uint16_t)dist : 0;
    if (BOSS_FIGHT && h < DARK_H)
    { /* the boss's darkness: a wall this short is farther away than BOSS_SIGHT,
         so none shows (look 0): black, as tall as a wall BOSS_SIGHT away, the
         same in every column out there, and no sprite past it shows */
        h = DARK_H;
        look = 0;
    }
    return (uint32_t)look << 16 | h;
}

/* A wall column top to bottom is BANDS bands of one color each: band 0 the
   ceiling, bands 1 .. TEX_H the texel rows of column u of its type's picture,
   band TEX_H + 1 the floor. Texel row k starts at row top + k * wall / TEX_H,
   top = (VIEW_H - wall) / 2 rounded down (rows off the 3D view are cut), and
   it shows the texel's color one step darker on a y side, plus the fog at the
   wall's height; the floodlit walls never darker. */
#define BANDS (TEX_H + 2)

/* ends[i] = the row band i ends before, cut to the 3D view (0 .. VIEW_H: a
   band with no rows on the screen ends where the one before it ends), for a
   wall `wall` px tall. Texel row k starts at row top + k * wall / TEX_H,
   rounded down: with wall = TEX_H * q + r that is k * q rows, plus 1 each
   time the remainders r add up past TEX_H. Adds alone, no multiply or divide. */
static void band_ends(uint8_t *ends, uint8_t wall)
{
    int16_t y = ((int16_t)VIEW_H - wall) >> 1; /* the wall's top (negative: above the view) */
    uint8_t q = wall / TEX_H, r = wall % TEX_H, err = 0;
    for (uint8_t i = 0; i <= TEX_H; i++)
    {
        *ends++ = y < 0 ? 0 : y < VIEW_H ? y
                                         : VIEW_H;
        y += q;
        err += r;
        if (err >= TEX_H)
        {
            err -= TEX_H;
            y++;
        }
    }
    *ends = VIEW_H; /* the floor */
}

/* A wall column's picture column and colors */
typedef struct
{
    const uint8_t *row;         /* its picture's top row (map.h: 2 bytes a row) */
    uint8_t bit;                /* its texels' bit in each row: bit u */
    uint16_t color[TEX_COLORS]; /* its wall type's colors, shaded */
} WallLook;

/* Which of its wall type's colors the texel at bit `bit` of picture row `row`
   shows. Counted down from 3 on purpose: written as "v = 1 if the bit is
   set", GCC -Os made (0 - x) >> 15 of it, and with no barrel shifter that
   is a 15-step loop in a library call: a third slower frames by walls. This
   way it is two tests and two jumps, written into each caller (a call
   would cost about as much again). */
static inline __attribute__((always_inline)) uint8_t texel(const uint8_t *row, uint8_t bit)
{
    uint8_t v = 3;
    if (!(row[0] & bit))
        v -= 1;
    if (!(row[1] & bit))
        v -= 2;
    return v;
}

/* No wall in reach (look 0): the wall band is black, whatever the texels say */
static const uint16_t no_wall[TEX_COLORS];

static void wall_look(WallLook *w, uint16_t look, uint8_t wall)
{
    uint8_t hit = look >> 4, shade = 0;
    const uint16_t *palette = no_wall;
    w->row = wall_textures[0][0];
    if (hit)
    {
        palette = wall_palettes[hit - 1];
        w->row = wall_textures[wall_texture[hit - 1]][0];
        if (hit != LIT_WALL)
        {
            if (BOSS_FIGHT)
                wall >>= 1; /* the boss's fog: a wall half as tall is twice as far away */
            shade = (look & 1) + wall_fog(wall);
        }
    }
    w->bit = row_bit[(look >> 1) & (TEX_W - 1)];
    for (uint8_t i = 0; i < TEX_COLORS; i++)
        w->color[i] = darken(palette[i], shade);
}

/* The color of band i of a wall column that looks like w (written into each
   caller, as texel() is: it runs for every band of every column drawn) */
static inline __attribute__((always_inline)) uint16_t band_color(const WallLook *w, uint8_t i)
{
    if (i == 0)
        return CEILING_COLOR;
    if (i > TEX_H)
        return FLOOR_COLOR;
    return w->color[texel(w->row + 2 * (uint8_t)(i - 1), w->bit)];
}

#define MAX_RUNS 8 /* runs of changed rows kept apart; past that, the last one reaches on down */
#define RUN_GAP 3  /* changed runs fewer rows apart than this go out as one: a new LCD area costs about that much */
_Static_assert(2 * MAX_RUNS <= (VIEW_H + 7) / 8, "the runs fit in taken[]");

/* The walls in 3D column col: the ceiling, the wall's picture (all black
   with no wall in reach: look 0) and the floor, with the gun in front where
   it is solid. look and wall: its cast_ray(). sprites = 1: world sprites took
   some of its rows (sprites_in_column(): taken[]), and the walls get the
   others. sprites = 0: last_look[] and last_wall[] say what the column shows
   now (unknown when last_wall[] is 0xFF), and only the rows that can have
   changed are sent: turning or stepping right next to a wall shows another
   column of the same picture, and moving the wall's top and bottom leaves the
   ceiling and the floor around them. last_look[] and last_wall[] get the new
   picture (with sprites: unknown, so the next frame draws all of it, which
   erases a sprite that has gone).
   noinline: its frame is gone again before the next ray. */
static __attribute__((noinline)) void draw_walls(uint8_t col, uint16_t look, uint8_t wall, uint8_t sprites)
{
    uint8_t was_look = last_look[col], was_wall = last_wall[col];
    uint8_t look8 = look, wall8 = wall; /* this picture in last_look[] and last_wall[] (see there) */
    if (look > 0xFF)
    {
        wall8 = WALL_SCALE + 1 + (wall >> 1);
        if (wall & 1)
            look8 |= 0x80;
    }
    last_look[col] = look8;
    last_wall[col] = sprites ? 0xFF : wall8;
    if (!sprites && look8 == was_look && wall8 == was_wall)
        return; /* the same picture */

    uint8_t *run = taken; /* no sprites: the rows to send, top to bottom: first row, row after, first row, ...
                             (taken[] is only used while a column with world sprites is drawn) */
    uint8_t n = 2;        /* run[] entries in use */
    uint8_t was_bit = 0;  /* the same wall type, side and height as before: the old picture column's bit */
    if (!sprites)
    {
        run[0] = 0;
        run[1] = VIEW_H; /* the old picture unknown: all of the column */
        if (was_wall == 0xFF || !was_look)
            ;
        else if (wall8 == was_wall && !((look8 ^ was_look) & 0xF1))
            was_bit = row_bit[(was_look >> 1) & (TEX_W - 1)]; /* only u changed: below */
        else
        { /* rows that are ceiling, or floor, in both pictures keep their color:
             the rows of the taller of the two walls are the ones that change */
            uint8_t tall = was_wall;
            if (tall > WALL_SCALE)
            { /* a wall type 16 and up (above last_wall[]) */
                tall = (uint8_t)(tall - (WALL_SCALE + 1)) * 2;
                if (was_look & 0x80)
                    tall++;
            }
            if (tall < wall)
                tall = wall;
            int16_t top = ((int16_t)VIEW_H - tall) >> 1, bottom = top + tall;
            if (top < 0)
            {
                top = 0;
                KEEP(top);
            }
            run[0] = top;
            run[1] = bottom < VIEW_H ? bottom : VIEW_H;
        }
    }

    uint8_t ends[BANDS];
    WallLook now;
    band_ends(ends, wall);
    wall_look(&now, look, wall);
    if (was_bit)
    { /* the same wall type, side and height: the same bands and colors, only
         another picture column. Just the texel rows whose texel changes. */
        const uint8_t *t = now.row;
        /* both texels' bits (two different ones): a texel row keeps its
           texel when each of its 2 bytes has both bits or neither, that
           is when (the byte & both) - 1, 8 bits, is not below both - 1
           (one bit alone gives less) */
        uint8_t both = now.bit | was_bit, least = both - 1;
        n = 0;
        for (uint8_t k = 0; k < TEX_H; k++, t += 2)
        {
            uint8_t y = ends[k], to = ends[k + 1];
            if (y == to || ((uint8_t)((t[0] & both) - 1) >= least && (uint8_t)((t[1] & both) - 1) >= least))
                continue; /* no rows on the screen, or the same texel */
            if (n && y - run[n - 1] < RUN_GAP)
                run[n - 1] = to; /* close to the last run: it reaches on to here */
            else if (n < 2 * MAX_RUNS)
            {
                run[n] = y;
                run[n + 1] = to;
                n += 2;
            }
            else
                run[n - 1] = to;
        }
    }

    GunColumn gun;
    GunColumn *g = gun_column(col * COL_WIDTH, &gun) ? &gun : 0;
    uint8_t i = 0, k = 0, y = 0; /* i: the band that row y is in */
    uint8_t known = 0xFF;        /* the band whose color is in next (worked out once, not again) */
    uint16_t next = 0;
    for (;;)
    {
        uint8_t stop;
        if (sprites)
        { /* the next rows no sprite took */
            y = next_row(y, VIEW_H, 0);
            stop = next_row(y, VIEW_H, 1);
            if (y == stop)
                break;
        }
        else
        {
            if (k == n)
                break;
            y = run[k];
            stop = run[k + 1];
            k += 2;
        }
        column_area(col * COL_WIDTH, y, stop);
        while (y < stop)
        {
            while (ends[i] <= y)
                i++;
            uint16_t color = i == known ? next : band_color(&now, i);
            while (ends[i] < stop && (next = band_color(&now, known = i + 1)) == color)
                i++; /* the bands after it in the same color go out with it */
            uint8_t end = ends[i] < stop ? ends[i] : stop;
            int16_t to = end;
            if (g) /* the gun's color where it is solid; to = where that changes */
                gun_at(g, y, &color, &to);
            if (to > end)
                to = end;
            lcd_streamColor(color, (uint16_t)(to - y) * COL_WIDTH);
            y = to;
        }
    }
}

/* Every 3D column that changed: the world sprites in it (nearest first), then
   the walls and the gun in the rest, every pixel sent once, in its final color.
   A column with a world sprite in it is drawn every frame (they move), and the
   frame after it too, which erases them once they are gone. A column with no
   world sprite in it sends only its rows that changed (draw_walls()). */
static __attribute__((noinline)) void render_world(void)
{
    for (uint8_t col = 0; col < NUM_COLS; col++)
    {
        uint32_t ray = cast_ray(col);
        uint8_t wall = (uint8_t)ray;
        draw_walls(col, ray >> 16, wall, sprites_in_column(col, wall)); /* the sprites first: they are in front */
    }
}

/* The island from above, in the place of the 3D view (both turn buttons
   held: update_player()). Map row x is the 3D view's rows MAP_TOP + 4x .. + 3
   and map column y screen columns 4y .. 4y + 3, the map as map.c's pictures draw it
   (facing +x is facing down the screen). Each cell is its wall type's map
   color (the second of its colors), open ground (an open door too) the
   floor's, the sea around the island black; on top, a 2x2 dot for you
   (yellow) and each living zombie (red), its bottom-right pixel where it
   stands. One LCD area, every pixel sent once.
   noinline: its frame is gone again before the status bar is drawn. */
#define MAP_TOP ((VIEW_H - 4 * MAP_WIDTH) / 2) /* 14: the map's top row in the 3D view (screen row 24) */
static __attribute__((noinline)) void draw_map(void)
{
    uint8_t dot_x[NUM_ZOMBIES + 1], dot_y[NUM_ZOMBIES + 1]; /* each dot's bottom-right pixel: yours, then the zombies' */
    unsigned dots = 0;
    for (unsigned i = 0; i <= NUM_ZOMBIES; i++)
    {
        Pos p = {player.x, player.y};
        if (i)
        {
            if (!zombie_hp[i - 1])
                continue; /* dead (sinking too) or not in this round */
            p = zombie_pos[i - 1];
        }
        dot_x[dots] = (uint16_t)p.y >> 6; /* 4 px a cell: x256 / 64 */
        dot_y[dots] = MAP_TOP + ((uint16_t)p.x >> 6);
        dots++;
    }
    lcd_setArea(0, VIEW_Y, screenWidth - 1, VIEW_Y + VIEW_H - 1);
    for (unsigned y = 0; y < VIEW_H; y++)
    {
        unsigned row = (uint8_t)(y - MAP_TOP) >> 2, on = 0; /* the map row here (MAP_WIDTH and up: none) */
        for (unsigned d = 0; d < dots; d++)
            on |= (uint8_t)(dot_y[d] - y) < 2; /* a dot on this row */
        uint16_t color = COLOR_BLACK;
        unsigned n = 0; /* pixels in that color, not sent yet */
        for (unsigned x = 0; x < screenWidth;)
        {
            uint16_t c = COLOR_BLACK;
            unsigned w = 4; /* a whole cell in that color... */
            if (row < MAP_WIDTH)
            {
                uint8_t t = map_cell(row, x >> 2);
                c = t ? wall_palettes[t - 1][1] : FLOOR_COLOR;
            }
            if (on)
            { /* ...but pixel by pixel in the rows with a dot */
                w = 1;
                for (unsigned d = 0; d < dots; d++)
                    if ((uint8_t)(dot_x[d] - x) < 2 && (uint8_t)(dot_y[d] - y) < 2)
                    {
                        c = d ? COLOR_RED : COLOR_YELLOW; /* yours first: on top */
                        break;
                    }
            }
            if (c != color)
            {
                lcd_streamColor(color, n);
                color = c;
                n = 0;
            }
            n += w;
            x += w;
        }
        lcd_streamColor(color, n);
    }
}

/* Over the 3D view: the red bars (just got bitten) and the crosshair (not on
   the map). noinline: fillRectangle()'s fifth argument goes on the stack, and
   in render() that slot (and a saved register) would sit under every column. */
static __attribute__((noinline)) void draw_overlay(void)
{
    if (HURTING)
    { /* just got bitten: red bars at the edges of the 3D view */
        fillRectangle(0, VIEW_Y, EDGE_W, VIEW_H, COLOR_RED);
        fillRectangle(screenWidth - EDGE_W, VIEW_Y, EDGE_W, VIEW_H, COLOR_RED);
    }
    if (!player.map)
        fillRectangle(CROSSHAIR_X - 1, VIEW_Y + CROSSHAIR_Y - 1, 2, 2, COLOR_WHITE); /* crosshair: tiny, so just redraw it */
}

static void render(void)
{
    aim_zombie = NO_ZOMBIE; /* sprites_in_column() notes the zombie under the crosshair, if one shows */
    aim_all = 0;
    if (player.map)
    {
        draw_map();
        invalidate_x(0, screenWidth); /* the 3D view comes back whole */
    }
    else
    {
        see_world_sprites(); /* where the world sprites are on the screen this frame */
        render_world();      /* the columns that changed: world sprites, walls and gun, each pixel sent once */
    }
    draw_overlay();    /* the red bars and the crosshair */
    draw_status_bar(); /* only what changed (the HUD too): nothing else ever draws there */
    draw_label_row();  /* its labels, or a price (if that changed) */
}

/* ================================================================ */
/*  Main + tick                                                     */
/* ================================================================ */

int main(void)
{
    configureClocks(); /* stop watchdog, 16 MHz CPU, 8 MHz SMCLK */
    lcd_init();
    buzzer_init(); /* Timer A + P2.6 for the buzzer */

    P1OUT &= ~RED_LED; /* "CPU busy" LED */
    P1DIR |= RED_LED;

    P1DIR &= ~SW_ACTION; /* fire button: input with pull-up, polled */
    P1REN |= SW_ACTION;
    P1OUT |= SW_ACTION;

    P2DIR &= ~SWITCHES; /* buttons: inputs with pull-ups, polled */
    P2REN |= SWITCHES;
    P2OUT |= SWITCHES;

    clearScreen(COLOR_BLACK);

    start_round(); /* round 1; it forces every column to draw the first time */
    update_vectors(&player);
    render(); /* first frame: walls with the gun, world sprites, crosshair, status bar, HUD */

    enableWDTInterrupts(); /* ~244 ticks per second */

    while (1)
    {
        P1OUT &= ~RED_LED;
        __bis_SR_register(LPM0_bits | GIE); /* sleep until the tick wakes us */
        P1OUT |= RED_LED;

        if (game_state == GAME_OVER)
        {
            if (update_game_over())
                render(); /* back to round 1: full redraw */
            continue;
        }

        uint8_t moved = update_player(&player);
        moved |= update_zombies(); /* a zombie stepped, mirrored, flashed or sank */
        uint8_t gun_changed = update_gun();
        uint8_t new_round = update_rounds();
        uint8_t hurt = update_health(); /* may end the game (it draws its own screen) */
        if (game_state == GAME_OVER)
            continue; /* no render: the GAME OVER screen stays */
        if (moved || gun_changed || new_round || hurt)
            render();
    }
}

void __interrupt_vec(WDT_VECTOR) WDT(void)
{
    static uint8_t ticks = 0;
    wdt_ticks++;   /* the zombies' clock */
    speech_tick(); /* buzzer sounds advance every tick */
    if (++ticks >= INPUT_TICKS)
    {
        ticks = 0;
        __bic_SR_register_on_exit(CPUOFF); /* wake main to check the buttons */
    }
}
