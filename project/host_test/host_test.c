/* PC test for the island-prison zombie game: drawing, shooting, ammo, chasing zombies,
   bites, game over, rounds.

   The game file (src/main.c) is compiled into this program with its main()
   renamed, and the real lcdutils.c, draw.c, renderer.c, sprites.c, map.c,
   player.c, trig.c and buzzer.c are linked in unchanged. Only the chip is fake:
     - msp430.h (in this folder) turns the hardware registers into variables;
     - every byte lcdutils.c sends over SPI goes to an emulated ST7735 screen
       that keeps the 128 x 160 picture (lcd_byte() below);
     - this program presses the buttons (P1IN, P2IN);
     - this program makes time pass by running the game's own watchdog handler,
       WDT(), which drives the zombies' clock and the buzzer sounds (pass_time()),
       so is_talking() stays true for as long as a sound really plays;
     - the clock setup is a stub, and the buzzer is silent.

   The game's main() runs as written. Each time it goes to sleep, host_sleep()
   checks the wake it just had and the frame on the screen (check_frame()):
     1. the rules: the test keeps its own model of the game, written from the
        spec (model_wake()): from the state before the wake, the fire button,
        the clock and where you ended up, it works out the zombies' chase steps
        (1 per ZOMBIE_TICKS watchdog ticks, x and y tried separately, stopping
        in bite range; each the round's kind's speed: 6, a runner 12, a brute
        4; blocked both ways, a zombie slides along the wall, the + way first,
        back at a corner, and once past the wall's end it goes on across
        toward you: model_zombie_step()), the hit flash and the sinking, the gun (one shot per
        press, the submachine gun a shot every 5 wakes while fire is held;
        click when empty, hold to reload), each shot (the zombie that
        aim_oracle() finds under the crosshair loses 1 health, 2 with the
        rifle, 5 with the shotgun, 1 with the submachine gun, never below 0:
        white for 2 wakes, or sinking at 0; 10 points a hit, 50 more for the
        kill; the harpoon gun's harpoon takes 6 from every zombie that
        aim_oracle() finds there, the farther ones too), two guns at most (one
        in hand, one on your back: forward and back pressed together, with a
        gun on your back and the gun in hand at rest or reloading, make them
        change places, each with its rounds and its upgrade, with
        reload_sound (none in the round music); a reload stops there), the
        two racks (a press at one
        whose gun you don't carry, with no zombie under the crosshair, is
        never a shot: with the points it buys that gun, in hand with a full
        magazine, the rifle 500 points and 10 rounds, the shotgun 2500 and 2;
        the gun in hand goes on your back if nothing is there, or else is
        gone; without the points a puzzled sound), the crate (the same at a
        cell beside it, facing it, whatever guns you carry: 950 points, and
        the watchdog clock's 8 bits as the game woke, % 5, give nothing (an
        "uh oh"), the submachine gun (24 rounds), the harpoon gun (3), the
        rifle or the shotgun, a full magazine even of the gun in hand; the
        gun on your back comes to your hands, the one there going on your
        back), the doors and the upgrades (the same from a cell
        beside one, facing it: the cell wing's four doors 750, the
        chapel's two 1000, open ground from then on; the fast-reload machine
        1500, reloads in 15 wakes, not 30; the thick-skin machine 2500, full
        health 5, not 3, no health at once; each sold once, all of it gone at
        the restart; spec_wall()),
        the upgrade machine in the chapel (3000: the gun in hand takes
        twice its damage and holds twice its rounds, the magazine filled; the
        upgrade stays with that gun, on your back too, until another gun takes
        its place; the crate's roll of the same gun keeps it), the three
        other machines (running faster 1500: player.c's
        steps, checked by the story; rapid fire 2500: the flash and the kick
        half as long, 1 and 2 wakes; a spare life 2000: bitten to 0, back up
        with full health, then for sale again), the power-ups (a zombie that
        sinks out of sight with none about rolls the clock as the game woke,
        % 15: 0, 1, 2 leave full ammo, double points or one-shot kills in its
        place for 15 seconds; the boss always leaves one, the clock % 3 its
        kind, even while a boost runs, which ends there; walking onto one
        takes it (full ammo: both
        guns' magazines), the boost lasts 30 seconds; a second each time the
        zombies' 8-bit clock goes round),
        the sounds in order (last, as the frame is drawn, a growl if nothing
        else plays: a living zombie within 2 cells that you can't see,
        behind you or off the side of the screen; model_growl()), the rounds
        (over only when the last zombie has sunk and no power-up lies there,
        then the music, played to its end: no reload_sound during it, from a
        reload or a swap, would cut it short; then the
        next round; each zombie's kind and health from the spec: from round 5
        the last zombie a runner, every 5th round zombie 0 a brute with 3 x
        the health, but every 10th the boss alone (a runner's speed, a
        brute's health), with the boss's music before it in place of the
        round music; and where each starts: one of 7 spawn cells, picked by
        the watchdog clock (model_spawn())), bites (1 HP, then
        BITE_COOLDOWN wakes), health coming back (a point each time the
        zombies' clock goes round, once it has gone round twice since the last
        bite, up to full: 3, 5 with the thick skin), the red bars, game over
        and the restart
        (RESTART_POINTS points: the game's setting; the pistol alone, nothing
        bought, no power-up). Every value and every sound the game made must
        match;
     2. while playing: keep the picture the normal (incremental) drawing made,
        force a full redraw (every last_wall = 0xFF, bar_drawn = 0, a blank
        screen, then render()); the two must match pixel for pixel,
        the full redraw must paint every pixel, the column and status bar state
        must match, and the LCD must get clean windows (no pixels past a
        window's end or off the screen, apart from clearScreen()'s own 130 x 161
        window, which spills past the edges on purpose; no window left half
        filled, no command in the middle of a pixel);
     3. what must be on it: the status bar (rows BAR_Y..159: the panel, the
        labels, or at a rack or the crate its price (rack_prompt()), the boxes, and
        ROUND, HEALTH and AMMO in big digits in the right colors, pixel for
        pixel as the font has it); the HUD over the 3D view (rows 0..HUD_H - 1:
        PTS and the points, a symbol for each upgrade bought from a machine,
        lit or dim); the 3D view between them (rows VIEW_Y..BAR_Y - 1: below,
        its rows count from its own top); the walls of every column
        centered in the 3D view and ending at its bottom, each showing its wall
        type's picture row by row (texel_color(): in a boss fight, in the fog
        at half its distances, fog_scale()), and in each column the wall
        type, the side and the part of its picture that column's ray hits, at
        the height its distance gives (check_ray_columns(): the ray cast again
        with doubles; in a boss fight a wall farther ahead than BOSS_SIGHT
        shows black, as tall as a wall that far away, spec_dark_h()), and
        every ray's look and height bit for bit what the
        plain 32-bit math gives (check_ray_math()); the two bytes the game
        keeps for each column (last_wall, last_look; the machines' walls,
        types 16 and up, packed another way) decoded must be that column's
        ray (compute_true_walls(), check_wall_codes()); the gun in front of
        everything, pixel for pixel where its state puts it (gun_pixel(): at
        rest, kicked up, the muzzle flash alone, or nothing while reloading;
        a bought gun: its own picture, the flash too 16 px higher; upgraded,
        the same in the upgrade's colors, the flash too);
        the red bars while bitten (3D view only), the white crosshair in the
        middle of the view; the 3D view exactly as painting it the simple way
        gives (the walls and the gun, then each world sprite on its own,
        farthest first, each tested against the real wall heights, in its fog
        as the spec has it (fog_at(), the boss's too); each zombie
        in its kind's colors, a power-up as a little crate in gold
        (spec_world_look()); 6 world sprites at most: every zombie in view,
        then the props in view, nearest first, while there is room
        (SPEC_ROOM)), and no
        sprite ever in a column where the wall is nearer (worked out by the
        test itself); each sprite drawn with the gun up paints exactly what it
        paints with no gun, minus the gun's own pixels; zombies never inside a
        wall. On the GAME OVER screen: exactly that screen (with the points);
     3b. what the frame sent to the screen: since the last picture checked,
        nothing may have drawn in the status bar except the numbers whose
        value changed and the label row if what it says changed, each of
        their pixels sent once (no pixel shows one color and then another: no
        blink). A frame where none of that changed sends it nothing. Only the first frame and the one after GAME OVER draw
        the bar whole. No pixel of the 3D view may show two colors during a
        frame either: the gun, the world sprites and the walls never blink
        (only the crosshair and the red bars, painted over the view, may).
        With both turn buttons held, the island map in the 3D view's place,
        pixel for pixel as the test draws it (map_into(): the cells in their
        wall types' colors, the open doors as ground, you and the living
        zombies as dots, the red bars), and nothing under the crosshair;
     4. put the incremental picture back, let time pass (0..10 ticks while the
        frame was drawn, then sleep until the watchdog wakes the game), choose
        the next buttons, and return: the game wakes up and draws the next frame.
   Three ways to press the buttons:
     - random (the default): walk, turn, tap or hold fire at random, swap
       guns, die, restart. Every TELEPORT_EVERY frames the player is also
       dropped somewhere
       else on the island, usually near a zombie or a prop and facing it, now
       and then at one of the racks, the crate, a door or an upgrade (half
       the time with the points for it), and then stands still and taps
       fire, so every corner gets drawn, many shots aim and some presses try to
       buy; while a power-up lies about, half the time near it instead,
       walking onto it;
     - rounds: before every wake the player is put next to a living zombie,
       until round 15 is cleared (rounds_plan()). Each round starts with a shot
       aimed 90 degrees away from the zombie and one at it through a wall, which
       must both miss; then the player stands 1.5 cells away facing it
       (farther, up to 4, where no spot that near has room and a clear view:
       a zombie at a dead end), and clearing the round must take exactly as
       many presses as its zombies have health together; no runner (nor any
       zombie) may get a bite in.
       Here and in the story no power-up drops by chance: a wake whose roll
       would leave one is slept through (pass_time()), but the boss's (it
       always leaves one);
     - story: the scripted checks, from power-on (story_after_wake()): zombie 0
       comes from its spawn to you in the guardhouse, 3 bites, GAME OVER, held
       fire doesn't restart, let go + press does (zombie 0 at a spawn cell the
       clock picks); with the pistol alone forward and back together do
       nothing; 6 shots, a click, the reload;
       a zombie behind the guardhouse wall can't be hit, through the doorway it
       can; the white flash, the sinking, the round ending once it has sunk;
       standing right on the dead zombie through the round music: no bite;
       then two zombies lined up: the crosshair and the shot take the nearer;
       a bite from behind while standing still: the red bars clear cleanly,
       and with the zombie gone the health comes back;
       walking up to the barred window and turning in front of it; at the
       rifle rack, a press without the points (a puzzled sound), with them but
       a zombie in the crosshair (a shot), during the round music (nothing),
       then buying it (the pistol on your back with its rounds); one rifle
       shot kills a zombie with health 2, 10 shots empty it, the reload fills
       it to 10; at the rack with the rifle a press shoots; forward and back
       swap the two guns, once a press; pressed while a shot's flash shows,
       nothing; pressed during a reload, the swap stops it; at the rifle's
       rack with the rifle on your back, no price and a press is no buy; at
       the boathouse's shotgun rack, a press without the points (a puzzled
       sound), then with exactly 2500 buying it in place of the rifle (the
       pistol stays on your back); one shotgun shot kills a zombie with
       health 5, 2 shots empty
       it, the reload fills it to 2; the rifle is for sale again, and at the
       shotgun's rack with the shotgun a press shoots; at the supply crate its
       price from each side, a press without the points (a puzzled sound),
       then with exactly 950 three presses timed by the clock: nothing, the
       shotgun again (a full magazine), the rifle; the prices of the doors and
       the upgrades, a press without the points (a puzzled sound), then
       opening the cell wing's doors and walking through, the fast reload (15
       wakes), opening the chapel's doors and walking in, the thick skin
       (health comes back up to 5);
       the island map on both turn buttons (no turning, a shot can't hit);
       the upgrade machine: a press without the points (a puzzled sound),
       then the rifle upgraded (20 rounds, a shot takes 4, the reload fills
       20, the gun and its flash in the upgrade's colors); the upgraded rifle
       swapped onto your back, the crate's rifle brings it back to your hands,
       still upgraded; at the crate the
       rifle again (still upgraded), the submachine gun (no longer upgraded,
       the machine's price back; fire held, a shot every 5 wakes), the
       harpoon gun (one harpoon through two zombies lined up); walking, then
       running after the watch tower's machine (40, then 60 a wake); rapid
       fire (harpoons 4 wakes apart, not 9; the reload as long as without
       it); the spare life (bitten to 0:
       back up, no GAME OVER); the power-ups (nothing at % 15 = 3; full ammo,
       double points, one-shot kills at 0, 1, 2 (full ammo fills the gun on
       your back too); none while a boost runs;
       the label counting down, even in the round music with nothing else
       moving; a power-up lying there holds the round);
       rounds 5, 10, 15 and 30: the
       runner, the brute and the boss, their health, their speed walking up
       the lighthouse point, the boss's music before rounds 10 and 30 (the round music
       before 15), the boss's fog closing in (the boss 6 cells off in the
       darkest fog, the walls darker), the boss growling 1 1/2 cells behind
       you (again once the growl has ended) and past the side of the screen,
       but not in front of you nor 2 1/4 cells behind you; its reward (a
       power-up in its place with a boost running and the clock % 15 at 3 or
       more; behind you, it doesn't growl), the fog gone again in round 15,
       its five zombies side by side, the three kinds in their own colors;
       the guns swapped
       twice in the round music, without a sound (one would cut the music
       short); bitten to death, GAME
       OVER shows the points, and the restart takes the harpoon gun, the
       pistol's place on your back, the open doors, the upgrades and a
       running boost away (RESTART_POINTS points to start).
   Each time the test moves things, it redraws and checks that picture too.
   At the end it also checks that sprites line up with the walls: each one is
   drawn centered where the walls' rays put it, standing on the line where the
   walls meet the floor (check_projection()).

   usage: host_test SEED WAKES TELEPORT_EVERY OUT_DIR SHOWCASE [rounds|story]
     SHOWCASE 1: also save pictures: first_frame.png, town_frame.png,
                 zombie_frame.png, walk_a.png and walk_b.png; with "rounds":
                 round_frame.png; with "story": hurt_frame.png, game_over.png,
                 reload_frame.png, flash_frame.png, sink_frame.png,
                 window_frame.png, rack_frame.png, rifle_frame.png,
                 shotgun_rack_frame.png, shotgun_frame.png, crate_frame.png,
                 doors_frame.png, doors_open_frame.png, reload_machine_frame.png,
                 chapel_frame.png, skin_machine_frame.png, map_frame.png,
                 pap_frame.png, upgraded_frame.png, upgraded_flash_frame.png,
                 smg_frame.png, harpoon_frame.png, run_machine_frame.png,
                 rapid_machine_frame.png, life_machine_frame.png,
                 drop_frame.png, boost_frame.png, boss_frame.png and kinds_frame.png
   Build and run it with run.sh. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* ================================================================ */
/*  The game: src/main.c with its main() renamed                    */
/* ================================================================ */
#define main game_main
#define say host_say       /* the game's say() calls go through host_say() (below) */
#define render game_render /* the game's own render() calls go straight there; the test's go through render() */
#include "../src/main.c"
#undef main
#undef say
#undef render
void say(const Sound *phrase); /* the real one, in buzzer.c */

/* The test's own redraws (the full redraw every frame must match, a scene the
   story sets) draw with the game's render(), and so with see_world_sprites(),
   where a zombie you can't see may growl: test_drawing tells host_say() that
   such a growl is the test's doing, not the game's, and to drop it. */
static int test_drawing;
static void render(void)
{
    test_drawing++;
    game_render();
    test_drawing--;
}

#define SCR_W screenWidth
#define SCR_H screenHeight

/* ================================================================ */
/*  The fake chip                                                   */
/* ================================================================ */

/* Registers (declared in msp430.h). Buttons read 0 when pressed (pull-ups). */
volatile uint8_t P1IN = 0xFF, P1OUT, P1DIR, P1REN, P1SEL, P1SEL2;
volatile uint8_t P2IN = 0xFF, P2OUT, P2DIR, P2REN, P2SEL, P2SEL2;
volatile uint8_t UCB0CTL0, UCB0CTL1, UCB0BR0, UCB0BR1;
volatile uint16_t TAR, TACTL, CCR0, CCR1, CCTL0;

/* Clock setup: nothing to do on a PC (pass_time() runs the watchdog handler) */
void configureClocks(void) {}
void enableWDTInterrupts(void) {}
void timerAUpmode(void) {}

/* ================================================================ */
/*  Emulated ST7735 screen                                          */
/* ================================================================ */

static uint16_t screen[SCR_H][SCR_W]; /* what the screen shows (BGR565) */
static uint8_t painted[SCR_H][SCR_W]; /* 1 = written since the last blank */

static struct
{
    uint8_t cmd, nargs, args[4]; /* last command and its data bytes so far */
    uint16_t xs, xe, ys, ye;     /* the window, from CASET / RASET */
    uint16_t x, y;               /* where the next pixel goes */
    uint8_t hi, have_hi;         /* first (high) byte of a pixel */
    uint8_t writing;             /* inside a RAMWR */
    long written, area;          /* pixels since RAMWR, window size */
} lcd;

/* Problems on the LCD bus, counted until clear_problems() */
enum
{
    PB_OVERFLOW,
    PB_OFFSCREEN,
    PB_SHORT,
    PB_SPLIT,
    PB_BADWIN,
    PB_COUNT
};
static const char *const problem_names[PB_COUNT] = {
    "pixels past the end of their window", "pixels off the 128x160 screen",
    "windows not completely filled", "commands in the middle of a pixel", "bad windows"};
static long problems[PB_COUNT];
static long pixels_sent; /* pixels the screen received, in total */
static long bytes_sent;  /* bytes it received over the SPI: commands, their arguments, pixels */
static long wake_pixels; /* pixels the game sent in its last wake */

/* Writes since the last picture was checked: how often each pixel was written,
   and which pixels a write changed after they were already written since then
   (the pixel showed one color, then another: a blink). For the status bar
   and the HUD (IN_BARS()) also all writes, and all such blinking writes. */
static uint8_t px_hits[SCR_H][SCR_W], px_blink[SCR_H][SCR_W];
static long bar_writes, bar_blinks;
#define IN_BARS(y) ((y) >= BAR_Y || (y) < HUD_H) /* the status bar's rows, or the HUD's: not the 3D view's */

static void clear_problems(void) { memset(problems, 0, sizeof problems); }

static void end_write(void) /* a RAMWR ends: did it fill its window? */
{
    if (lcd.writing && lcd.written < lcd.area)
        problems[PB_SHORT]++;
    lcd.writing = 0;
}

/* clearScreen() (draw.c) fills 130 x 161 pixels from (0, 0): past the right
   and bottom edges, on purpose. Only that window may spill off the screen. */
static int clear_screen_window(void)
{
    return lcd.xs == 0 && lcd.ys == 0 && lcd.xe == SCR_W + 1 && lcd.ye == SCR_H;
}

static void put_pixel(uint16_t color)
{
    pixels_sent++;
    if (++lcd.written > lcd.area)
        problems[PB_OVERFLOW]++; /* wrapped around onto the window's start */
    if (lcd.x < SCR_W && lcd.y < SCR_H)
    {
        uint8_t *hits = &px_hits[lcd.y][lcd.x];
        if (*hits && screen[lcd.y][lcd.x] != color)
        {
            px_blink[lcd.y][lcd.x] = 1;
            bar_blinks += IN_BARS(lcd.y);
        }
        bar_writes += IN_BARS(lcd.y);
        if (*hits < 255)
            (*hits)++;
        screen[lcd.y][lcd.x] = color;
        painted[lcd.y][lcd.x] = 1;
    }
    else if (!clear_screen_window())
        problems[PB_OFFSCREEN]++;
    if (++lcd.x > lcd.xe)
    { /* left to right, then down, like the real chip */
        lcd.x = lcd.xs;
        if (++lcd.y > lcd.ye)
            lcd.y = lcd.ys;
    }
}

/* One byte from the SPI. is_data = the D/C pin (P1.4) when it was sent. */
static void lcd_byte(uint8_t b, uint8_t is_data)
{
    bytes_sent++;
    if (!is_data)
    { /* a command */
        if (lcd.have_hi)
            problems[PB_SPLIT]++;
        lcd.have_hi = 0;
        if ((lcd.cmd == 0x2A || lcd.cmd == 0x2B) && lcd.nargs != 4)
            problems[PB_BADWIN]++; /* CASET / RASET take exactly 4 bytes */
        end_write();
        lcd.cmd = b;
        lcd.nargs = 0;
        if (b == 0x2C)
        { /* RAMWR: pixels start at the window's top-left corner */
            if (lcd.xs > lcd.xe || lcd.ys > lcd.ye)
                problems[PB_BADWIN]++;
            lcd.x = lcd.xs;
            lcd.y = lcd.ys;
            lcd.written = 0;
            lcd.area = (long)(lcd.xe - lcd.xs + 1) * (lcd.ye - lcd.ys + 1);
            lcd.writing = 1;
        }
        return;
    }
    switch (lcd.cmd)
    {
    case 0x2A: /* CASET: first column hi, lo, last column hi, lo */
    case 0x2B: /* RASET: the same for rows */
        if (lcd.nargs < 4)
            lcd.args[lcd.nargs] = b;
        if (++lcd.nargs == 4)
        {
            uint16_t first = (uint16_t)(lcd.args[0] << 8 | lcd.args[1]);
            uint16_t last = (uint16_t)(lcd.args[2] << 8 | lcd.args[3]);
            if (lcd.cmd == 0x2A)
            {
                lcd.xs = first;
                lcd.xe = last;
            }
            else
            {
                lcd.ys = first;
                lcd.ye = last;
            }
        }
        break;
    case 0x2C: /* RAMWR: 2 bytes per pixel, high byte first */
        if (!lcd.have_hi)
        {
            lcd.hi = b;
            lcd.have_hi = 1;
        }
        else
        {
            lcd.have_hi = 0;
            put_pixel((uint16_t)(lcd.hi << 8 | b));
        }
        break;
    default: /* COLMOD, MADCTL ...: settings, not pictures */
        break;
    }
}

/* lcdutils.c sends each byte with `UCB0TXBUF = b`, which msp430.h turns into
   `*host_spi_slot() = b`. The byte is stored after this call returns, so each
   call first passes the previous byte on to the screen. */
static uint8_t spi_slot, spi_pending, spi_dc;

volatile uint8_t *host_spi_slot(void)
{
    if (spi_pending)
        lcd_byte(spi_slot, spi_dc);
    spi_pending = 1;
    spi_dc = (P1OUT & BIT4) != 0; /* the D/C pin as this byte goes out */
    return &spi_slot;
}

static void spi_flush(void) /* deliver the last byte and close the window */
{
    if (spi_pending)
        lcd_byte(spi_slot, spi_dc);
    spi_pending = 0;
    end_write();
}

/* ================================================================ */
/*  PNG output (uncompressed "stored" deflate: any viewer opens it) */
/* ================================================================ */

#define PNG_SCALE 3
static const char *out_dir;
static uint32_t crc_table[256];

static void crc_init(void)
{
    for (uint32_t n = 0; n < 256; n++)
    {
        uint32_t c = n;
        for (int k = 0; k < 8; k++)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_table[n] = c;
    }
}

static uint32_t crc(uint32_t c, const uint8_t *p, size_t n)
{
    while (n--)
        c = crc_table[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return c;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void png_chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len)
{
    uint8_t b[4];
    put32(b, len);
    fwrite(b, 1, 4, f);
    fwrite(type, 1, 4, f);
    if (len)
        fwrite(data, 1, len, f);
    uint32_t c = crc(0xFFFFFFFFu, (const uint8_t *)type, 4);
    c = crc(c, data, len);
    put32(b, c ^ 0xFFFFFFFFu);
    fwrite(b, 1, 4, f);
}

/* Save a 128 x 160 BGR565 picture as a PNG, PNG_SCALE times bigger */
static void save_png(const char *name, uint16_t img[SCR_H][SCR_W])
{
    const uint32_t w = SCR_W * PNG_SCALE, h = SCR_H * PNG_SCALE, stride = 1 + w * 3;
    const size_t raw_len = (size_t)h * stride;
    uint8_t *raw = malloc(raw_len);
    for (uint32_t y = 0; y < h; y++)
    {
        uint8_t *row = raw + (size_t)y * stride;
        row[0] = 0; /* filter: none */
        for (uint32_t x = 0; x < w; x++)
        {
            uint16_t c = img[y / PNG_SCALE][x / PNG_SCALE];
            uint8_t r = c & 0x1F, g = (c >> 5) & 0x3F, b = c >> 11; /* BGR565 */
            row[1 + x * 3] = (uint8_t)(r << 3 | r >> 2);
            row[2 + x * 3] = (uint8_t)(g << 2 | g >> 4);
            row[3 + x * 3] = (uint8_t)(b << 3 | b >> 2);
        }
    }
    const size_t blocks = (raw_len + 65534) / 65535;
    uint8_t *z = malloc(2 + blocks * 5 + raw_len + 4), *q = z;
    *q++ = 0x78; /* zlib header: deflate, no dictionary */
    *q++ = 0x01;
    for (size_t off = 0; off < raw_len; off += 65535)
    {
        size_t n = raw_len - off < 65535 ? raw_len - off : 65535;
        *q++ = off + n == raw_len; /* last block?, type 00 = stored */
        *q++ = (uint8_t)n;
        *q++ = (uint8_t)(n >> 8);
        *q++ = (uint8_t)~n;
        *q++ = (uint8_t)(~n >> 8);
        memcpy(q, raw + off, n);
        q += n;
    }
    uint32_t a = 1, s = 0; /* Adler-32 of the raw bytes */
    for (size_t i = 0; i < raw_len; i++)
    {
        a = (a + raw[i]) % 65521;
        s = (s + a) % 65521;
    }
    put32(q, s << 16 | a);
    q += 4;

    uint8_t ihdr[13] = {0};
    put32(ihdr, w);
    put32(ihdr + 4, h);
    ihdr[8] = 8; /* 8 bits per channel */
    ihdr[9] = 2; /* RGB */
    char path[512];
    snprintf(path, sizeof path, "%s/%s", out_dir, name);
    FILE *f = fopen(path, "wb");
    if (f)
    {
        fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
        png_chunk(f, "IHDR", ihdr, 13);
        png_chunk(f, "IDAT", z, (uint32_t)(q - z));
        png_chunk(f, "IEND", NULL, 0);
        fclose(f);
    }
    else
        printf("  could not write %s\n", path);
    free(raw);
    free(z);
}

/* ================================================================ */
/*  The test                                                        */
/* ================================================================ */

static int seed, frames, teleport_every, showcase;
static int frame; /* the frame being checked: 0 = the power-on picture */
static uint32_t rng;

static uint32_t rnd(void) /* xorshift32 */
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

/* ================================================================ */
/*  Results                                                         */
/* ================================================================ */

static long checks, play_checks, over_checks; /* pictures checked: in all, playing, GAME OVER */
static long bad_frames, unpainted_frames, state_frames, lcd_frames;
static long status_errors, bar_errors, crosshair_errors, over_errors, occlusion_errors;
static long depth_errors;        /* a sprite drawn where the wall in front of it is nearer */
static long column_errors;       /* a wall column (or the gun in it) not where the 3D view puts it */
static long status_write_errors; /* the status bar drawn on outside a changed number, or a pixel blinking */
static long bar_quiet, bar_updates, bar_wholes; /* frames: bar sent nothing / only changed numbers / whole */
static long gun_errors;          /* a gun pixel not showing the gun's color (check_gun()) */
static long gun_blink_errors;    /* a gun pixel that showed another color during a frame (check_view_blinks()) */
static long behind_gun_errors;   /* a sprite not drawn behind the gun exactly (check_behind_gun()) */
static long gun_frames[4];       /* pictures checked with the gun at rest / flash / recoil / reloading */
static long view_blink_errors;   /* a pixel of a world sprite or a wall that showed two colors in a frame */
static long gun_px_checked, gun_blink_frames, hidden_px; /* (stats for the report) */
static long top_blink_frames, top_blink_px; /* crosshair / red bar pixels that blinked: frames, pixels */
static long sprite_math_errors; /* a world sprite too big for the game's 16-bit sprite math */
static long aim_errors, model_errors, wall_errors, story_errors, round_errors;
static long spec_errors; /* the game's constants that differ from the spec (check_spec_numbers()) */
static int spec_numbers; /* how many constants that checks */
static long inc_pixels, inc_frames, full_pixels, full_frames, pixels_mark;
static long inc_bytes, full_bytes, bytes_mark; /* the same in SPI bytes */
static long sprite_frames, eye_frames, lamp_frames, zombie_checks;
static int most_sprite_cols;
static uint16_t eye_colors[32], lamp_colors[32];
static int n_eye, n_lamp;
static uint8_t zombie_color[65536]; /* 1 = a zombie color at some fog level (not black) */

static int rounds_mode, story_mode; /* neither: random play */
static long teleports;

/* Showcase pictures (random play) */
static uint16_t town_pic[SCR_H][SCR_W], zombie_pic[SCR_H][SCR_W];
static int town_score = -1, zombie_score = -1, town_at, zombie_at;

/* The incremental picture and state, kept aside during the full redraw */
static uint16_t inc_screen[SCR_H][SCR_W], full_screen[SCR_H][SCR_W];
static uint8_t inc_wall[NUM_COLS], inc_look[NUM_COLS];
static uint8_t inc_bar_drawn, inc_aim, inc_aim_all;
static uint16_t inc_shown[NUM_SHOWN], inc_label_row;
static uint8_t true_wall[NUM_COLS];  /* this frame's wall height in every column (compute_true_walls()) */
static uint16_t true_look[NUM_COLS]; /* ...and its look: hit << 4 | u << 1 | side (9 bits) */
static int bars_seen;                /* the red bars are on the screen in the frame checked last */

/* What the game had when it last woke up (set at the end of host_sleep()) */
static long ticks_total;                /* watchdog ticks so far */
static long ticks_seen;                 /* ticks before the game's last wake: all it has seen */
static int wake_pressed;                /* the fire button during that wake */
static int wake_swap;                   /* forward and back held together during that wake */
static int wake_talking;                /* is_talking() as it woke */
static int game_drew;                   /* it drew the 3D view in that wake: see_world_sprites() ran (host_sleep()) */
static uint8_t aim_at_wake = NO_ZOMBIE; /* aim_oracle() for the frame on screen as it woke */
static uint8_t aim_all_at_wake;         /* ...and the zombies it found there: bit i for zombie i */

static void report_lcd(const char *which)
{
    long total = 0;
    for (int i = 0; i < PB_COUNT; i++)
        total += problems[i];
    if (!total)
        return;
    if (++lcd_frames <= 5)
        for (int i = 0; i < PB_COUNT; i++)
            if (problems[i])
                printf("  frame %d (%s): %ld %s\n", frame, which, problems[i], problem_names[i]);
}

static const char *gun_name(int gun)
{
    return gun == PISTOL    ? "pistol"
           : gun == SMG     ? "submachine gun"
           : gun == HARPOON ? "harpoon gun"
           : gun == RIFLE   ? "rifle"
           : gun == SHOTGUN ? "shotgun"
                            : "no such gun";
}

static void describe_frame(void)
{
    printf("    %s, round %d (%s), HP %d, ammo %d, gun %d (%s), points %u, player x=%d y=%d angle=%d,"
           " zombies (x,y,health,flash,sink,kind):",
           game_state == GAME_OVER ? "GAME OVER" : "playing", round_num,
           round_state == ROUND_PLAYING ? "playing" : round_state == ROUND_BREAK ? "break" : "music", player_hp,
           ammo, gun_state,
           gun_name(gun_kind), (unsigned)points, player.x, player.y, player.angle);
    for (int i = 0; i < NUM_ZOMBIES; i++)
        printf(" (%d,%d,%d,%d,%d,%d)", zombie_pos[i].x, zombie_pos[i].y, zombie_hp[i], zombie_flash[i],
               zombie_sink[i], zombie_kind((uint8_t)i));
    printf("\n");
}

static void error_at(long *count, const char *what)
{
    if (++*count <= 5)
    {
        printf("  frame %d: %s\n", frame, what);
        describe_frame();
    }
}

/* ---- Sounds: the game's say() calls come here first (the #define say at the top) ---- */
#define MAX_SAID 8
static const Sound *said[MAX_SAID]; /* what the game said in its last wake, in order */
static int n_said;
static long jingle_at = -1;    /* ticks_seen when this break's music started */
static long jingle_ticks;      /* ...and its length in ticks */
static const Sound *last_tune; /* the music played last: round_tune, or boss_tune before a boss fight */
static long last_tune_ran;     /* ticks from the start of the music to the round it came before */

static long tune_ticks(const Sound *s) /* a sound's length in ticks */
{
    long n = 0;
    for (; s->ticks; s++)
        n += s->ticks;
    return n;
}
static int tune_steps(const Sound *s) /* ...and how many steps it has */
{
    int n = 0;
    while (s[n].ticks)
        n++;
    return n;
}

void host_say(const Sound *phrase)
{
    if (test_drawing)
        return; /* the test's own redraw (render() above): no sound of the game's */
    if (n_said < MAX_SAID)
        said[n_said++] = phrase;
    if (phrase == round_tune || phrase == boss_tune)
    {
        jingle_at = ticks_seen;
        jingle_ticks = tune_ticks(phrase);
        last_tune = phrase;
    }
    say(phrase);
}

static const char *sound_name(const Sound *s)
{
    if (s == gunshot)
        return "gunshot";
    if (s == gunshot_hit)
        return "gunshot_hit";
    if (s == click_sound)
        return "click_sound";
    if (s == reload_sound)
        return "reload_sound";
    if (s == hurt_sound)
        return "hurt_sound";
    if (s == game_over_sound)
        return "game_over_sound";
    if (s == round_tune)
        return "round_tune";
    if (s == boss_tune)
        return "boss_tune";
    if (s == huh)
        return "huh";
    if (s == buy_sound)
        return "buy_sound";
    if (s == uh_oh)
        return "uh_oh";
    if (s == zombie_growl)
        return "zombie_growl";
    return "another sound";
}

static int said_this_wake(const Sound *s)
{
    for (int k = 0; k < n_said; k++)
        if (said[k] == s)
            return 1;
    return 0;
}

/* ================================================================ */
/*  The test's own model of the game's rules                        */
/* ================================================================ */
/* Written from the spec, apart from the game: each wake it works out what the
   game must do (zombie steps, the gun, ammo, shots, sounds, rounds, bites,
   game over, restart) from what the game started the wake with, the fire
   button, the clock and where you ended up. Then every value must match. */

typedef struct
{
    Pos z[NUM_ZOMBIES];
    uint8_t hp[NUM_ZOMBIES], flash[NUM_ZOMBIES], sink[NUM_ZOMBIES];
    uint8_t slide[NUM_ZOMBIES]; /* getting round a wall, laid out as the game keeps it (zombie_slide): 0,
                                   heading for you; ALONG_X or ALONG_Y (| BACK: the - way), sliding along
                                   it; CROSSING | ALONG_X or ALONG_Y, past its end (model_zombie_step()) */
    uint8_t anim;
    long used; /* watchdog ticks turned into zombie steps (it counts on: no wrap-around) */
    uint8_t gun, gun_wakes, ammo; /* gun_wakes: in this gun state (idle and empty: with fire held) */
    uint8_t held; /* the buttons held in the wake before, as the game keeps them (held_before): SW_ACTION
                     fire, SWAP_HELD forward and back together; 0xFF after GAME OVER and the restart (held
                     from before: no press) */
    uint16_t round;
    uint8_t round_state;
    uint8_t game, hp_player, cooldown, hurt; /* hurt: wakes left of the red bars */
    uint8_t regen; /* the zombies' clock's seconds still to wait before health comes back */
    uint16_t points;
    uint8_t gun_kind;   /* the gun in hand: PISTOL, SMG, HARPOON, RIFLE or SHOTGUN */
    uint8_t back, back_up, back_ammo; /* the gun on your back (NO_GUN: none), whether it is upgraded, its rounds */
    uint8_t owned;      /* what has been bought: bit k - CELL_DOORS for CELL_DOORS .. SPARE_LIFE (PAP: the
                           gun in hand is upgraded; SPARE_LIFE: until it gets you back up; the rest for good) */
    uint8_t power;      /* the power-up, laid out as the game keeps it (pickup_at()): 0, 4 << i | a kind
                           lying in zombie i's place, or the kind taken (its boost) */
    uint8_t power_time; /* its seconds left: lying there, or of the boost */
} Model;

static Model m;
static const Sound *msaid[MAX_SAID]; /* what the model says the game must say this wake */
static int mn;
static struct
{
    int shot, hit, kill, click, reload_start, reload_done, bite, game_over, restart, round_start, round_end;
    int damage;           /* health the shot took (the harpoon's: from every zombie it hit, together) */
    int struck;           /* zombies the shot hit (hit: 1 if any; kill: how many it killed) */
    int auto_fire;        /* the shot came from fire held (the submachine gun), not a press */
    int buy_try, bought;  /* a press at a rack whose gun wasn't in hand, or at the crate; the gun it bought (0: none) */
    int crate, rolled;    /* the crate was paid for; what it gave: PISTOL (nothing) or a gun */
    int got;              /* a door or an upgrade bought: CELL_DOORS .. SPARE_LIFE (0: none) */
    int rolls, drop;      /* zombies that sank out with no power-up about (the clock rolled); the kind left */
    int boss_drop;        /* ...and it was the boss's (always one) */
    int growl;            /* a zombie you can't see growled: 1 behind you, 2 off the side of the screen */
    int pickup, expired;  /* the kind walked onto (0: none); the power-up's last second went */
    int saved;            /* the spare life got you back up */
    int second;           /* the zombies' clock went round (8 bits): a second */
    int healed;           /* ...and a point of health came back with it */
    int swapped;          /* forward and back: the gun in hand and the one on your back changed places */
} ev; /* what the last wake did (from the model, which the game matched) */
static long model_wakes;

static void msay(const Sound *s)
{
    if (mn < MAX_SAID)
        msaid[mn++] = s;
}

/* The map as the spec has it now: world_map[x][y], but a door that has been
   bought (the model's m.owned: the cell wing's four DOOR_WALL cells open
   together, the chapel's two DOOR_WALL + 1 cells together too) is open
   ground */
static int spec_cell(int x, int y)
{
    int t = world_map[x][y];
    if ((t == DOOR_WALL && (m.owned & 1)) || (t == DOOR_WALL + 1 && (m.owned & 2)))
        return 0;
    return t;
}

static int map_wall(long x, long y) /* the map, read by the test: x256 coordinates */
{
    if (x < 0 || y < 0 || x >= MAP_WIDTH * FIX || y >= MAP_HEIGTH * FIX)
        return 1;
    return spec_cell((int)(x / FIX), (int)(y / FIX)) != 0;
}

/* Do you (px, py: x256) stand in one of the 4 cells beside cell (x, y) (not
   across a corner) and face it: from the west +x (angle 0), from the north +y
   (64), from the east -x (128), from the south -y (192), give or take 45
   degrees? */
static int spec_beside(int px, int py, int angle, int x, int y)
{
    int cx = px / FIX, cy = py / FIX, to;
    if (cy == y && cx == x - 1)
        to = 0;
    else if (cx == x && cy == y - 1)
        to = 64;
    else if (cy == y && cx == x + 1)
        to = 128;
    else if (cx == x && cy == y + 1)
        to = 192;
    else
        return 0;
    int off = ((angle - to) % 256 + 256 + 128) % 256 - 128; /* -128 .. 127 */
    return abs(off) <= 32;
}

/* The racks, as the spec puts them: the rifle's at (RACK_X, RACK_Y) on the
   guardhouse's back wall, the shotgun's at (SHOTGUN_X, SHOTGUN_Y) on the
   boathouse's. You are at one when you stand in a cell beside it and face it
   (spec_beside(); each rack has just one open cell beside it:
   check_spec_numbers()). Returns the gun on that rack, whichever gun is in
   hand (RIFLE or SHOTGUN), or 0. */
static int spec_rack(int px, int py, int angle)
{
    if (spec_beside(px, py, angle, RACK_X, RACK_Y))
        return RIFLE;
    if (spec_beside(px, py, angle, SHOTGUN_X, SHOTGUN_Y))
        return SHOTGUN;
    return 0;
}
#define SHOTGUN_FACING 192 /* facing the shotgun's rack from its open cell, (18, 2): -y */

/* The crate, as the spec puts it: at (CRATE_X, CRATE_Y). You are at it when you
   stand in one of the 4 cells beside it and face it (spec_beside()). */
static int spec_crate(int px, int py, int angle) { return spec_beside(px, py, angle, CRATE_X, CRATE_Y); }

/* The doors and the upgrades, as the spec puts them: the cell wing's doors
   (DOOR_WALL, all four cells one offer), the chapel's (DOOR_WALL + 1, both
   cells one offer), and the machines: the fast-reload machine (RELOAD_WALL:
   faster reloads), the thick-skin machine (SKIN_WALL: full health 5, not 3),
   the upgrade machine (PAP_WALL: the gun in hand upgraded), on the watch
   tower in the rotunda (RUN_WALL: running faster), beside the fast-reload
   machine (RAPID_WALL: rapid fire) and at the end of the mess wing
   (LIFE_WALL: a spare life). You are at one when you
   stand in one of the 4 cells beside it (not across a corner) and face it,
   give or take 45 degrees, as at the crate. Returns what it sells
   (CELL_DOORS, LIGHT_DOOR, FAST_RELOAD, THICK_SKIN, PAP, RUN_FASTER,
   RAPID_FIRE or SPARE_LIFE) unless that is bought already (an open door is
   no wall: spec_cell(); the upgrade machine sells nothing while the gun in
   hand is upgraded; a spare life is for sale again once it is used), or 0. */
#define BOUGHT(kind) (1 << ((kind) - CELL_DOORS)) /* m.owned's bit for kind */
static int spec_wall(int px, int py, int angle)
{
    static const struct
    {
        int dx, dy, to;
    } side[4] = {{1, 0, 0}, {0, 1, 64}, {-1, 0, 128}, {0, -1, 192}};
    for (int k = 0; k < 4; k++)
    {
        int off = ((angle - side[k].to) % 256 + 256 + 128) % 256 - 128; /* -128 .. 127 */
        if (abs(off) > 32)
            continue;
        int t = spec_cell(px / FIX + side[k].dx, py / FIX + side[k].dy);
        int kind = t == DOOR_WALL       ? CELL_DOORS
                   : t == DOOR_WALL + 1 ? LIGHT_DOOR
                   : t == RELOAD_WALL   ? FAST_RELOAD
                   : t == SKIN_WALL     ? THICK_SKIN
                   : t == PAP_WALL      ? PAP
                   : t == RUN_WALL      ? RUN_FASTER
                   : t == RAPID_WALL    ? RAPID_FIRE
                   : t == LIFE_WALL     ? SPARE_LIFE
                                        : 0;
        if (kind && !(m.owned & BOUGHT(kind)))
            return kind;
    }
    return 0;
}

/* What a press with no zombie in the crosshair buys where you stand: CRATE at
   the crate; at a rack its gun, unless you carry it (in hand or on your
   back: on_back, NO_GUN for none); a door or an upgrade not bought yet; or 0
   (no open cell is beside two of these: check_spec_numbers()) */
static int spec_offer(int px, int py, int angle, int in_hand, int on_back)
{
    if (spec_crate(px, py, angle))
        return CRATE;
    int rack = spec_rack(px, py, angle);
    if (rack)
        return rack != in_hand && rack != on_back ? rack : 0;
    return spec_wall(px, py, angle);
}

/* What is for sale, as the spec has it (the numbers checked by
   check_spec_numbers()): what each costs, the health a gun's shot takes, the
   rounds its magazine holds; upgraded (up = 1), twice both */
static int spec_price(int kind)
{
    return kind == RIFLE         ? RIFLE_PRICE
           : kind == SHOTGUN     ? SHOTGUN_PRICE
           : kind == CRATE       ? CRATE_PRICE
           : kind == CELL_DOORS  ? 750
           : kind == LIGHT_DOOR  ? 1000
           : kind == FAST_RELOAD ? 1500
           : kind == THICK_SKIN  ? 2500
           : kind == PAP         ? 3000
           : kind == RUN_FASTER  ? 1500
           : kind == RAPID_FIRE  ? 2500
           : kind == SPARE_LIFE  ? 2000
                                 : 0;
}
static int spec_damage(int gun, int up)
{
    int d = gun == RIFLE ? RIFLE_DAMAGE : gun == SHOTGUN ? SHOTGUN_DAMAGE : gun == HARPOON ? 6 : 1;
    return up ? 2 * d : d;
}
static int spec_mag(int gun, int up)
{
    int n = gun == RIFLE ? RIFLE_MAG : gun == SHOTGUN ? SHOTGUN_MAG : gun == SMG ? 24 : gun == HARPOON ? 3 : MAG_SIZE;
    return up ? 2 * n : n;
}
#define UPGRADED (1 << (PAP - CELL_DOORS)) /* owned: the gun in hand is upgraded */

/* The gun on your back as the game keeps it (other_gun: the kind, | UPGRADED
   when it is upgraded, or NO_GUN), and whether it is upgraded */
static int game_back(void) { return other_gun == NO_GUN ? NO_GUN : other_gun & ~UPGRADED; }
static int game_back_up(void) { return other_gun != NO_GUN && (other_gun & UPGRADED); }

/* fire held in the wake before, as the game keeps it */
#define fire_held_before ((held_before & SW_ACTION) != 0)

/* The zombie kinds, as the spec has them: round r (1, 2, 3, ...) has
   (r - 1) % 5 + 1 zombies, but every 10th round (10, 20, ...) one: the boss
   (zombie 0), a boss fight. Else zombie i is a brute when it is zombie 0 and
   r is a multiple of 5 (5, 15, 25, ...); else a runner when it is the
   round's last zombie and r is 5 or more; else an ordinary zombie. A step:
   6 (x256 cells), a runner's 12, a brute's 4, the boss's 12 (as fast as a
   runner). Health: (r - 1) / 5 + 1, a brute's and the boss's three times
   that (but no more than 255). Looks: the zombie's picture in the kind's
   colors (sprites.c, checked by check_spec_numbers()). */
static int spec_count(int r)
{
    return r % 10 == 0 ? 1 : (r - 1) % 5 + 1;
}
static int spec_kind(int r, int i)
{
    if (r < 1 || i >= spec_count(r))
        return NORMAL; /* not in this round */
    if (i == 0 && r % 10 == 0)
        return BOSS;
    if (i == 0 && r % 5 == 0)
        return BRUTE;
    if (i == spec_count(r) - 1 && r >= 5)
        return RUNNER;
    return NORMAL;
}
static int spec_speed(int kind)
{
    return kind == RUNNER || kind == BOSS ? 12 : kind == BRUTE ? 4 : 6;
}
static int spec_health(int r, int i)
{
    if (r < 1 || i >= spec_count(r))
        return 0;
    int hp = (r - 1) / 5 + 1;
    if (spec_kind(r, i) == BRUTE || spec_kind(r, i) == BOSS)
        hp = hp * 3 > 255 ? 255 : hp * 3;
    return hp;
}
/* What the game keeps in kinds through round r (start_round()), as the spec
   has the kinds: zombie i's in bits 2i and 2i + 1 */
static uint16_t spec_kinds(int r)
{
    uint16_t k = 0;
    for (int i = 0; i < NUM_ZOMBIES; i++)
        k |= (uint16_t)(spec_kind(r, i) << 2 * i);
    return k;
}
static const Sprite *spec_look(int kind)
{
    return kind == RUNNER ? &runner_sprite : kind == BRUTE ? &brute_sprite : kind == BOSS ? &boss_sprite
                                                                                         : &zombie_sprite;
}
static const char *kind_name(int kind)
{
    return kind == RUNNER ? "runner" : kind == BRUTE ? "brute" : kind == BOSS ? "boss" : "zombie";
}

/* Power-ups, as the spec has them: a zombie that has sunk out of sight
   leaves one in its place when the watchdog clock as the game woke (its 8
   bits), % SPEC_ROLL, is 0, 1 or 2: full ammo, double points or one-shot
   kills (POWER_AMMO, POWER_DOUBLE, POWER_KILLS); none while one lies there or
   one taken still runs. The boss (every 10th round) always leaves one, the
   clock % 3 its kind, even while a boost runs: that boost ends there (the
   boss is the round's one zombie: nothing else lies there then). It lies
   there SPEC_PICKUP_SECONDS seconds (a second
   each time the zombies' 8-bit clock goes round: 256 ticks), and the round
   waits for it. Walking onto it (as close as a bite) takes it: a full
   magazine at once, or for SPEC_BOOST_SECONDS seconds every hit's points
   twice, or every hit a kill; either way no other comes for those seconds.
   It shows as the crate's picture in gold (pickup_sprite: its colors,
   check_spec_numbers()), SPEC_PICKUP_TEXELS texels tall: a quarter of a
   wall. The game keeps it in power: 4 << i | the kind while it lies in
   zombie i's place (SPEC_LYING << i), the kind alone once taken. */
#define SPEC_LYING 4 /* power: SPEC_LYING << i while a power-up lies in zombie i's place (so power >= SPEC_LYING) */
#define SPEC_ROLL 15
#define SPEC_PICKUP_SECONDS 15
#define SPEC_BOOST_SECONDS 30
#define SPEC_REGEN_SECONDS 2 /* after a bite, the clock goes round twice before health comes back */
#define SPEC_FULL_HP(owned) ((owned) & BOUGHT(THICK_SKIN) ? 5 : 3) /* full health: 5 with the thick skin */
#define SPEC_PICKUP_TEXELS 32
static int pickup_at(int i) /* does a power-up lie in zombie i's place? */
{
    return i < NUM_ZOMBIES && (power >> i & SPEC_LYING);
}

/* World sprite i as the spec draws it now: a power-up lying in a zombie's
   place, a zombie in its kind's colors (this round's, spec_kind()), a prop as
   props[] has it; and how many texels tall (a zombie: 36, wall-tall) */
static const Sprite *spec_world_look(uint8_t i)
{
    if (pickup_at(i))
        return &pickup_sprite;
    return i < NUM_ZOMBIES ? spec_look(spec_kind(round_num, i)) : PROP(i).spr;
}
static uint8_t spec_texels(uint8_t i)
{
    return pickup_at(i) ? SPEC_PICKUP_TEXELS : i < NUM_ZOMBIES ? 36 : PROP(i).texels;
}

static int model_in_range(int i, int px, int py)
{
    return abs(px - m.z[i].x) < BITE_RANGE && abs(py - m.z[i].y) < BITE_RANGE;
}

/* Living zombie i's step, v at most (its kind's speed), with you at (px, py), as the spec has it: in x,
   then in y, each only if the cell ZOMBIE_RADIUS past it is open ground. It heads for you, unless it is
   getting round a wall (m.slide[i]): then on the axis it slides along it steps v the + way, -v with
   BACK, or not at all once CROSSING, and toward you on the other axis. After the step:
     - heading for you, it stays so if it moved at all; stuck, it slides along x if its way in y was
       blocked, else along y, the + way;
     - sliding or crossing, a step toward you across the wall makes it cross (still);
     - else crossing, or level with you across the wall (no step to take there): it heads for you;
     - else (sliding), blocked along the wall: back the other way. */
static void model_zombie_step(int i, int v, int px, int py)
{
    int st = m.slide[i], along = st & (ALONG_X | ALONG_Y); /* along: the axis it slides on (0: none) */
    int d[2] = {px - m.z[i].x, py - m.z[i].y}, s[2], moved = 0; /* moved: bit 0 x, bit 1 y */
    for (int k = 0; k < 2; k++)
        s[k] = d[k] > v ? v : d[k] < -v ? -v : d[k]; /* toward you */
    int across = along == ALONG_X ? s[1] : s[0]; /* toward you across the wall */
    if (along)
        s[along == ALONG_X ? 0 : 1] = (st & CROSSING) ? 0 : (st & BACK) ? -v : v;
    for (int k = 0; k < 2; k++)
    {
        int ahead = s[k] + (s[k] > 0 ? ZOMBIE_RADIUS : -ZOMBIE_RADIUS);
        if (s[k] && !map_wall(m.z[i].x + (k ? 0 : ahead), m.z[i].y + (k ? ahead : 0)))
        {
            if (k)
                m.z[i].y += s[k];
            else
                m.z[i].x += s[k];
            moved |= 1 << k;
        }
    }
    if (!along) /* (moved's bits are ALONG_X and ALONG_Y: along is one, 3 - along the other) */
        st = moved ? 0 : s[1] ? ALONG_X : ALONG_Y;
    else if (moved & (3 - along))
        st = CROSSING | along;
    else if ((st & CROSSING) || !across)
        st = 0;
    else if (!(moved & along))
        st ^= BACK;
    m.slide[i] = (uint8_t)st;
}

/* The growl, as the spec has it: when the game draws the 3D view (not the
   map) with nothing talking, a living zombie less than SPEC_GROWL_RANGE (2
   cells) from you in x and in y that you can't see growls (zombie_growl):
   behind you (less than 1/8 cell ahead as you face: the camera can't show it)
   or the middle of it off the side of the screen, where the walls' rays would
   put it. A wall in between doesn't count, nor does the boss's darkness (and
   so close, a zombie is never too small to show). One growl a wake at most,
   after every other sound of it (it draws last): with one said, none. */
#define SPEC_GROWL_RANGE (2 * 256)
static int spec_unseen(int zx, int zy, int px, int py) /* 0: in sight; 1: behind you; 2: off the side */
{
    int32_t rx = zx - px, ry = zy - py;
    int32_t f = (rx * player.dir_x + ry * player.dir_y) >> 8; /* ahead, x256 cells */
    int32_t s = (rx * player.dir_y - ry * player.dir_x) >> 8; /* to the side */
    if (f < 32)
        return 1;
    int32_t cx = 64 + (16384L * s) / ((int32_t)PLANE_LEN * f); /* its middle's screen x */
    return cx < 0 || cx >= SCR_W ? 2 : 0;
}
static void model_growl(int px, int py, int talking)
{
    if (!game_drew || talking || mn)
        return;
    for (int i = 0; i < NUM_ZOMBIES; i++)
        if (m.hp[i] && abs(m.z[i].x - px) < SPEC_GROWL_RANGE && abs(m.z[i].y - py) < SPEC_GROWL_RANGE &&
            (ev.growl = spec_unseen(m.z[i].x, m.z[i].y, px, py)) != 0)
        {
            msay(zombie_growl);
            return;
        }
}

/* Wakes left of the game's red bars: they are its bite cooldown's first HURT_WAKES wakes */
static int hurt_left(void)
{
    return bite_cooldown > BITE_COOLDOWN - HURT_WAKES ? bite_cooldown - (BITE_COOLDOWN - HURT_WAKES) : 0;
}

static void model_from_game(void)
{
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        m.z[i] = zombie_pos[i];
        m.hp[i] = zombie_hp[i];
        m.flash[i] = zombie_flash[i];
        m.sink[i] = zombie_sink[i];
        m.slide[i] = zombie_slide[i];
    }
    m.anim = anim;
    m.used = ticks_total - (uint8_t)(wdt_ticks - clock_used);
    m.gun = gun_state;
    m.held = held_before;
    m.ammo = ammo;
    m.round = round_num;
    m.round_state = round_state;
    m.game = game_state;
    m.hp_player = player_hp;
    m.cooldown = bite_cooldown;
    m.hurt = (uint8_t)hurt_left();
    m.regen = regen_wait;
    m.points = points;
    m.gun_kind = gun_kind;
    m.back = (uint8_t)game_back();
    m.back_up = (uint8_t)game_back_up();
    m.back_ammo = other_ammo;
    m.owned = owned;
    m.power = power;
    m.power_time = power_time;
    /* m.gun_wakes stays the model's own: the game keeps it inside update_gun() */
}

/* The zombies' spawn cells, as the spec has them: the parade ground (where
   round 1 at power-on starts: the clock reads 0 then), the rotunda, below the
   yard's fence, the boat slip, the lighthouse point, the mess wing's far end,
   the quay below the boathouse */
#define SPEC_SPAWNS 7
static const int spec_spawn[SPEC_SPAWNS][2] = {{8, 4}, {13, 16}, {8, 23}, {17, 9}, {18, 21}, {10, 28}, {22, 4}};

/* Is spawn cell k near you (px, py: x256)? Within 2 cells in x and in y */
static int spawn_near(int k, int px, int py)
{
    return abs(spec_spawn[k][0] - px / FIX) <= 2 && abs(spec_spawn[k][1] - py / FIX) <= 2;
}

/* Which spawn cell's middle is p (-1: none) */
static int spawn_at(Pos p)
{
    for (int k = 0; k < SPEC_SPAWNS; k++)
        if (p.x == spec_spawn[k][0] * FIX + FIX / 2 && p.y == spec_spawn[k][1] * FIX + FIX / 2)
            return k;
    return -1;
}

/* Where a new round's zombies start (the spec): zombie 0 first, each in the
   middle of a spawn cell. The watchdog clock (8 bits, as the game woke)
   written in base 7 gives each zombie a digit, lowest first; from the cell
   that digit names, on through the list (and round from its end to its
   start) to the first cell no zombie of this round took that is not near you
   (spawn_near()). Every zombie gets one, those not in the round too (out of
   play: hp 0). */
static void model_spawn(int count, int dice, int px, int py)
{
    int taken = 0;
    for (int i = 0; i < count; i++)
    {
        int k = dice % SPEC_SPAWNS;
        dice /= SPEC_SPAWNS;
        for (int tries = 0; tries < SPEC_SPAWNS && ((taken >> k & 1) || spawn_near(k, px, py)); tries++)
            k = (k + 1) % SPEC_SPAWNS;
        taken |= 1 << k;
        m.z[i].x = (int16_t)(spec_spawn[k][0] * FIX + FIX / 2);
        m.z[i].y = (int16_t)(spec_spawn[k][1] * FIX + FIX / 2);
    }
}

/* The next round: dice = the clock as the game woke, (px, py) where you are */
static void model_start_round(int dice, int px, int py)
{
    m.round++;
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        m.hp[i] = (uint8_t)spec_health(m.round, i);
        m.flash[i] = m.sink[i] = m.slide[i] = 0;
    }
    model_spawn(NUM_ZOMBIES, dice, px, py);
    m.round_state = ROUND_PLAYING;
    ev.round_start = 1;
}

/* One wake. (px, py), angle = where you are after it (update_player() runs first). pressed: fire held,
   swap: forward and back held together. aim: the zombie aim_oracle() found under the crosshair in the
   frame on screen, aim_all: every zombie it found there. */
static void model_wake(int px, int py, int angle, int pressed, int swap, long ticks, int talking, uint8_t aim,
                       uint8_t aim_all)
{
    memset(&ev, 0, sizeof ev);
    mn = 0;
    if (m.game == GAME_OVER)
    { /* fire must be let go, then pressed */
        int held = pressed ? SW_ACTION : 0, now = held & ~m.held;
        m.held = (uint8_t)held;
        if (now)
        {
            m.hp_player = MAX_HP;
            m.ammo = MAG_SIZE;
            m.points = RESTART_POINTS; /* the game's setting: how many to start again with */
            m.gun_kind = PISTOL;
            m.back = NO_GUN; /* the pistol alone */
            m.owned = 0; /* the doors locked again, no upgrades */
            m.power = m.power_time = 0; /* no power-up, nor a boost */
            m.cooldown = m.hurt = m.regen = 0;
            m.gun = GUN_IDLE;
            m.held = 0xFF; /* the restarting press is held from before: no shot */
            m.used = ticks; /* the zombies' clock restarts from now */
            m.round = 0;
            m.game = GAME_PLAYING;
            model_start_round((uint8_t)ticks, START_X, START_Y); /* (you are back at the start) */
            ev.restart = 1;
            ev.round_start = 0;
            model_growl(px, py, talking); /* (the restart draws the 3D view whole) */
        }
        return;
    }

    /* zombies: one chase step per ZOMBIE_TICKS ticks; the flash and sinking per wake. A second
       of the power-up's goes each time the zombies' clock (8 bits) goes round */
    int steps = 0, second = 0;
    while (ticks - m.used >= ZOMBIE_TICKS)
    {
        m.used += ZOMBIE_TICKS;
        second |= (uint8_t)m.used < ZOMBIE_TICKS;
        steps++;
        m.anim = (uint8_t)((m.anim + 1) % (2 * FLIP_STEPS));
    }
    if (second && m.power_time && !--m.power_time)
    { /* its last second: gone, lying there or taken */
        m.power = 0;
        ev.expired = 1;
    }
    ev.second = second;
    if (second)
    { /* health comes back: a point each time the clock goes round, once it has gone round
         SPEC_REGEN_SECONDS times since the last bite, up to full */
        if (m.regen)
            m.regen--;
        else if (m.hp_player < SPEC_FULL_HP(m.owned))
        {
            m.hp_player++;
            ev.healed = 1;
        }
    }
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        if (m.flash[i])
            m.flash[i]--;
        if (m.sink[i])
        {
            int boss = m.round % 10 == 0; /* the boss: always one, a boost running or not */
            if (!--m.sink[i] && (!m.power || boss))
            { /* sunk out of sight, no power-up about (the boss: a boost or not): the clock as the game
                 woke rolls */
                int roll = (uint8_t)ticks % (boss ? 3 : SPEC_ROLL);
                ev.rolls++;
                if (roll < 3)
                { /* 0, 1, 2: full ammo, double points, one-shot kills, in its place */
                    m.power = (uint8_t)(SPEC_LYING << i | (POWER_AMMO + roll));
                    m.power_time = SPEC_PICKUP_SECONDS;
                    ev.drop = POWER_AMMO + roll;
                    ev.boss_drop = boss;
                }
            }
            continue;
        }
        if (!m.hp[i])
        {
            if ((m.power >> i & SPEC_LYING) && model_in_range(i, px, py))
            { /* you walked onto its power-up: the boost's seconds start (ammo: a full magazine now) */
                m.power &= SPEC_LYING - 1;
                m.power_time = SPEC_BOOST_SECONDS;
                if (m.power == POWER_AMMO)
                { /* both guns' magazines */
                    m.ammo = (uint8_t)spec_mag(m.gun_kind, (m.owned & UPGRADED) != 0);
                    if (m.back != NO_GUN)
                        m.back_ammo = (uint8_t)spec_mag(m.back, m.back_up);
                }
                msay(buy_sound);
                talking = 1;
                ev.pickup = m.power;
            }
            continue;
        }
        int v = spec_speed(spec_kind(m.round, i)); /* this round's kind's step */
        for (int s = 0; s < steps && !model_in_range(i, px, py); s++)
            model_zombie_step(i, v, px, py);
    }

    /* the gun: one shot per press; empty: click, hold to reload. A press of forward and back together,
       with a gun on your back and the gun at rest or reloading: the two guns change places, each with
       its rounds and its upgrade (a reload stops; even during the round music), and nothing else */
    int held = (pressed ? SW_ACTION : 0) | (swap ? SWAP_HELD : 0), now = held & ~m.held;
    int clicked = (now & SW_ACTION) != 0;
    m.held = (uint8_t)held;
    int next = m.gun;
    if ((now & SWAP_HELD) && m.back != NO_GUN && (m.gun == GUN_IDLE || m.gun == GUN_RELOAD))
    {
        int k = m.gun_kind, a = m.ammo, up = (m.owned & UPGRADED) != 0;
        m.gun_kind = m.back;
        m.ammo = m.back_ammo;
        m.owned = (uint8_t)(m.back_up ? m.owned | UPGRADED : m.owned & ~UPGRADED);
        m.back = (uint8_t)k;
        m.back_ammo = (uint8_t)a;
        m.back_up = (uint8_t)up;
        m.gun = GUN_IDLE;
        m.gun_wakes = 0;
        if (m.round_state != ROUND_MUSIC)
        { /* (not during the round music: any sound would end it) */
            msay(reload_sound);
            talking = 1;
        }
        ev.swapped = 1;
        goto gun_done;
    }
    switch (m.gun)
    {
    case GUN_IDLE:
        if (m.round_state != ROUND_PLAYING)
            break; /* no shooting (or buying) during the round music */
        int offer = spec_offer(px, py, angle, m.gun_kind, m.back);
        if (clicked && offer && aim == NO_ZOMBIE)
        { /* a press at a rack whose gun isn't in hand, or at the crate, nothing in the crosshair: never a shot */
            ev.buy_try = 1;
            if (m.points >= spec_price(offer))
            {
                m.points -= spec_price(offer);
                int gun = offer;
                if (offer == CRATE)
                { /* the watchdog clock (8 bits) as it woke picks: nothing, the submachine gun, the
                     harpoon gun, the rifle or the shotgun */
                    gun = (uint8_t)ticks % 5;
                    ev.crate = 1;
                    ev.rolled = gun;
                }
                if (gun == PISTOL)
                    msay(uh_oh); /* an empty crate: the points are gone, the gun stays */
                else if (gun >= CELL_DOORS)
                { /* a door opens, or an upgrade: for good, until the game ends; the upgraded gun:
                     the one in hand, with a full magazine of twice its rounds */
                    m.owned |= (uint8_t)(1 << (gun - CELL_DOORS));
                    if (gun == PAP)
                        m.ammo = (uint8_t)spec_mag(m.gun_kind, 1);
                    msay(buy_sound);
                    ev.got = gun;
                }
                else
                { /* in hand, with a full magazine. Not the gun in hand: the one on your back (the
                     crate's roll) changes places with it, keeping its upgrade; another gun is not
                     upgraded, and the one in hand goes on your back if nothing is there (or else it is
                     gone). The same gun from the crate stays as it was */
                    if (gun != m.gun_kind)
                    {
                        int k = m.gun_kind, a = m.ammo, up = (m.owned & UPGRADED) != 0;
                        if (gun == m.back)
                            m.owned = (uint8_t)(m.back_up ? m.owned | UPGRADED : m.owned & ~UPGRADED);
                        else
                            m.owned &= (uint8_t)~UPGRADED;
                        if (gun == m.back || m.back == NO_GUN)
                        {
                            m.back = (uint8_t)k;
                            m.back_ammo = (uint8_t)a;
                            m.back_up = (uint8_t)up;
                        }
                    }
                    m.gun_kind = (uint8_t)gun;
                    m.ammo = (uint8_t)spec_mag(gun, (m.owned & UPGRADED) != 0);
                    msay(buy_sound);
                    ev.bought = gun;
                }
            }
            else
                msay(huh);
            talking = 1;
            break;
        }
        if (m.ammo == 0)
        {
            if (clicked)
            {
                msay(click_sound);
                talking = 1;
                ev.click = 1;
            }
            m.gun_wakes = pressed ? m.gun_wakes + 1 : 0; /* wakes held */
            if (m.gun_wakes >= HOLD_TO_RELOAD)
                next = GUN_RELOAD;
        }
        else if (clicked || (pressed && m.gun_kind == SMG))
        { /* the submachine gun: fire held fires again once the gun is at rest */
            next = GUN_FLASH;
            ev.auto_fire = !clicked;
        }
        break;
    case GUN_FLASH: /* 3 wakes; with rapid fire half as long, rounded down: 1 */
        if (++m.gun_wakes >= ((m.owned & BOUGHT(RAPID_FIRE)) ? 1 : FLASH_WAKES))
            next = GUN_RECOIL;
        break;
    case GUN_RECOIL: /* 5 wakes, with rapid fire 2; the submachine gun's kick: 1 wake (halved: still 1) */
        if (++m.gun_wakes >= (m.gun_kind == SMG ? 1 : (m.owned & BOUGHT(RAPID_FIRE)) ? 2 : RECOIL_WAKES))
            next = GUN_IDLE;
        break;
    case GUN_RELOAD: /* 30 wakes, 15 with the fast reload (rapid fire: no faster) */
        if (++m.gun_wakes >= ((m.owned & BOUGHT(FAST_RELOAD)) ? 15 : RELOAD_WAKES))
        {
            next = GUN_IDLE;
            m.ammo = (uint8_t)spec_mag(m.gun_kind, (m.owned & UPGRADED) != 0);
            if (m.round_state != ROUND_MUSIC)
            { /* (a reload begun as the last zombie sank can end during the round music: silent then) */
                msay(reload_sound);
                talking = 1;
            }
            ev.reload_done = 1;
        }
        break;
    }
    if (next != m.gun)
    {
        m.gun = (uint8_t)next;
        m.gun_wakes = 0;
        ev.reload_start = next == GUN_RELOAD;
        if (next == GUN_FLASH)
        { /* a shot: the zombie the frame on screen showed under the crosshair; the harpoon's goes
             through every zombie it showed there. Each one hit: 10 points, 50 more for the kill;
             one-shot kills: every hit a kill; double points: each hit's points twice */
            int hit = spec_damage(m.gun_kind, (m.owned & UPGRADED) != 0);
            int targets = m.gun_kind == HARPOON ? aim_all : aim != NO_ZOMBIE ? 1 << aim : 0;
            if (m.power == POWER_KILLS)
                hit = 255; /* (more than any zombie's health) */
            m.ammo--;
            ev.shot = 1;
            for (int z = 0; z < NUM_ZOMBIES; z++)
            {
                if (!(targets >> z & 1) || m.hp[z] == 0)
                    continue;
                int took = m.hp[z] < hit ? m.hp[z] : hit;
                long earned = POINTS_HIT;
                m.hp[z] = (uint8_t)(m.hp[z] - took);
                ev.damage += took;
                ev.struck++;
                if (m.hp[z] == 0)
                {
                    m.sink[z] = SINK_WAKES;
                    m.flash[z] = 0;
                    ev.kill++;
                    earned += POINTS_KILL;
                }
                else
                    m.flash[z] = 2;
                if (m.power == POWER_DOUBLE)
                    earned *= 2;
                m.points = (uint16_t)(m.points + earned > 65535 ? 65535 : m.points + earned);
            }
            ev.hit = ev.struck > 0;
            msay(ev.hit ? gunshot_hit : gunshot);
            talking = 1;
        }
    }
gun_done:

    /* rounds: over once every zombie is dead AND done sinking, and no power-up lies there (a boost
       taken runs on into the next round); the music once all is quiet; when it ends, the next round */
    if (m.round_state == ROUND_PLAYING)
    {
        int left = 0, sinking = 0;
        for (int i = 0; i < NUM_ZOMBIES; i++)
        {
            left += m.hp[i] > 0;
            sinking |= m.sink[i] > 0;
        }
        if (!left && !sinking && m.power < SPEC_LYING)
        {
            m.round_state = ROUND_BREAK;
            ev.round_end = 1;
        }
    }
    else if (m.round_state == ROUND_BREAK)
    {
        if (!talking)
        { /* the music: the boss's before a boss fight (the next round a multiple of 10) */
            msay((m.round + 1) % 10 == 0 ? boss_tune : round_tune);
            talking = 1;
            m.round_state = ROUND_MUSIC;
        }
    }
    else if (!talking)
        model_start_round((uint8_t)ticks, px, py);

    /* your health: a bite, then BITE_COOLDOWN wakes before the next; red bars for HURT_WAKES; no
       health back until the clock has gone round SPEC_REGEN_SECONDS times. The last of it gone: the
       spare life, if bought, gets you back up with full health (and is for sale again); if not, game
       over */
    if (m.cooldown)
        m.cooldown--;
    if (m.hurt)
        m.hurt--;
    if (m.cooldown == 0)
        for (int i = 0; i < NUM_ZOMBIES; i++)
            if (m.hp[i] && model_in_range(i, px, py))
            {
                m.hp_player--;
                m.cooldown = BITE_COOLDOWN;
                m.hurt = HURT_WAKES;
                m.regen = SPEC_REGEN_SECONDS;
                msay(hurt_sound);
                ev.bite = 1;
                if (m.hp_player == 0 && (m.owned & BOUGHT(SPARE_LIFE)))
                {
                    m.owned &= (uint8_t)~BOUGHT(SPARE_LIFE);
                    m.hp_player = (uint8_t)SPEC_FULL_HP(m.owned);
                    msay(buy_sound);
                    ev.saved = 1;
                }
                else if (m.hp_player == 0)
                {
                    m.game = GAME_OVER;
                    m.held = 0xFF; /* fire held from before: it must be let go before a press restarts */
                    msay(game_over_sound);
                    ev.game_over = 1;
                }
                break;
            }

    /* last, as the game draws its frame: a zombie close by that you can't see growls */
    model_growl(px, py, talking);
}

static void model_compare(void)
{
    char diff[600];
    int n = 0;
    diff[0] = 0;
#define DIFF(...)                                                                                  \
    do                                                                                             \
    {                                                                                              \
        if (n < (int)sizeof diff - 1)                                                              \
            n += snprintf(diff + n, sizeof diff - n, __VA_ARGS__);                                 \
    } while (0)
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        if (zombie_pos[i].x != m.z[i].x || zombie_pos[i].y != m.z[i].y)
            DIFF(" zombie %d at (%d,%d), model (%d,%d);", i, zombie_pos[i].x, zombie_pos[i].y, m.z[i].x,
                 m.z[i].y);
        if (zombie_hp[i] != m.hp[i])
            DIFF(" zombie %d health %d, model %d;", i, zombie_hp[i], m.hp[i]);
        if (zombie_flash[i] != m.flash[i])
            DIFF(" zombie %d flash %d, model %d;", i, zombie_flash[i], m.flash[i]);
        if (zombie_sink[i] != m.sink[i])
            DIFF(" zombie %d sink %d, model %d;", i, zombie_sink[i], m.sink[i]);
        if (zombie_slide[i] != m.slide[i])
            DIFF(" zombie %d slide %d, model %d;", i, zombie_slide[i], m.slide[i]);
        if ((m.hp[i] || m.sink[i]) && zombie_kind((uint8_t)i) != spec_kind(m.round, i))
            DIFF(" zombie %d is a %s, model a %s;", i, kind_name(zombie_kind((uint8_t)i)),
                 kind_name(spec_kind(m.round, i)));
    }
    if (anim != m.anim)
        DIFF(" anim %d, model %d;", anim, m.anim);
    if (clock_used != (uint8_t)m.used)
        DIFF(" zombie clock %d, model %d;", clock_used, (uint8_t)m.used);
    if (gun_state != m.gun)
        DIFF(" gun %d, model %d;", gun_state, m.gun);
    if (held_before != m.held)
        DIFF(" held_before %#x, model %#x;", held_before, m.held);
    if (ammo != m.ammo)
        DIFF(" ammo %d, model %d;", ammo, m.ammo);
    if (round_num != m.round || round_state != m.round_state)
        DIFF(" round %d/%d, model %d/%d;", round_num, round_state, m.round, m.round_state);
    if (game_state != m.game || player_hp != m.hp_player || bite_cooldown != m.cooldown ||
        hurt_left() != m.hurt || regen_wait != m.regen)
        DIFF(" game/HP/cooldown/bars/regen %d/%d/%d/%d/%d, model %d/%d/%d/%d/%d;", game_state, player_hp,
             bite_cooldown, hurt_left(), regen_wait, m.game, m.hp_player, m.cooldown, m.hurt, m.regen);
    if (points != m.points || gun_kind != m.gun_kind || owned != m.owned)
        DIFF(" points/gun/owned %u/%s/%d, model %u/%s/%d;", (unsigned)points, gun_name(gun_kind), owned,
             (unsigned)m.points, gun_name(m.gun_kind), m.owned);
    if (game_back() != m.back ||
        (m.back != NO_GUN && (game_back_up() != m.back_up || other_ammo != m.back_ammo)))
        DIFF(" on your back %s%s with %d rounds, model %s%s with %d;",
             game_back() == NO_GUN ? "nothing" : gun_name(game_back()), game_back_up() ? " (upgraded)" : "",
             other_ammo, m.back == NO_GUN ? "nothing" : gun_name(m.back), m.back_up ? " (upgraded)" : "",
             m.back_ammo);
    if (power != m.power || power_time != m.power_time)
        DIFF(" power/seconds %#x/%d, model %#x/%d;", power, power_time, m.power, m.power_time);
    int same = n_said == mn;
    for (int k = 0; same && k < mn; k++)
        same = said[k] == msaid[k];
    if (!same)
    {
        DIFF(" sounds:");
        for (int k = 0; k < n_said; k++)
            DIFF(" %s", sound_name(said[k]));
        DIFF(" (model:");
        for (int k = 0; k < mn; k++)
            DIFF(" %s", sound_name(msaid[k]));
        DIFF(");");
    }
#undef DIFF
    if (n)
    {
        char msg[700];
        snprintf(msg, sizeof msg, "the game differs from the test's model of it:%s", diff);
        error_at(&model_errors, msg);
        model_from_game(); /* carry on from the game's state */
    }
}

/* ================================================================ */
/*  Pictures: what the screen must show                             */
/* ================================================================ */

/* Text the way drawString5x7() draws it: 5x8 per letter (fg or bg), 6 px apart;
   the gap column between letters is left alone. mask (may be NULL) marks the
   pixels drawn. Worked out from the font table itself, not from draw.c. */
static void text_into(uint16_t img[SCR_H][SCR_W], uint8_t mask[SCR_H][SCR_W], const char *t, int x0,
                      int y0, uint16_t fg, uint16_t bg)
{
    for (int k = 0; t[k]; k++)
    {
        const uint8_t *glyph = font_5x7[(uint8_t)(t[k] - 0x20)];
        for (int col = 0; col < 5; col++)
            for (int row = 0; row < 8; row++)
            {
                int x = x0 + k * 6 + col, y = y0 + row;
                if (x < 0 || x >= SCR_W || y < 0 || y >= SCR_H)
                    continue;
                img[y][x] = ((glyph[col] >> row) & 1) ? fg : bg;
                if (mask)
                    mask[y][x] = 1;
            }
    }
}

/* The status bar, rows BAR_Y..159, as it must look. The layout, written out
   here on its own: a light line on row BAR_Y; the panel under it, with ROUND,
   HEALTH and AMMO in the 5x7 font on row BAR_Y + 2, each centered over its box;
   three boxes 40 px wide at x 2, 44 and 86, rows BAR_Y + 10 to 159: top row and
   left column dark (shadow), the rest of the bottom row and right column light, inside them
   the number, centered, the font drawn twice as big (10 x 14 px, 2 px apart),
   red for health 1 and for ammo 0, white otherwise.
   The HUD, rows 0..HUD_H - 1: the panel, a light line on its last row; on
   row 1 "PTS" and the points in yellow at x 2, room for 5 digits (spaces
   after fewer), and five symbols 6 px apart from x 97 (the last one ends at
   x 125), drawn like letters (hud_icons), one for each upgrade bought from a
   machine: a lightning bolt fast reload, a shield the thick skin, a boot
   running, a muzzle flash rapid fire, a heart the spare life. Owned, a
   symbol is in its machine's glow color (the fourth color of that wall type,
   wall_palettes[t - 1][3]); not, in the boxes' dark edge color. The gun
   upgrade has none. */
static uint16_t bar_img[SCR_H][SCR_W];

static void big_text_into(uint16_t img[SCR_H][SCR_W], const char *t, int x0, int y0, uint16_t fg,
                          uint16_t bg)
{
    for (int k = 0; t[k]; k++)
    {
        const uint8_t *glyph = font_5x7[(uint8_t)(t[k] - 0x20)];
        for (int col = 0; col < 5; col++)
            for (int row = 0; row < 7; row++)
                for (int d = 0; d < 4; d++)
                    img[y0 + row * 2 + d / 2][x0 + k * 12 + col * 2 + d % 2] =
                        ((glyph[col] >> row) & 1) ? fg : bg;
    }
}

/* What the label row (rows BAR_Y + 2 .. BAR_Y + 9) must say: NULL for ROUND,
   HEALTH and AMMO over their boxes. Where something is for sale
   (spec_offer()), its price instead, centered: in yellow with the points for
   it, in red with fewer (the HUD shows the points you have):
     the rifle's rack       FIRE: BUY RIFLE 500     BUY RIFLE 500
     the shotgun's          FIRE:BUY SHOTGUN 2500   BUY SHOTGUN 2500
     the cell wing's doors  FIRE: OPEN DOORS 750    OPEN DOORS 750
     the chapel's doors     FIRE: OPEN DOOR 1000    OPEN DOOR 1000
     the fast-reload one    FIRE:FAST RELOAD 1500   FAST RELOAD 1500
     the thick-skin one     FIRE: THICK SKIN 2500   THICK SKIN 2500
     the upgrade machine    FIRE:UPGRADE GUN 3000   UPGRADE GUN 3000
     the running machine    FIRE: RUN FASTER 1500   RUN FASTER 1500
     the rapid-fire one     FIRE: RAPID FIRE 2500   RAPID FIRE 2500
     the spare-life one     FIRE: SPARE LIFE 2000   SPARE LIFE 2000
     the crate              FIRE: RANDOM GUN 950    RANDOM GUN 950
   (21 letters at most: all the row holds). With nothing for sale, a boost that
   is running (power: double points or one-shot kills) and its seconds left,
   in yellow: "DOUBLE POINTS n", "ONE-SHOT KILLS n". */
static const char *rack_prompt(char *t, size_t size, uint16_t *color)
{
    static const char *const say[NUM_OFFERS][2] = {
        [RIFLE] = {"FIRE: BUY RIFLE 500", "BUY RIFLE 500"},
        [SHOTGUN] = {"FIRE:BUY SHOTGUN 2500", "BUY SHOTGUN 2500"},
        [CELL_DOORS] = {"FIRE: OPEN DOORS 750", "OPEN DOORS 750"},
        [LIGHT_DOOR] = {"FIRE: OPEN DOOR 1000", "OPEN DOOR 1000"},
        [FAST_RELOAD] = {"FIRE:FAST RELOAD 1500", "FAST RELOAD 1500"},
        [THICK_SKIN] = {"FIRE: THICK SKIN 2500", "THICK SKIN 2500"},
        [PAP] = {"FIRE:UPGRADE GUN 3000", "UPGRADE GUN 3000"},
        [RUN_FASTER] = {"FIRE: RUN FASTER 1500", "RUN FASTER 1500"},
        [RAPID_FIRE] = {"FIRE: RAPID FIRE 2500", "RAPID FIRE 2500"},
        [SPARE_LIFE] = {"FIRE: SPARE LIFE 2000", "SPARE LIFE 2000"},
        [CRATE] = {"FIRE: RANDOM GUN 950", "RANDOM GUN 950"},
    };
    _Static_assert(NUM_OFFERS == 14 && CRATE == 13 && PAP == 9 && SPARE_LIFE == 12,
                   "say[] knows everything for sale");
    int offer = spec_offer(player.x, player.y, player.angle, gun_kind, game_back());
    if (!offer && (power == POWER_DOUBLE || power == POWER_KILLS))
    {
        *color = COLOR_YELLOW;
        snprintf(t, size, power == POWER_DOUBLE ? "DOUBLE POINTS %u" : "ONE-SHOT KILLS %u", (unsigned)power_time);
        return t;
    }
    if (!offer)
        return NULL;
    int rich = points >= spec_price(offer);
    *color = rich ? COLOR_YELLOW : COLOR_RED;
    snprintf(t, size, "%s", say[offer][!rich]);
    return t;
}

/* The label row as rack_prompt() says it, into img (rows BAR_Y + 2 .. BAR_Y + 9) */
static void label_row_into(uint16_t img[SCR_H][SCR_W], const char *prompt, uint16_t color)
{
    static const char *const labels[3] = {"ROUND", "HEALTH", "AMMO"};
    for (int y = BAR_Y + 2; y < BAR_Y + 10; y++)
        for (int x = 0; x < SCR_W; x++)
            img[y][x] = PANEL_COLOR;
    if (prompt)
        text_into(img, NULL, prompt, (SCR_W - ((int)strlen(prompt) * 6 - 1)) / 2, BAR_Y + 2, color,
                  PANEL_COLOR);
    else
        for (int b = 0; b < 3; b++)
        {
            int len = (int)strlen(labels[b]);
            text_into(img, NULL, labels[b], 2 + b * 42 + (40 - (len * 6 - 1)) / 2, BAR_Y + 2, LABEL_COLOR,
                      PANEL_COLOR);
        }
}

/* The HUD's upgrades, in the order their symbols stand: what each is for
   sale as (owned's bit: 1 << (kind - CELL_DOORS)), and its machine's wall
   type */
static const struct
{
    int kind, wall;
} hud_perks[5] = {{FAST_RELOAD, RELOAD_WALL},
                  {THICK_SKIN, SKIN_WALL},
                  {RUN_FASTER, RUN_WALL},
                  {RAPID_FIRE, RAPID_WALL},
                  {SPARE_LIFE, LIFE_WALL}};
/* ...and their symbols as the spec draws them, 5 x 7 ('#' lit) */
static const char *const hud_icons[5][7] = {
    {"...##", "..##.", ".##..", "#####", "..##.", ".##..", "##..."}, /* a lightning bolt: fast reload */
    {"#####", "#####", "#####", "#####", "#####", ".###.", "..#.."}, /* a shield: the thick skin */
    {".##..", ".##..", ".##..", ".##..", ".####", "#####", "##.##"}, /* a boot: running */
    {"..#..", "#.#.#", ".###.", "#####", ".###.", "#.#.#", "..#.."}, /* a muzzle flash: rapid fire */
    {".....", "##.##", "#####", "#####", ".###.", "..#..", "....."}, /* a heart: the spare life */
};
#define HUD_POINTS_X 2  /* "PTS" and the points: x 2 .. 55 (9 letters) */
#define HUD_PERKS_X 97  /* the first upgrade symbol: the five take x 97 .. 126 (each with its gap) */
#define HUD_TEXT_Y 1    /* the HUD's text: rows 1 .. 7 (the font's 8th row is blank) */

static int hud_perk_bits(void) /* the upgrades the HUD shows that you own: bit j for hud_perks[j] */
{
    int bits = 0;
    for (int j = 0; j < 5; j++)
        bits |= (owned >> (hud_perks[j].kind - CELL_DOORS) & 1) << j;
    return bits;
}

/* Symbol j at (x0, y0), 5 x 8 like a letter: its 7 rows, then the background */
static void icon_into(uint16_t img[SCR_H][SCR_W], int j, int x0, int y0, uint16_t fg, uint16_t bg)
{
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 5; col++)
            img[y0 + row][x0 + col] = row < 7 && hud_icons[j][row][col] == '#' ? fg : bg;
}

/* The HUD as it must look with pts points and the upgrades `own` (bit j:
   hud_perks[j] owned), into img's rows 0 .. HUD_H - 1 */
static void hud_into(uint16_t img[SCR_H][SCR_W], unsigned pts, int own)
{
    char t[16];
    for (int y = 0; y < HUD_H; y++)
        for (int x = 0; x < SCR_W; x++)
            img[y][x] = y == HUD_H - 1 ? EDGE_COLOR : PANEL_COLOR;
    snprintf(t, sizeof t, "PTS %-5u", pts);
    text_into(img, NULL, t, HUD_POINTS_X, HUD_TEXT_Y, COLOR_YELLOW, PANEL_COLOR);
    for (int j = 0; j < 5; j++)
        icon_into(img, j, HUD_PERKS_X + 6 * j, HUD_TEXT_Y,
                  own >> j & 1 ? wall_palettes[hud_perks[j].wall - 1][3] : SHADOW_COLOR, PANEL_COLOR);
}

static void build_bar(void)
{
    unsigned v[3] = {round_num > 999 ? 999u : round_num, player_hp, ammo};
    int low[3] = {0, player_hp <= 1, ammo == 0};
    int by = BAR_Y + 10; /* the boxes' top row */
    hud_into(bar_img, points, hud_perk_bits());
    for (int y = BAR_Y; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            bar_img[y][x] = y == BAR_Y ? EDGE_COLOR : PANEL_COLOR;
    char t[32];
    uint16_t color = 0;
    const char *prompt = rack_prompt(t, sizeof t, &color);
    label_row_into(bar_img, prompt, color);
    for (int b = 0; b < 3; b++)
    {
        int bx = 2 + b * 42;
        for (int y = by; y < SCR_H; y++)
            for (int x = bx; x < bx + 40; x++)
                bar_img[y][x] = y == by || x == bx                                  ? SHADOW_COLOR
                                : y == SCR_H - 1 || x == bx + 39                    ? EDGE_COLOR
                                                                                    : BOX_COLOR;
        snprintf(t, sizeof t, "%u", v[b]);
        int w = (int)strlen(t) * 12 - 2;
        big_text_into(bar_img, t, bx + 1 + (38 - w) / 2, by + 1, low[b] ? COLOR_RED : COLOR_WHITE, BOX_COLOR);
    }
}

static void check_status_bar(uint16_t img[SCR_H][SCR_W])
{
    long bad = 0;
    int y0 = -1;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            if (IN_BARS(y) && img[y][x] != bar_img[y][x])
            {
                bad++;
                if (y0 < 0)
                    y0 = y;
            }
    if (bad)
    {
        char msg[220];
        char t[32];
        uint16_t color;
        const char *prompt = rack_prompt(t, sizeof t, &color);
        snprintf(msg, sizeof msg, "the status bar or the HUD is wrong in %ld pixels, from row %d (they should"
                 " show ROUND %d, HEALTH %d, AMMO %d, %s, PTS %u and upgrades %#x)", bad, y0, round_num,
                 player_hp, ammo, prompt ? prompt : "the labels", (unsigned)points, hud_perk_bits());
        error_at(&status_errors, msg);
        if (status_errors == 1)
            save_png("fail_status_bar.png", img);
    }
}

/* What the frame just checked sent to the status bar and the HUD (put_pixel()
   counted it): both drawn whole only on the first frame and the one after
   GAME OVER; otherwise nothing outside the inside of a box whose number
   changed, the label row if what it says changed, the HUD's points (x 2..55,
   rows 1..7) if they changed, its upgrade symbols (x 97..126, rows 1..7) if
   the upgrades it shows changed (not for a door, nor the gun upgrade), and no
   pixel sent twice with different colors (a blink). Then the count starts
   over. */
static unsigned bar_vals[5];  /* round, health, ammo, points, hud_perk_bits() in the last picture checked */
static char bar_label[32];    /* what the label row said then ("": the labels) */
static int bar_whole_ok = 1;  /* the next frame may draw the bar whole */
static long label_updates;    /* frames that redrew the label row (and only those may) */
static long hud_updates[2];   /* frames that redrew the HUD's points, its upgrade symbols */

/* Which number's area holds (x, y)? 0..2 the boxes' (inside them), 3 the
   HUD's points, 4 its upgrade symbols; -1: none */
static int number_box(int x, int y)
{
    if (y >= HUD_TEXT_Y && y < HUD_TEXT_Y + 7)
        return x >= HUD_POINTS_X && x < HUD_POINTS_X + 9 * 6 ? 3 : x >= HUD_PERKS_X && x < HUD_PERKS_X + 5 * 6 ? 4 : -1;
    if (y < BAR_Y + 11 || y > SCR_H - 2)
        return -1;
    for (int b = 0; b < 3; b++)
        if (x >= 2 + b * 42 + 1 && x <= 2 + b * 42 + 38)
            return b;
    return -1;
}

static void reset_writes(void) /* start counting the writes for the next picture */
{
    memset(px_hits, 0, sizeof px_hits);
    memset(px_blink, 0, sizeof px_blink);
    bar_writes = bar_blinks = 0;
}

static void check_bar_writes(void)
{
    unsigned now[5] = {round_num, player_hp, ammo, points, (unsigned)hud_perk_bits()};
    int changed = 0;
    for (int b = 0; b < 5; b++)
        changed |= (now[b] != bar_vals[b]) << b;
    char label[32] = "";
    uint16_t color;
    rack_prompt(label, sizeof label, &color);
    int label_changed = strcmp(label, bar_label) != 0;
    if (bar_whole_ok)
        bar_wholes++;
    else
    {
        long outside = 0;
        int ox = -1, oy = -1;
        for (int y = 0; y < SCR_H; y++)
            for (int x = 0; x < SCR_W; x++)
                if (IN_BARS(y) && px_hits[y][x])
                {
                    int b = number_box(x, y);
                    if ((b < 0 || !(changed >> b & 1)) && !(label_changed && y >= BAR_Y + 2 && y < BAR_Y + 10))
                    {
                        if (!outside++)
                        {
                            ox = x;
                            oy = y;
                        }
                    }
                }
        char msg[160];
        if (outside)
        {
            snprintf(msg, sizeof msg, "%ld pixels of the status bar or the HUD were drawn on outside a number"
                     " (or the label row) that changed (the first at x %d, y %d)", outside, ox, oy);
            error_at(&status_write_errors, msg);
        }
        if (bar_blinks)
        {
            snprintf(msg, sizeof msg, "%ld status bar or HUD pixels showed one color, then another, in one"
                     " frame", bar_blinks);
            error_at(&status_write_errors, msg);
        }
        if (!outside && !bar_blinks)
        {
            bar_quiet += !changed && !label_changed && !bar_writes;
            bar_updates += changed != 0 || label_changed;
            label_updates += label_changed;
            hud_updates[0] += changed >> 3 & 1;
            hud_updates[1] += changed >> 4 & 1;
        }
    }
    memcpy(bar_vals, now, sizeof bar_vals);
    strcpy(bar_label, label);
    bar_whole_ok = 0;
}

static int bars_on_screen(uint16_t img[SCR_H][SCR_W]) /* column 0 of the 3D view all red */
{
    for (int y = 0; y < VIEW_H; y++)
        if (img[VIEW_Y + y][0] != COLOR_RED)
            return 0;
    return 1;
}

/* Bitten: red bars at x 0..3 and 124..127, the 3D view's full height (the
   HUD over them and the status bar under them are check_status_bar()'s) */
static void check_bars(uint16_t img[SCR_H][SCR_W])
{
    bars_seen = bars_on_screen(img);
    if (hurt_left())
    {
        long bad = 0;
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < SCR_W; x++)
                if (x < EDGE_W || x >= SCR_W - EDGE_W)
                    bad += img[VIEW_Y + y][x] != COLOR_RED;
        if (bad)
        {
            char msg[100];
            snprintf(msg, sizeof msg, "the red bars are wrong in %ld pixels", bad);
            error_at(&bar_errors, msg);
        }
    }
    else if (bars_seen)
        error_at(&bar_errors, "red bars on the screen, but no bite is showing");
}

/* A white 2x2 dot in the middle of the 3D view: x 63..64, its rows VIEW_H/2 - 1 and VIEW_H/2 */
static void check_crosshair(uint16_t img[SCR_H][SCR_W])
{
    for (int y = VIEW_H / 2 - 1; y <= VIEW_H / 2; y++)
        for (int x = SCR_W / 2 - 1; x <= SCR_W / 2; x++)
            if (img[VIEW_Y + y][x] != COLOR_WHITE)
            {
                char msg[100];
                snprintf(msg, sizeof msg, "the crosshair is not a white 2x2 dot at x 63..64, y %d..%d",
                         VIEW_Y + VIEW_H / 2 - 1, VIEW_Y + VIEW_H / 2);
                error_at(&crosshair_errors, msg);
                return;
            }
}

/* The rifle's picture, as the spec puts it: RIFLE_OWN rows of its own, then the
   gun's picture from row RIFLE_HAND down (the same hand and sleeve), in
   rifle_palette. Its own rows are the runs in rifle_runs: for each column
   RIFLE_COL0 .. RIFLE_COL0 + RIFLE_COLS - 1, where its runs start, then runs
   top to bottom, rows << 4 | color, that add up to exactly RIFLE_OWN rows (no
   empty run); the other columns are see-through there. The shotgun's picture
   is made the same way from shotgun_runs, but in the gun's own colors
   (gun_sprite_palette, 1-11: an index past them is see-through here, and
   shotgun_off_colors counts them), and so are the submachine gun's (from
   smg_runs) and the harpoon gun's (harpoon_runs). decode_runs() reads them
   the simple way into a mask, and counts the ways they break that
   (rifle_runs_bad and the others, check_spec_numbers()). Upgraded, every
   gun's picture is the same in pap_palette, and the muzzle flash in
   pap_flash_palette (their colors: check_spec_numbers()). */
#define RIFLE_H (RIFLE_OWN + GUN_SPRITE_H - RIFLE_HAND)
static uint8_t rifle_mask[RIFLE_H][GUN_SPRITE_W], shotgun_mask[RIFLE_H][GUN_SPRITE_W];
static uint8_t smg_mask[RIFLE_H][GUN_SPRITE_W], harpoon_mask[RIFLE_H][GUN_SPRITE_W];
static const Sprite rifle_picture = {GUN_SPRITE_W, RIFLE_H, 16, &rifle_mask[0][0], rifle_palette};
static const Sprite shotgun_picture = {GUN_SPRITE_W, RIFLE_H, 12, &shotgun_mask[0][0], gun_sprite_palette};
static const Sprite smg_picture = {GUN_SPRITE_W, RIFLE_H, 12, &smg_mask[0][0], gun_sprite_palette};
static const Sprite harpoon_picture = {GUN_SPRITE_W, RIFLE_H, 12, &harpoon_mask[0][0], gun_sprite_palette};
static const Sprite upgraded_picture[NUM_GUNS] = {
    [PISTOL] = {GUN_SPRITE_W, GUN_SPRITE_H, 12, &gun_sprite_mask[0][0], pap_palette},
    [SMG] = {GUN_SPRITE_W, RIFLE_H, 12, &smg_mask[0][0], pap_palette},
    [HARPOON] = {GUN_SPRITE_W, RIFLE_H, 12, &harpoon_mask[0][0], pap_palette},
    [RIFLE] = {GUN_SPRITE_W, RIFLE_H, 16, &rifle_mask[0][0], pap_palette},
    [SHOTGUN] = {GUN_SPRITE_W, RIFLE_H, 12, &shotgun_mask[0][0], pap_palette},
};
static const Sprite upgraded_flash = {GUNSHOT_SPRITE_W, GUNSHOT_SPRITE_H, 4, &gunshot_sprite_mask[0][0],
                                      pap_flash_palette};
static int rifle_runs_bad, shotgun_runs_bad, shotgun_off_colors;
static int smg_runs_bad, smg_off_colors, harpoon_runs_bad, harpoon_off_colors;

static int decode_runs(const uint8_t *runs, unsigned size, uint8_t mask[RIFLE_H][GUN_SPRITE_W])
{
    int bad = 0;
    for (int c = 0; c < GUN_SPRITE_W; c++)
    {
        int r = 0;
        if (c >= RIFLE_COL0 && c < RIFLE_COL0 + RIFLE_COLS)
        {
            unsigned at = runs[c - RIFLE_COL0];
            bad += at < RIFLE_COLS; /* a run inside the table of where they start */
            while (r < RIFLE_OWN && at < size)
            {
                int n = runs[at] >> 4, color = runs[at] & 15;
                at++;
                if (n == 0 || r + n > RIFLE_OWN)
                    break; /* an empty run, or one past the gun's own rows */
                while (n--)
                    mask[r++][c] = (uint8_t)color;
            }
            bad += r != RIFLE_OWN;
        }
        while (r < RIFLE_OWN)
            mask[r++][c] = 0;
        for (int k = RIFLE_HAND; k < GUN_SPRITE_H; k++)
            mask[RIFLE_OWN + k - RIFLE_HAND][c] = gun_sprite_mask[k][c];
    }
    return bad;
}

static void decode_gun_runs(void)
{
    rifle_runs_bad = decode_runs(rifle_runs, sizeof rifle_runs, rifle_mask);
    shotgun_runs_bad = decode_runs(shotgun_runs, sizeof shotgun_runs, shotgun_mask);
    smg_runs_bad = decode_runs(smg_runs, sizeof smg_runs, smg_mask);
    harpoon_runs_bad = decode_runs(harpoon_runs, sizeof harpoon_runs, harpoon_mask);
    for (int r = 0; r < RIFLE_OWN; r++)
        for (int c = 0; c < GUN_SPRITE_W; c++)
        {
            shotgun_off_colors += shotgun_mask[r][c] >= 12;
            smg_off_colors += smg_mask[r][c] >= 12;
            harpoon_off_colors += harpoon_mask[r][c] >= 12;
        }
}

/* The gun, as the spec puts it: at rest, its picture with the top-left corner at
   (GUN_SPRITE_COL, GUN_SPRITE_ROW); kicked up (recoil) 5 px higher; firing, the
   muzzle flash alone at (GUNSHOT_SPRITE_COL, GUNSHOT_SPRITE_ROW); reloading,
   nothing. With a bought gun, its picture in place of the gun's, and all of
   it 2 * RIFLE_RAISE px higher: each reaches that much higher than the gun,
   its hand stays where the gun's is, and the flash is at its muzzle.
   Upgraded, the same pictures in the upgrade's colors. Pictures twice as
   big, cut off at the status bar (the 3D view's row VIEW_H), and see-through
   where their index is 0. gun_picture(): the picture for the gun's state and
   its top-left corner, in the 3D view's rows (the screen's are VIEW_Y lower). */
static const Sprite *gun_at_rest(int gun, int up) /* the picture of gun `gun` at rest (up: upgraded) */
{
    if (up)
        return &upgraded_picture[gun];
    return gun == SHOTGUN ? &shotgun_picture
           : gun == RIFLE ? &rifle_picture
           : gun == SMG   ? &smg_picture
           : gun == HARPOON ? &harpoon_picture
                            : &gun_sprite;
}

static const Sprite *gun_picture(int *gx, int *gy) /* NULL: no gun (reloading) */
{
    int up = (owned & UPGRADED) != 0;
    const Sprite *gun = gun_at_rest(gun_kind, up);
    *gx = GUN_SPRITE_COL;
    *gy = GUN_SPRITE_ROW - (gun_kind != PISTOL ? 2 * RIFLE_RAISE : 0);
    switch (gun_state)
    {
    case GUN_IDLE:
        return gun;
    case GUN_RECOIL:
        *gy -= 5;
        return gun;
    case GUN_FLASH:
        *gx = GUNSHOT_SPRITE_COL;
        *gy += GUNSHOT_SPRITE_ROW - GUN_SPRITE_ROW;
        return up ? &upgraded_flash : &gunshot_sprite;
    default:
        return NULL;
    }
}

static int gun_pixel(int x, int y, uint16_t *color) /* is the gun solid at (x, view row y)? *color = its color */
{
    int gx, gy;
    const Sprite *s = gun_picture(&gx, &gy);
    if (!s || y >= VIEW_H || x < gx || y < gy || x >= gx + 2 * s->width || y >= gy + 2 * s->height)
        return 0;
    uint8_t idx = s->mask[(y - gy) / 2 * s->width + (x - gx) / 2];
    if (idx == 0 || idx >= s->palette_size)
        return 0;
    if (color)
        *color = s->palette[idx];
    return 1;
}

/* The gun is in front of everything: every pixel where it is solid shows its color */
static void check_gun(uint16_t img[SCR_H][SCR_W])
{
    long bad = 0;
    int fx = -1, fy = -1;
    gun_frames[gun_state < 4 ? gun_state : 3]++;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < SCR_W; x++)
        {
            uint16_t c;
            if (!gun_pixel(x, y, &c))
                continue;
            gun_px_checked++;
            if (img[VIEW_Y + y][x] != c && !bad++)
            {
                fx = x;
                fy = VIEW_Y + y;
            }
        }
    if (bad)
    {
        char msg[160];
        snprintf(msg, sizeof msg, "the gun (state %d) is wrong in %ld pixels, the first at x %d, y %d: something"
                 " covers it, or it is missing", gun_state, bad, fx, fy);
        error_at(&gun_errors, msg);
        if (gun_errors == 1)
            save_png("fail_gun.png", img);
    }
}

/* Painted over the 3D view after it is drawn: the crosshair (not over the
   map), and the red bars while they show (x, and the 3D view's row y) */
static int painted_on_top(int x, int y)
{
    if (!player.map && x >= CROSSHAIR_X - 1 && x <= CROSSHAIR_X && y >= CROSSHAIR_Y - 1 && y <= CROSSHAIR_Y)
        return 1;
    return hurt_left() && (x < EDGE_W || x >= SCR_W - EDGE_W);
}

/* What the frame just checked sent to the 3D view (put_pixel() counted it): no
   pixel may have shown one color and then another (a blink). The game draws
   the gun, the world sprites and the walls into each column in one pass, every
   pixel once, so only the crosshair and the red bars, painted over the view
   afterwards, may blink (where the column under them was just drawn): those
   are only counted, for the report. With check_gun(), which says each gun pixel
   ends in the gun's color, no blink there means every write to the gun's
   pixels was in the gun's color. The power-on frame (clearScreen(), then the
   picture) is left out. */
static void check_view_blinks(void)
{
    long gun_bad = 0, bad = 0, on_top = 0;
    int fx = -1, fy = -1;
    if (frame == 0)
        return;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < SCR_W; x++)
            if (px_blink[VIEW_Y + y][x])
            {
                if (!player.map && gun_pixel(x, y, NULL)) /* (no gun over the map) */
                    gun_bad++;
                else if (painted_on_top(x, y))
                    on_top++;
                else if (!bad++)
                {
                    fx = x;
                    fy = VIEW_Y + y;
                }
            }
    gun_blink_frames++;
    top_blink_px += on_top;
    top_blink_frames += on_top > 0;
    if (gun_bad)
    {
        char msg[120];
        snprintf(msg, sizeof msg, "%ld pixels of the gun (state %d) showed another color during the frame: the"
                 " gun blinked", gun_bad, gun_state);
        error_at(&gun_blink_errors, msg);
    }
    if (bad)
    {
        char msg[160];
        snprintf(msg, sizeof msg, "%ld pixels of the 3D view (the first at x %d, y %d) showed two colors during"
                 " the frame: a world sprite or a wall blinked", bad, fx, fy);
        error_at(&view_blink_errors, msg);
    }
}

/* GAME OVER: black, "GAME OVER" red, "ROUND n", "POINTS n" and "PRESS FIRE" white, centered */
static uint16_t over_img[SCR_H][SCR_W];
static void check_over_screen(void)
{
    char t[16];
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            over_img[y][x] = COLOR_BLACK;
    text_into(over_img, NULL, "GAME OVER", (SCR_W - 9 * 6) / 2, 60, COLOR_RED, COLOR_BLACK);
    snprintf(t, sizeof t, "ROUND %u", (unsigned)round_num);
    text_into(over_img, NULL, t, (SCR_W - (int)strlen(t) * 6) / 2, 76, COLOR_WHITE, COLOR_BLACK);
    snprintf(t, sizeof t, "POINTS %u", (unsigned)points);
    text_into(over_img, NULL, t, (SCR_W - (int)strlen(t) * 6) / 2, 88, COLOR_WHITE, COLOR_BLACK);
    text_into(over_img, NULL, "PRESS FIRE", (SCR_W - 10 * 6) / 2, 100, COLOR_WHITE, COLOR_BLACK);
    long bad = 0;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            bad += screen[y][x] != over_img[y][x];
    if (bad)
    {
        char msg[100];
        snprintf(msg, sizeof msg, "the GAME OVER screen is wrong in %ld pixels", bad);
        error_at(&over_errors, msg);
        if (over_errors == 1)
            save_png("fail_game_over.png", screen);
    }
}

/* ---- The map: both turn buttons held ---- */
static long map_frames, map_errors, map_dots;
static uint16_t map_img[SCR_H][SCR_W];

/* The map as the spec draws it, in the 3D view's place (its rows 0 .. VIEW_H
   - 1, the screen's VIEW_Y .. BAR_Y - 1): each map cell 4 x 4 px, map row x
   at the view's rows 14 + 4x .. 14 + 4x + 3 (the map's 96 rows in the middle
   of the view's 124), map column y at screen columns 4y .. 4y + 3; a cell in
   the second color of its wall type, open ground (and a door bought open) in
   the floor's color, the sea around it black; a 2x2 dot for each living
   zombie, red, and one for you, yellow, on top of them, its bottom-right
   pixel at (y / 64, the view's row 14 + x / 64) for a position (x, y) x256;
   and over all of it the red bars while bitten. No gun, no crosshair.
   Returns the dots it drew. */
static int map_into(uint16_t img[SCR_H][SCR_W])
{
    int top = (VIEW_H - 4 * MAP_WIDTH) / 2, dots = 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < SCR_W; x++)
        {
            uint16_t c = COLOR_BLACK;
            if (y >= top && y < top + 4 * MAP_WIDTH)
            {
                int t = spec_cell((y - top) / 4, x / 4);
                c = t ? wall_palettes[t - 1][1] : FLOOR_COLOR;
            }
            img[VIEW_Y + y][x] = c;
        }
    for (int i = 0; i <= NUM_ZOMBIES; i++)
    {
        int px = player.x, py = player.y;
        uint16_t c = COLOR_YELLOW;
        if (i < NUM_ZOMBIES)
        {
            if (!zombie_hp[i])
                continue; /* dead (sinking too), or not in this round */
            px = zombie_pos[i].x;
            py = zombie_pos[i].y;
            c = COLOR_RED;
        }
        int dx = py / 64, dy = top + px / 64;
        for (int y = dy - 1; y <= dy; y++)
            for (int x = dx - 1; x <= dx; x++)
                img[VIEW_Y + y][x] = c;
        dots++;
    }
    if (hurt_left())
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < SCR_W; x++)
                if (x < EDGE_W || x >= SCR_W - EDGE_W)
                    img[VIEW_Y + y][x] = COLOR_RED;
    return dots;
}

static void check_map(uint16_t img[SCR_H][SCR_W])
{
    map_frames++;
    map_dots += map_into(map_img);
    long bad = 0;
    int bx = -1, by = -1;
    for (int y = VIEW_Y; y < BAR_Y; y++)
        for (int x = 0; x < SCR_W; x++)
            if (img[y][x] != map_img[y][x] && !bad++)
            {
                bx = x;
                by = y;
            }
    if (bad)
    {
        char msg[120];
        snprintf(msg, sizeof msg, "the map is wrong in %ld pixels (the first at x %d, y %d)", bad, bx, by);
        error_at(&map_errors, msg);
        if (map_errors == 1)
        {
            save_png("fail_map.png", img);
            save_png("fail_map_spec.png", map_img);
        }
    }
}

/* Zombies never stand inside a wall */
static void check_zombie_walls(void)
{
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        zombie_checks++;
        if (map_wall(zombie_pos[i].x, zombie_pos[i].y))
        {
            char msg[80];
            snprintf(msg, sizeof msg, "zombie %d is inside a wall", i);
            error_at(&wall_errors, msg);
        }
    }
}

/* A column's picture as the game keeps it in two bytes, last_wall[] and
   last_look[] (main.c), decoded: the spec's layout, written out here on its
   own. A wall type up to 15: the height (0 .. WALL_SCALE) and the look. Types
   16 and up, whose looks need 9 bits: WALL_SCALE + 1 + height / 2 and the
   look's low 7 bits with the height's low bit on top. 0xFF: no picture (a
   column to redraw), and no picture is kept as 0xFF. */
static void decode_wall(uint8_t wall, uint8_t look8, int *h, int *look)
{
    *h = wall;
    *look = look8;
    if (wall > WALL_SCALE && wall != 0xFF)
    {
        *h = (wall - (WALL_SCALE + 1)) * 2 + (look8 >> 7);
        *look = 0x100 | (look8 & 0x7F);
    }
}

static long wall_codes, wall_codes_high, wall_code_errors; /* columns decoded (types 16 and up), and wrong */

/* Every column's real wall height and look (render_world() with every column
   marked and no world sprite to draw, decoded): draws the walls (and the gun)
   on the screen, which check_frame() puts back afterwards. Decoded, every
   column must be its ray (cast_ray()) to the bit. */
static void compute_true_walls(void)
{
    uint8_t n = n_seen;
    n_seen = 0; /* the walls alone */
    for (int c = 0; c < NUM_COLS; c++)
        last_wall[c] = 0xFF;
    render_world();
    spi_flush();
    for (int c = 0; c < NUM_COLS; c++)
    {
        int h, look;
        decode_wall(last_wall[c], last_look[c], &h, &look);
        uint32_t ray = cast_ray((uint8_t)c);
        wall_codes++;
        wall_codes_high += last_wall[c] > WALL_SCALE && last_wall[c] != 0xFF;
        if (last_wall[c] == 0xFF || h != (uint8_t)ray || look != (int)(ray >> 16))
        {
            char msg[160];
            snprintf(msg, sizeof msg, "column %d keeps %02x %02x (last_wall, last_look): height %d, look %#x;"
                     " its ray gives height %d, look %#x", c, last_wall[c], last_look[c], h, look,
                     (uint8_t)ray, (unsigned)(ray >> 16));
            error_at(&wall_code_errors, msg);
        }
        true_wall[c] = (uint8_t)h;
        true_look[c] = (uint16_t)look;
    }
    n_seen = n;
}

/* Every picture a wall type 15 and up can show in a column, kept by
   draw_walls() and decoded (decode_wall()): every height, side and texel
   column must come back as it went in, never kept as 0xFF. Returns how many
   did not. */
static long check_wall_codes(void)
{
    long bad = 0;
    for (int type = PAP_WALL; type <= NUM_WALL_TYPES; type++)
        for (int u = 0; u < TEX_W; u++)
            for (int side = 0; side < 2; side++)
                for (int h = 0; h <= WALL_SCALE; h++)
                {
                    int look = type << 4 | u << 1 | side, got_h, got_look;
                    last_wall[5] = 0xFF;
                    draw_walls(5, (uint16_t)look, (uint8_t)h, 0);
                    decode_wall(last_wall[5], last_look[5], &got_h, &got_look);
                    bad += last_wall[5] == 0xFF || got_h != h || got_look != look;
                }
    spi_flush();
    clear_problems();
    reset_writes();
    return bad;
}

/* The fog as designed, not taken from main.c: one step darker past 4, 7 and
   10 cells (fog_at(): steps at a distance in cells); in a boss fight (round
   10, 20, 30, ..., for as long as it lasts) it closes in to half that, as if
   everything were twice as far away (fog_scale()) */
static int fog_at(double cells)
{
    return (cells > 10) + (cells > 7) + (cells > 4);
}
static double fog_scale(void)
{
    return round_num % 10 == 0 ? 2 : 1;
}

/* The boss's darkness as designed: in a boss fight (round 10, 20, 30, ...)
   nothing farther ahead than BOSS_SIGHT (the game's setting) shows; in its
   place, black as tall as a wall that far away, the same in every column.
   spec_dark_h(): that height in px (rounded down), 0 in any other round */
static int spec_dark_h(void)
{
    return round_num % 10 == 0 ? (int)floor(WALL_SCALE / (BOSS_SIGHT / 256.0)) : 0;
}

/* One world sprite on its own, drawn with the game's own parts (project() and
   sprite_column(), the sprite's column drawing in render_world()), in its fog
   as the spec has it (fog_at() at its distance ahead, fog_scale()): only its
   pixels, where it is in front of the wall last_wall[] holds, behind the gun,
   and every column it is in front of the wall in marked 0xFF, as the game marks
   them. The test looks at one sprite at a time with it. */
static void draw_sprite(int16_t sx, int16_t sy, const Sprite *spr, uint8_t texels, uint8_t fx, uint8_t sunk)
{
    Seen e;
    if (!project(sx, sy, spr, texels, sunk, &e))
        return;
    for (int16_t x = e.left & ~1; x < e.left + e.width; x += COL_WIDTH)
    {
        if (x < 0 || x >= SCR_W)
            continue; /* off the screen */
        uint8_t c = (uint8_t)(x / COL_WIDTH);
        if (wall_dist8(last_wall[c]) < (e.fwd >> 5))
            continue; /* the wall is in front here */
        memset(taken, 0, sizeof taken); /* nothing nearer in this column */
        sprite_column((uint8_t)x, &e, spr, fx | FX_SHADE(fog_at(fog_scale() * e.fwd / 256.0)));
        last_wall[c] = 0xFF;
    }
}

/* The walls' look as designed, not taken from main.c: the fog (fog_at(),
   fog_scale()), and the whitewash, map.c's L, floodlit: never darker */
#define FLOODLIT_WALL 6

/* A wall's color at the 3D view's row y, in a column with look `look` (hit << 4 |
   u << 1 | side, not 0) and a wall h px tall: column u of wall type hit's
   picture (the shotgun's board shows the rifle board's picture), in its own
   colors, where texel row k covers the rows from (VIEW_H - h) / 2 + k * h /
   TEX_H (each rounded down) to the next row's start; one step darker on a y
   side, plus the fog of a wall WALL_SCALE / h cells away (texel_color_in():
   as if scale times as far), but the floodlit whitewash never darker. Worked
   out on its own, row by row, apart from the running sum draw_walls() draws
   it with. */
static const uint8_t spec_picture[NUM_WALL_TYPES + 1] = {
    /* wall type -> its picture in wall_textures[], counting from 1: each its own, but the shotgun's board
       shows the rifle board's (9), the chapel's doors the cell wing's (10), and the fast-reload,
       thick-skin, running, rapid-fire and spare-life machines the upgrade machine's (11), each in its own
       colors */
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 10, 10, 11, 11, 11, 11, 11, 11};
_Static_assert(NUM_WALL_TYPES == 18 && SHOTGUN_WALL == 10 && DOOR_WALL == 11 && RELOAD_WALL == 13 &&
                   SKIN_WALL == 14 && PAP_WALL == 15 && RUN_WALL == 16 && RAPID_WALL == 17 &&
                   LIFE_WALL == 18 && NUM_TEXTURES == 11,
               "spec_picture[] knows every wall type");

static uint16_t texel_color_in(uint16_t look, int h, int y, double scale)
{
    int hit = look >> 4, u = (look >> 1) & (TEX_W - 1), top = (int)floor((VIEW_H - h) / 2.0), k = TEX_H - 1;
    while (k > 0 && top + k * h / TEX_H > y)
        k--; /* the last texel row that starts at or above row y */
    int shade = hit == FLOODLIT_WALL ? 0 : (look & 1) + fog_at(scale * WALL_SCALE / h);
    const uint8_t *row = wall_textures[spec_picture[hit] - 1][k]; /* map.h: texel u is bit u of both bytes */
    int color = (row[0] >> u & 1) | (row[1] >> u & 1) << 1;
    return darken(wall_palettes[hit - 1][color], shade);
}
static uint16_t texel_color(uint16_t look, int h, int y)
{
    return texel_color_in(look, h, y, fog_scale());
}

/* The walls alone, as compute_true_walls() just drew them: every column is the
   ceiling, then its wall centered on the middle of the 3D view (a wall taller
   than the view fills it, cut off at both ends), then the floor down to the
   last row of the view, VIEW_H - 1. A height h centers as (VIEW_H - h) / 2 rows
   of ceiling. The wall shows its picture (texel_color()), and a column with
   no wall in reach black. The gun is in front, where gun_pixel() says it is
   solid, and nowhere else. */
static void check_wall_columns(void)
{
    long bad = 0;
    int first = -1;
    for (int c = 0; c < NUM_COLS; c++)
    {
        int h = true_wall[c];
        int top = h >= VIEW_H ? 0 : (VIEW_H - h) / 2;
        int rows = h >= VIEW_H ? VIEW_H : h;
        uint16_t look = true_look[c];
        uint16_t wall = 0; /* no wall in reach (look 0): black */
        for (int y = 0; y < VIEW_H; y++)
        {
            if (look && y >= top && y < top + rows)
                wall = texel_color(look, h, y);
            for (int x = c * COL_WIDTH; x < (c + 1) * COL_WIDTH; x++)
            {
                uint16_t want = y < top ? CEILING_COLOR : y < top + rows ? wall : FLOOR_COLOR;
                gun_pixel(x, y, &want); /* the gun in front, where it is solid */
                if (screen[VIEW_Y + y][x] != want)
                {
                    bad++;
                    if (first < 0)
                        first = c;
                }
            }
        }
    }
    if (bad)
    {
        char msg[140];
        snprintf(msg, sizeof msg, "%ld pixels of the walls and the gun are not where the 3D view puts them"
                 " (column %d first, gun state %d)", bad, first, gun_state);
        error_at(&column_errors, msg);
        if (column_errors == 1)
            save_png("fail_walls_and_gun.png", screen);
    }
}

/* How many columns of the frame checked last show the boss fight's
   darkness: no wall, black (as tall as a wall BOSS_SIGHT away) */
static int dark_columns(void)
{
    int n = 0;
    for (int c = 0; c < NUM_COLS; c++)
        n += !true_look[c] && true_wall[c];
    return n;
}

/* How many pixels of wall the boss's fog shades otherwise than the fog of
   any other round, in the frame checked last: its walls (true_wall[],
   true_look[]) worked out both ways, column by column */
static long boss_fog_walls(void)
{
    long n = 0;
    for (int c = 0; c < NUM_COLS; c++)
    {
        int h = true_wall[c];
        uint16_t look = true_look[c];
        int top = h >= VIEW_H ? 0 : (VIEW_H - h) / 2, rows = h >= VIEW_H ? VIEW_H : h;
        for (int y = top; look && y < top + rows; y++)
            n += COL_WIDTH * (texel_color_in(look, h, y, 2) != texel_color_in(look, h, y, 1));
    }
    return n;
}

/* ---- Every wall: does each column show the wall its ray hits? ---- */
#define WINDOW_WALL 8 /* map.c's T: a barred window (the story walks up to one of the guardhouse's) */
static long ray_columns, ray_corners, ray_errors, window_tall, ray_dark;
static double tex_worst; /* the farthest a column's texel was from where its ray hit, 1/256 cells */

typedef struct
{
    int cell_x, cell_y, side; /* the wall cell the ray enters, and through which side (0: an x line) */
    double along;             /* where on that side, in cells: the hit's y (side 0) or its x (side 1) */
    double dist;              /* how far ahead, in cells (straight ahead, as the game measures it) */
    double rx, ry;            /* the ray, x256 */
    int lines;                /* how many grid lines of that side's kind it crossed */
    int crossed;              /* how many grid lines of both kinds */
    int grazes;               /* on the way it passed that close to a corner of a wall cell (below) */
} FloatHit;

/* Column c's ray cast again, with doubles: the game's camera (its own ray,
   dir + plane * camX, in its own numbers), then an exact walk through the
   grid. 0: no wall in 64 cells. The game's walk decides which grid line comes
   next from distances it has rounded once per line crossed, so where the ray
   passes a grid corner closer than that rounding, the game may go round the
   corner the other way. If a wall cell touches that corner, the game's ray may
   end there, at the wall's very edge, instead: f->grazes says so. */
/* The game's camera plane: dir turned 90 degrees, as long (player.c: PLANE_LEN == 256) */
#define PLANE_X (player.dir_y)
#define PLANE_Y (-player.dir_x)
static int float_ray(int c, FloatHit *f)
{
    int32_t camX = (((int32_t)c * 2 + 1) * FIX) / NUM_COLS - FIX;
    f->rx = player.dir_x + (((int32_t)PLANE_X * camX) >> 8);
    f->ry = player.dir_y + (((int32_t)PLANE_Y * camX) >> 8);
    double px = player.x / 256.0, py = player.y / 256.0, rx = f->rx / 256.0, ry = f->ry / 256.0;
    int mx = (int)floor(px), my = (int)floor(py), sx = rx < 0 ? -1 : 1, sy = ry < 0 ? -1 : 1;
    double dx = rx != 0 ? fabs(1 / rx) : 1e30, dy = ry != 0 ? fabs(1 / ry) : 1e30;
    double tx = (rx < 0 ? px - mx : mx + 1 - px) * dx, ty = (ry < 0 ? py - my : my + 1 - py) * dy;
    int nx = 0, ny = 0;
    f->grazes = 0;
    for (int i = 0; i < 64; i++)
    {
        double t;
        if (tx < ty)
        {
            t = tx;
            tx += dx;
            mx += sx;
            nx++;
            f->side = 0;
        }
        else
        {
            t = ty;
            ty += dy;
            my += sy;
            ny++;
            f->side = 1;
        }
        if (mx < 0 || my < 0 || mx >= MAP_WIDTH || my >= MAP_HEIGTH)
            return 0;
        double along = f->side ? px + t * rx : py + t * ry; /* where on the line it crossed */
        if (spec_cell(mx, my))
        {
            f->cell_x = mx;
            f->cell_y = my;
            f->dist = t;
            f->along = along;
            f->lines = f->side ? ny : nx;
            f->crossed = nx + ny;
            return 1;
        }
        /* The game's rounding: up to one 1/256 cell of distance per line crossed
           (either kind) plus the start, which moves the crossing along the line
           by that times the ray's speed along it; and 2/256 cells to spare. */
        double tol = (nx + ny + 2) * fabs(f->side ? rx : ry) + 2;
        int near = (int)floor(along + 0.5); /* the nearest grid line across this one */
        if (fabs(along - near) * 256 <= tol)
        {
            int line = f->side ? (sy > 0 ? my : my + 1) : (sx > 0 ? mx : mx + 1); /* the line crossed */
            int cx = f->side ? near : line, cy = f->side ? line : near; /* the corner */
            for (int ax = cx - 1; ax <= cx; ax++)
                for (int ay = cy - 1; ay <= cy; ay++)
                    if (ax >= 0 && ay >= 0 && ax < MAP_WIDTH && ay < MAP_HEIGTH && spec_cell(ax, ay))
                        f->grazes = 1;
        }
    }
    return 0;
}

/* ---- cast_ray()'s 16-bit math: bit for bit the plain 32-bit math ---- */
/* cast_ray() as it was before its math went 16-bit: 32-bit multiplies and
   divisions throughout. The 16-bit version only regroups exact integer math
   (cast_ray()'s comments say how), so every ray must give the same look and
   height to the bit: a slip too small for check_ray_columns()'s 1/256-cell
   tolerances still shows here. In a boss fight, a wall shorter than the
   darkness (spec_dark_h()) gives no wall, that tall. Returns look << 16 |
   height, as cast_ray(). */
static uint32_t cast_ray_32(uint8_t col)
{
    int16_t camX = (int16_t)((((int32_t)col * 2 + 1) * FIX) / NUM_COLS) - FIX;
    int16_t rayX = player.dir_x + (int16_t)(((int32_t)PLANE_X * camX) >> 8);
    int16_t rayY = player.dir_y + (int16_t)(((int32_t)PLANE_Y * camX) >> 8);
    int16_t mapX = player.x >> 8, mapY = player.y >> 8;
    int16_t fracX = player.x & 255, fracY = player.y & 255;
    int32_t deltaX = rayX ? 65536L / (rayX < 0 ? -rayX : rayX) : 0x7FFFFFL;
    int32_t deltaY = rayY ? 65536L / (rayY < 0 ? -rayY : rayY) : 0x7FFFFFL;
    int8_t stepX = rayX < 0 ? -1 : 1, stepY = rayY < 0 ? -1 : 1;
    int32_t sideX = ((rayX < 0 ? fracX : FIX - fracX) * deltaX) >> 8;
    int32_t sideY = ((rayY < 0 ? fracY : FIX - fracY) * deltaY) >> 8;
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
        hit = (uint8_t)spec_cell(mapX, mapY);
    }
    if (hit > NUM_WALL_TYPES)
        hit = 0;
    int32_t dist = side ? sideY - deltaY : sideX - deltaX;
    if (dist < 8)
        dist = 8;
    uint16_t look = 0;
    if (hit)
    {
        uint8_t at = (uint8_t)(side ? player.x : player.y) +
                     (uint8_t)(((uint32_t)(uint16_t)dist * (uint16_t)(side ? rayX : rayY)) >> 8);
        uint8_t u = at / (256 / TEX_W);
        if (side ? rayY < 0 : rayX > 0)
            u = TEX_W - 1 - u;
        look = (uint16_t)(hit << 4 | u << 1 | side);
    }
    int32_t h = ((int32_t)WALL_SCALE * FIX) / dist;
    if (h > WALL_SCALE)
        h = WALL_SCALE;
    if (h < spec_dark_h())
    { /* the boss's darkness */
        h = spec_dark_h();
        look = 0;
    }
    return (uint32_t)look << 16 | (uint8_t)h;
}

static long exact_rays, exact_misses; /* rays compared with cast_ray_32(), and how many differed */

/* Every column's ray, where the player stands now: cast_ray() against cast_ray_32() */
static void check_ray_math(void)
{
    for (int c = 0; c < NUM_COLS; c++)
    {
        uint32_t got = cast_ray((uint8_t)c), want = cast_ray_32((uint8_t)c);
        exact_rays++;
        if (got != want)
        {
            char msg[140];
            snprintf(msg, sizeof msg, "column %d: cast_ray() gives %08x (look << 16 | height), the plain 32-bit"
                     " math %08x", c, (unsigned)got, (unsigned)want);
            exact_misses++;
            error_at(&ray_errors, msg);
        }
    }
}

/* Every column of the full redraw (last_look, true_wall) must show the wall
   its ray really hits: the wall type of the cell it enters, the side it enters
   through, and the texel u across the wall, counting u from the left as you
   face it: facing a side that the ray enters going +x, your left is +y, so u
   counts from the cell's high y end; going -x, from its low end; going +y,
   from its low x end; going -y, from its high one. The game finds the hit in
   whole 1/256 cells: each grid line crossed truncates up to 1/256 cell of
   distance, and a wall closer than 8/256 cells counts as 8/256 away. So a
   texel may be that much off, times how far the hit moves along the wall per
   cell of distance, and no more; and the height, WALL_SCALE px over the
   distance in cells (rounded down, at most WALL_SCALE), may be that of any
   distance from the real one down to that much less. Which line the walk
   crosses next it decides from two such distances, one for each kind of line,
   so near the cell's corner, within the rounding of all the lines crossed (as
   float_ray() allows at every corner), the game may also take the other side,
   or slip past the corner to the next cell: not checked; nor where the ray
   grazes a wall's corner on its way (float_ray()). The side and the height
   give the shade (texel_color()). In a boss fight, a wall farther away than
   BOSS_SIGHT must show black instead, as tall as a wall BOSS_SIGHT away
   (spec_dark_h()); one whose height may round to either side of that, either
   way. */
static void check_ray_columns(void)
{
    for (int c = 0; c < NUM_COLS; c++)
    {
        uint16_t look = true_look[c];
        int hit = look >> 4, side = look & 1, u = (look >> 1) & (TEX_W - 1), h = true_wall[c];
        char msg[160];
        FloatHit f;
        if (!float_ray(c, &f))
        {
            if (look)
            {
                snprintf(msg, sizeof msg, "column %d shows wall type %d, but its ray hits no wall", c, hit);
                error_at(&ray_errors, msg);
            }
            continue;
        }
        double r_along = fabs(f.side ? f.rx : f.ry) / 256; /* along the wall, per cell ahead */
        double tol = (f.lines + 2) * r_along + 2;           /* 1/256 cells: the texel */
        double corner = (f.crossed + 2) * r_along + 2;      /* the corner */
        if (f.dist < 8 / 256.0)
            tol += 8 * r_along;
        double frac = f.along - floor(f.along); /* 0 .. 1 across the cell */
        if (fmin(frac, 1 - frac) * 256 <= fmax(tol, corner) || f.grazes)
        {
            ray_corners++;
            continue;
        }
        double nearest = fmax(f.dist - (f.lines + 2) / 256.0, 8 / 256.0); /* the game's distance, at least */
        int lo = (int)fmin(WALL_SCALE, floor(WALL_SCALE / f.dist - 1e-9));
        int hi = (int)fmin(WALL_SCALE, floor(WALL_SCALE / nearest + 1e-9));
        int dark = spec_dark_h(); /* in a boss fight: a wall shorter than this shows black, this tall */
        if (dark && !look && lo < dark)
        { /* black: its wall is past the darkness, or at its edge */
            ray_dark++;
            if (h != dark)
            {
                snprintf(msg, sizeof msg, "column %d is black, its wall %.3f cells away past the boss's darkness,"
                         " but %d px tall, not %d", c, f.dist, h, dark);
                error_at(&ray_errors, msg);
            }
            continue;
        }
        if (dark && look && (hi < dark || h < dark))
        {
            snprintf(msg, sizeof msg, "column %d shows wall type %d %d px tall, %.3f cells away (%d..%d px): past"
                     " the boss's darkness, it should be black %d px tall", c, hit, h, f.dist, lo, hi, dark);
            error_at(&ray_errors, msg);
            continue;
        }
        int want = spec_cell(f.cell_x, f.cell_y);
        if (hit != want || side != f.side)
        {
            snprintf(msg, sizeof msg, "column %d shows wall type %d on a%s side, but its ray hits type %d on a%s"
                     " side", c, hit, side ? " y" : "n x", want, f.side ? " y" : "n x");
            error_at(&ray_errors, msg);
            continue;
        }
        int from_high = f.side ? f.ry < 0 : f.rx > 0; /* u counts from the cell's high end */
        double s = from_high ? 1 - frac : frac;      /* from the left edge as you face it, 0 .. 1 */
        double err = fmax(0, fmax((double)u / TEX_W - s, s - (double)(u + 1) / TEX_W)) * 256;
        ray_columns++;
        window_tall += hit == WINDOW_WALL && h >= VIEW_H;
        if (err > tex_worst)
            tex_worst = err;
        if (err > tol)
        {
            snprintf(msg, sizeof msg, "column %d shows texture column %d, but its ray hits %.3f across the"
                     " wall from the left: %.1f/256 cell off (allowed %.1f)", c, u, s, err, tol);
            error_at(&ray_errors, msg);
        }
        if (h < lo || h > hi)
        {
            snprintf(msg, sizeof msg, "column %d's wall is %d px tall, but it is %.3f cells away: %d..%d px",
                     c, h, f.dist, lo, hi);
            error_at(&ray_errors, msg);
        }
    }
}

static uint16_t true_dist8(int c) /* the real wall distance in column c, 1/8 cells */
{
    return true_wall[c] ? (uint16_t)(1280 / true_wall[c]) : 0xFFFF;
}

static uint8_t zombie_fx(uint8_t i)
{
    return (zombie_flip(i) ? FX_FLIP : 0) | (zombie_flash[i] ? FX_WHITE : 0);
}

/* Which zombie would a shot fired now hit? Worked out apart from the game's own
   bookkeeping (aim_zombie): draw each LIVING zombie alone, tested against the
   real wall heights, and look at the crosshair column x = 64. The hit is the
   nearest one that painted there (on a tie, the later one in the table, as
   see_world_sprites() orders them). Sinking zombies don't count. *all = every
   one that painted there, each drawn alone: what the harpoon goes through,
   the zombies behind the nearest one too. */
static uint8_t aim_oracle(uint8_t *all)
{
    uint8_t best = NO_ZOMBIE;
    int32_t best_fwd = 0;
    *all = 0;
    for (uint8_t i = 0; i < NUM_ZOMBIES; i++)
    {
        if (!zombie_hp[i])
            continue;
        int16_t rx = (int16_t)(zombie_pos[i].x - player.x), ry = (int16_t)(zombie_pos[i].y - player.y);
        int32_t fwd = ((int32_t)rx * player.dir_x + (int32_t)ry * player.dir_y) >> 8;
        memcpy(last_wall, true_wall, sizeof true_wall);
        memset(painted, 0, sizeof painted);
        draw_sprite(zombie_pos[i].x, zombie_pos[i].y, spec_world_look(i), spec_texels(i), zombie_fx(i), 0);
        spi_flush();
        int seen = 0;
        for (int y = 0; y < SCR_H; y++)
            seen |= painted[y][CROSSHAIR_X];
        if (seen)
            *all |= (uint8_t)(1 << i);
        if (seen && (best == NO_ZOMBIE || fwd <= best_fwd))
        {
            best = i;
            best_fwd = fwd;
        }
    }
    clear_problems();
    return best;
}

/* The gun is in front of every world sprite: world sprite i, just drawn with
   the gun up (painted[] marks its pixels, the screen shows them), must have
   painted exactly what it paints with no gun (reloading), minus the pixels
   where the gun is solid, in the same colors. Checked when the sprite was drawn
   in a column the gun picture covers. Leaves the screen and painted[] as they
   were. */
static void check_behind_gun(uint8_t i, Pos p, uint8_t fx, uint8_t sunk)
{
    static uint16_t kept[SCR_H][SCR_W];
    static uint8_t with_gun[SCR_H][SCR_W];
    int gx, gy, touches = 0;
    const Sprite *s = gun_picture(&gx, &gy);
    if (!s)
        return; /* no gun up */
    for (int c = gx / COL_WIDTH; c * COL_WIDTH < gx + 2 * s->width && c < NUM_COLS; c++)
        touches |= last_wall[c] == 0xFF; /* draw_sprite() drew this column */
    if (!touches)
        return;
    uint8_t gun = gun_state;
    memcpy(kept, screen, sizeof screen);
    memcpy(with_gun, painted, sizeof painted);
    gun_state = GUN_RELOAD; /* the gun lowered: nothing in front */
    memcpy(last_wall, true_wall, sizeof true_wall);
    memset(painted, 0, sizeof painted);
    draw_sprite(p.x, p.y, spec_world_look(i), spec_texels(i), fx, sunk);
    spi_flush();
    gun_state = gun;
    long bad = 0;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
        {
            int solid = gun_pixel(x, y - VIEW_Y, NULL);
            hidden_px += painted[y][x] && solid;
            if (with_gun[y][x] != (painted[y][x] && !solid) || (with_gun[y][x] && kept[y][x] != screen[y][x]))
                bad++;
        }
    memcpy(screen, kept, sizeof screen);
    memcpy(painted, with_gun, sizeof painted);
    clear_problems();
    if (bad)
    {
        char msg[160];
        snprintf(msg, sizeof msg, "world sprite %d drawn with the gun up (state %d) differs in %ld pixels from"
                 " it drawn with no gun, minus the gun's pixels", i, gun_state, bad);
        error_at(&behind_gun_errors, msg);
    }
}

/* The room the game has for world sprites in a frame, as the spec has it:
   every zombie in view (or a power-up lying in its place), then the props in
   view, nearest first (of two just as far, the later one in the table
   first), as long as no more than SPEC_ROOM are in all; a prop past that is
   left out. In view: in front of you, big enough to be a pixel (project()),
   and at least one of its columns on the screen (walls don't count). */
#define SPEC_ROOM 6
#define NO_SPRITE 0xFF
static long props_left_out; /* frames with a prop left out (no room) */
static int spec_in_view(uint8_t i)
{
    Seen e;
    Pos p = world_pos(i);
    if (!project(p.x, p.y, spec_world_look(i), spec_texels(i), 0, &e)) /* (sinking moves its top alone) */
        return 0;
    return e.left < SCR_W && e.left + e.width > 0;
}

/* The full redraw's picture, painted the simple way: the walls (and the gun in
   them), then each world sprite on its own (draw_sprite()), farthest first,
   over what is there, each tested against the real wall heights (true_wall),
   then the red bars and the crosshair. The game sends every pixel once,
   nearest sprite first (render_world()): it must come out the same, pixel for
   pixel. Runs right after compute_true_walls(), which left the walls (and the
   gun in them) on the screen. */
static void check_occlusion(void)
{
    int32_t f[NUM_WORLD];
    uint8_t order[NUM_WORLD];
    int n = 0, room = SPEC_ROOM, left_out = 0;
    for (uint8_t i = 0; i < NUM_WORLD; i++)
    {
        if (i < NUM_ZOMBIES && !zombie_hp[i] && !zombie_sink[i] && !pickup_at(i))
            continue; /* dead (and done sinking) or not in this round, and no power-up in its place */
        Pos p = world_pos(i);
        int16_t rx = (int16_t)(p.x - player.x), ry = (int16_t)(p.y - player.y);
        f[i] = ((int32_t)rx * player.dir_x + (int32_t)ry * player.dir_y) >> 8;
        if (f[i] < 32)
            continue;
        int k = n++; /* far -> near; a tie keeps table order */
        while (k > 0 && f[order[k - 1]] < f[i])
        {
            order[k] = order[k - 1];
            k--;
        }
        order[k] = i;
        room -= i < NUM_ZOMBIES && spec_in_view(i); /* every zombie in view has room */
    }
    for (int k = n; k-- > 0;)
    { /* near -> far (of two just as far, the later one in the table first): each prop in view takes room, or
         is left out where there is none */
        uint8_t i = order[k];
        if (i >= NUM_ZOMBIES && spec_in_view(i) && room-- <= 0)
        {
            order[k] = NO_SPRITE;
            left_out++;
        }
    }
    props_left_out += left_out > 0;
    for (int k = 0; k < n; k++)
    {
        uint8_t i = order[k];
        if (i == NO_SPRITE)
            continue; /* no room for it */
        Pos p = world_pos(i);
        uint8_t fx = 0, sunk = 0;
        if (i < NUM_ZOMBIES)
        {
            fx = zombie_fx(i);
            if (zombie_sink[i])
                sunk = SINK_WAKES - zombie_sink[i];
        }
        memcpy(last_wall, true_wall, sizeof true_wall);
        memset(painted, 0, sizeof painted);
        draw_sprite(p.x, p.y, spec_world_look(i), spec_texels(i), fx, sunk);
        spi_flush();
        for (int c = 0; c < NUM_COLS; c++)
        { /* the rule, worked out by the test: no sprite pixel where the wall is nearer */
            int drawn = 0;
            for (int y = 0; y < SCR_H && !drawn; y++)
                drawn = painted[y][c * COL_WIDTH] || painted[y][c * COL_WIDTH + 1];
            if (drawn && true_dist8(c) < (f[i] >> 5))
            {
                char msg[120];
                snprintf(msg, sizeof msg, "world sprite %d is drawn in column %d, where the wall is nearer"
                         " than it", i, c);
                error_at(&depth_errors, msg);
                break;
            }
        }
        check_behind_gun(i, p, fx, sunk);
    }
    if (hurt_left())
    {
        fillRectangle(0, VIEW_Y, EDGE_W, VIEW_H, COLOR_RED);
        fillRectangle(SCR_W - EDGE_W, VIEW_Y, EDGE_W, VIEW_H, COLOR_RED);
    }
    fillRectangle(CROSSHAIR_X - 1, VIEW_Y + CROSSHAIR_Y - 1, 2, 2, COLOR_WHITE);
    spi_flush(); /* (the status bar and the HUD are still the full redraw's: none of this draws there) */
    clear_problems();
    long diff = 0;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            diff += screen[y][x] != full_screen[y][x];
    if (diff)
    {
        char msg[160];
        snprintf(msg, sizeof msg,
                 "%ld pixels differ from a redraw that tests every sprite against the real wall heights",
                 diff);
        error_at(&occlusion_errors, msg);
        if (occlusion_errors == 1)
        {
            save_png("fail_occlusion_game.png", full_screen);
            save_png("fail_occlusion_real_walls.png", screen);
        }
    }
}

/* What is on screen (the full redraw's picture): stats and the showcase choice */
static void count_stats(void)
{
    int cols = 0;
    for (int c = 0; c < NUM_COLS; c++)
        cols += last_wall[c] == 0xFF; /* after render(), 0xFF marks the columns a sprite was drawn in */
    long eyes = 0, lamps = 0, zombie_px = 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < SCR_W; x++)
        {
            if (last_wall[x / COL_WIDTH] != 0xFF)
                continue; /* no sprite here: the walls' pictures may share their colors */
            uint16_t p = screen[VIEW_Y + y][x];
            for (int k = 0; k < n_eye; k++)
                eyes += p == eye_colors[k];
            for (int k = 0; k < n_lamp; k++)
                lamps += p == lamp_colors[k];
            zombie_px += zombie_color[p];
        }
    sprite_frames += cols > 0;
    eye_frames += eyes > 0;
    lamp_frames += lamps > 0;
    if (cols > most_sprite_cols)
        most_sprite_cols = cols;
    if (showcase && !rounds_mode && !story_mode && gun_state == GUN_IDLE && !hurt_left())
    {
        int score = (eyes > 0) * 1000 + (lamps > 0) * 1000 + (cols <= 32 ? cols : 0);
        if (score > town_score)
        {
            town_score = score;
            memcpy(town_pic, screen, sizeof screen);
            town_at = frame;
        }
        score = eyes > 0 && cols <= 24 ? (int)zombie_px : -1;
        if (score > zombie_score)
        {
            zombie_score = score;
            memcpy(zombie_pic, screen, sizeof screen);
            zombie_at = frame;
        }
    }
}

/* Zombie 0 drawn alone (as the frame has it): share of its pixels that are white
   on the screen, and its top row on the screen (story mode: the hit flash and
   the sinking) */
static double z0_white = -1;
static int z0_top = -1;
static void measure_zombie0(void)
{
    z0_white = -1;
    z0_top = -1;
    if (!zombie_hp[0] && !zombie_sink[0])
        return;
    memcpy(last_wall, true_wall, sizeof true_wall);
    memset(painted, 0, sizeof painted);
    draw_sprite(zombie_pos[0].x, zombie_pos[0].y, spec_world_look(0), spec_texels(0), zombie_fx(0),
                zombie_sink[0] ? SINK_WAKES - zombie_sink[0] : 0);
    spi_flush();
    long n = 0, white = 0;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            if (painted[y][x] && !(x >= CROSSHAIR_X - 1 && x <= CROSSHAIR_X && y >= VIEW_Y + CROSSHAIR_Y - 1 &&
                                   y <= VIEW_Y + CROSSHAIR_Y))
            {
                n++;
                white += full_screen[y][x] == COLOR_WHITE;
                if (z0_top < 0)
                    z0_top = y;
            }
    if (n)
        z0_white = (double)white / n;
    clear_problems();
}

/* ================================================================ */
/*  Checking one picture                                            */
/* ================================================================ */

/* game_frame = 1: the game just woke, did its work and is about to sleep
   (frame 0: its power-on picture). 0: the test just moved things and redrew
   (no wake in between: the game's rules have nothing to do). */
static void check_frame(int game_frame)
{
    spi_flush();
    report_lcd(game_frame ? "the game's drawing" : "the test's redraw");
    if (game_frame)
        wake_pixels = pixels_sent - pixels_mark;
    if (game_frame && frame > 0 && game_state == GAME_PLAYING)
    {
        inc_pixels += pixels_sent - pixels_mark;
        inc_bytes += bytes_sent - bytes_mark;
        inc_frames++;
    }
    clear_problems();
    checks++;

    if (game_frame)
    {
        if (frame == 0)
            model_from_game();
        else
        {
            model_wake(player.x, player.y, player.angle, wake_pressed, wake_swap, ticks_seen, wake_talking,
                       aim_at_wake, aim_all_at_wake);
            model_wakes++;
            model_compare();
            if (ev.restart && (player.x != START_X || player.y != START_Y || player.angle != START_ANGLE))
                error_at(&model_errors, "after the restart you are not back in the guardhouse");
        }
    }
    check_zombie_walls();

    if (game_state == GAME_OVER)
    { /* the GAME OVER screen: no render while it shows */
        over_checks++;
        check_over_screen();
        bars_seen = 0;
        aim_at_wake = NO_ZOMBIE;
        aim_all_at_wake = 0;
        pixels_mark = pixels_sent;
        bytes_mark = bytes_sent;
        bar_whole_ok = 1; /* it covered the status bar: the restart draws it whole */
        reset_writes();
        return;
    }
    play_checks++;
    check_bar_writes(); /* what this frame sent to the status bar */
    check_view_blinks(); /* ...and to the 3D view */

    /* 1. keep what the normal (incremental) drawing left */
    memcpy(inc_screen, screen, sizeof screen);
    memcpy(inc_wall, last_wall, sizeof inc_wall);
    memcpy(inc_look, last_look, sizeof inc_look);
    inc_bar_drawn = bar_drawn;
    memcpy(inc_shown, shown, sizeof inc_shown);
    inc_label_row = label_row;
    inc_aim = aim_zombie;
    inc_aim_all = aim_all;

    /* 2. full redraw on a blank screen */
    for (int c = 0; c < NUM_COLS; c++)
        last_wall[c] = 0xFF;
    bar_drawn = 0;
    memset(screen, 0, sizeof screen);
    memset(painted, 0, sizeof painted);
    long before = pixels_sent, bytes_before = bytes_sent;
    render();
    spi_flush();
    full_pixels += pixels_sent - before;
    full_bytes += bytes_sent - bytes_before;
    full_frames++;
    report_lcd("full redraw");
    clear_problems();
    uint8_t full_aim = aim_zombie, full_aim_all = aim_all;

    /* 3. compare */
    long diff = 0, unpainted = 0;
    int x0 = SCR_W, y0 = SCR_H, x1 = -1, y1 = -1;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
        {
            unpainted += !painted[y][x];
            if (screen[y][x] != inc_screen[y][x])
            {
                diff++;
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0;
                y1 = y > y1 ? y : y1;
            }
        }
    int state_differs = memcmp(inc_wall, last_wall, sizeof inc_wall) ||
                        memcmp(inc_look, last_look, sizeof inc_look) || inc_bar_drawn != bar_drawn ||
                        memcmp(inc_shown, shown, sizeof inc_shown) || inc_label_row != label_row;
    if (diff)
    {
        if (++bad_frames <= 5)
        {
            printf("  frame %d%s: %ld pixels differ from a full redraw, in x %d..%d, y %d..%d\n", frame,
                   game_frame ? "" : " (after the test moved things)", diff, x0, x1, y0, y1);
            describe_frame();
        }
        if (bad_frames == 1)
        {
            char name[96];
            snprintf(name, sizeof name, "fail_seed%d_frame%d_incremental.png", seed, frame);
            save_png(name, inc_screen);
            snprintf(name, sizeof name, "fail_seed%d_frame%d_full.png", seed, frame);
            save_png(name, screen);
        }
    }
    if (unpainted && ++unpainted_frames <= 5)
        printf("  frame %d: the full redraw left %ld pixels unpainted\n", frame, unpainted);
    if (state_differs && ++state_frames <= 5)
        printf("  frame %d: last_wall / last_look / the status bar's state differ\n", frame);

    /* 4. what must be on it */
    build_bar();
    check_status_bar(inc_screen);
    check_bars(inc_screen);
    memcpy(full_screen, screen, sizeof screen);
    uint8_t want = NO_ZOMBIE, want_all = 0; /* the map: no crosshair, nothing under it */
    if (player.map)
    { /* the map in place of the 3D view: no gun, walls or world sprites to check */
        check_map(inc_screen);
        z0_white = -1;
        z0_top = -1;
    }
    else
    {
        check_gun(inc_screen);
        check_crosshair(inc_screen);
        if (game_frame)
            count_stats(); /* reads the full redraw's picture and column state */
        compute_true_walls();
        check_wall_columns();
        check_ray_columns();
        check_ray_math();
        check_occlusion();
        if (story_mode)
            measure_zombie0();
        want = aim_oracle(&want_all);
    }
    if (inc_aim != want || full_aim != want)
    {
        char msg[120];
        snprintf(msg, sizeof msg, "the game aims at %d (full redraw: %d), but the crosshair is on %d"
                 " (255 = none)", inc_aim, full_aim, want);
        error_at(&aim_errors, msg);
    }
    else if (inc_aim_all != want_all || full_aim_all != want_all)
    {
        char msg[140];
        snprintf(msg, sizeof msg, "a harpoon would go through zombies %#x (bit i: zombie i; full redraw: %#x),"
                 " but the crosshair is on %#x", inc_aim_all, full_aim_all, want_all);
        error_at(&aim_errors, msg);
    }
    aim_at_wake = want;
    aim_all_at_wake = want_all;

    /* 5. back to the incremental picture and state: the game carries on from there */
    memcpy(screen, inc_screen, sizeof screen);
    memcpy(last_wall, inc_wall, sizeof inc_wall);
    memcpy(last_look, inc_look, sizeof inc_look);
    bar_drawn = inc_bar_drawn;
    memcpy(shown, inc_shown, sizeof shown);
    label_row = inc_label_row;
    aim_zombie = inc_aim;
    aim_all = inc_aim_all;
    pixels_mark = pixels_sent;
    bytes_mark = bytes_sent;
    reset_writes(); /* the test's own drawing above doesn't count against the next frame */
}

/* ================================================================ */
/*  Events, rounds, bites (all modes)                               */
/* ================================================================ */

#define MAX_ROUNDS 64
static struct
{
    int zombies, health;     /* as the round started (health: an ordinary zombie's) */
    int total;               /* all its zombies' health together (a brute's counts three times) */
    char kinds[NUM_ZOMBIES + 1]; /* each zombie's kind: Z(ombie), R(unner), B(rute) or X (the boss) */
    long shots, hits, aimed; /* to clear it (aimed: rounds test only) */
} rounds_log[MAX_ROUNDS + 1];
static long shots, hits, kills, clicks, reload_starts, reloads, bites, heals, game_overs, restarts;
static long rounds_cleared, round_shots, round_hits, round_damage, flash_frames, sink_frames;
static long buy_tries, gun_frames_by[NUM_GUNS], kills_by[NUM_GUNS];
static long offer_frames[NUM_OFFERS]; /* in front of each thing for sale (a rack: without its gun in hand) */
static long buys[NUM_OFFERS];         /* each one bought (not the crate: crate_rolls) */
static long crate_rolls[NUM_GUNS];    /* what the crate gave (PISTOL: nothing) */
static long held_shots;               /* shots fired by fire held (the submachine gun) */
static long pierced_shots;            /* harpoons that went through 2 or more zombies */
static long upgraded_frames;          /* frames with the gun in hand upgraded */
static long power_rolls, drops[4], pickups[4]; /* power-ups: rolls (a zombie sank out, none about); by kind */
static long power_expired, lives_saved;        /* power-ups whose last second went; spare lives used */
static long lying_frames, boost_frames[4];     /* frames with a power-up lying there; with each boost running */
static long rapid_shots, boosted_kills, doubled_hits; /* shots with rapid fire; kills, hits while boosted */
static long pickup_walks;                      /* teleports onto a power-up (random play) */
static long drop_vetoes; /* wakes the rounds test and the story slept through: one would have dropped */
static long boss_drops;  /* power-ups the boss left (always one) */
static long growls[3];   /* zombies you couldn't see that growled: [1] behind you, [2] off the side */
static int top_round;
static long last_bite_frame = -1, min_bite_gap = 1L << 30, bite_gaps, bite_gap_ticks;
static long last_bite_ticks;
static int bar_run = -1; /* frames with the red bars since the last bite (-1: nothing to count) */
static long bar_runs_ok;
static long spawns_used[SPEC_SPAWNS]; /* zombies that started a round at each spawn cell */
static long swaps, back_frames;       /* forward and back swaps; frames with a gun on your back */
static long music_quiet;              /* swaps and reloads done during the round music (no sound then) */

static void check_new_round(void)
{
    int r = round_num, count = spec_count(r), hp = (r - 1) / 5 + 1, total = 0, taken = 0;
    char msg[140], kinds[NUM_ZOMBIES + 1] = "";
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        int want_hp = spec_health(r, i), want_kind = spec_kind(r, i);
        total += want_hp;
        if (i < count)
            kinds[i] = "ZRBX"[want_kind], kinds[i + 1] = 0;
        if (zombie_hp[i] != want_hp || zombie_flash[i] || zombie_sink[i])
        {
            snprintf(msg, sizeof msg, "round %d: zombie %d has health %d (%d expected), flash %d, sink %d", r,
                     i, zombie_hp[i], want_hp, zombie_flash[i], zombie_sink[i]);
            error_at(&round_errors, msg);
        }
        else if (zombie_kind((uint8_t)i) != want_kind)
        {
            snprintf(msg, sizeof msg, "round %d: zombie %d is a %s, not a %s", r, i,
                     kind_name(zombie_kind((uint8_t)i)), kind_name(want_kind));
            error_at(&round_errors, msg);
        }
        else
        { /* in the middle of a spawn cell no other zombie took, not near you (those out of play too); at
             power-on (the clock at 0) zombie 0 at the first one, the parade ground */
            int k = spawn_at(zombie_pos[i]);
            if (k < 0 || (taken >> k & 1) || spawn_near(k, player.x, player.y) || (frame == 0 && i == 0 && k != 0))
            {
                snprintf(msg, sizeof msg,
                         "round %d: zombie %d starts at (%d,%d): not a spawn cell's middle, one taken, near you,"
                         " or not the parade ground at power-on",
                         r, i, zombie_pos[i].x, zombie_pos[i].y);
                error_at(&round_errors, msg);
            }
            if (k >= 0)
            {
                taken |= 1 << k;
                spawns_used[k] += want_hp != 0; /* (counts the zombies in play) */
            }
        }
    }
    if (r <= MAX_ROUNDS)
    {
        rounds_log[r].zombies = count;
        rounds_log[r].health = hp;
        rounds_log[r].total = total;
        memcpy(rounds_log[r].kinds, kinds, sizeof kinds);
        rounds_log[r].aimed = 0;
    }
    if (r > top_round)
        top_round = r;
    round_shots = round_hits = round_damage = 0;
}

static void after_wake(void)
{
    if (frame == 0)
    {
        check_new_round();
        return;
    }
    shots += ev.shot;
    hits += ev.hit;
    kills += ev.kill;
    clicks += ev.click;
    reload_starts += ev.reload_start;
    reloads += ev.reload_done;
    round_shots += ev.shot;
    round_hits += ev.hit;
    round_damage += ev.damage;
    buy_tries += ev.buy_try;
    if (ev.crate)
        crate_rolls[ev.rolled]++;
    else if (ev.bought || ev.got)
        buys[ev.bought + ev.got]++;
    kills_by[gun_kind] += ev.kill;
    held_shots += ev.auto_fire;
    pierced_shots += ev.struck > 1;
    power_rolls += ev.rolls;
    if (ev.drop)
        drops[ev.drop]++;
    boss_drops += ev.boss_drop;
    growls[ev.growl]++; /* ([0]: no growl) */
    if (ev.pickup)
        pickups[ev.pickup]++;
    power_expired += ev.expired;
    lives_saved += ev.saved;
    swaps += ev.swapped;
    music_quiet += (ev.swapped || ev.reload_done) && round_state == ROUND_MUSIC;
    rapid_shots += ev.shot && (owned & BOUGHT(RAPID_FIRE));
    boosted_kills += power == POWER_KILLS ? ev.kill : 0;
    doubled_hits += power == POWER_DOUBLE ? ev.struck : 0;
    if (game_state == GAME_PLAYING)
    {
        int offer = spec_offer(player.x, player.y, player.angle, gun_kind, game_back());
        if (offer)
            offer_frames[offer]++;
        gun_frames_by[gun_kind]++;
        back_frames += other_gun != NO_GUN;
        upgraded_frames += (owned & UPGRADED) != 0;
        lying_frames += power >= SPEC_LYING;
        if (power && power < SPEC_LYING)
            boost_frames[power]++;
    }
    for (int i = 0; i < NUM_ZOMBIES; i++)
    {
        flash_frames += zombie_flash[i] > 0 && game_state == GAME_PLAYING;
        sink_frames += zombie_sink[i] > 0 && game_state == GAME_PLAYING;
    }
    if (ev.round_end)
    {
        rounds_cleared++;
        if (round_num <= MAX_ROUNDS)
        {
            rounds_log[round_num].shots = round_shots;
            rounds_log[round_num].hits = round_hits;
            if (!story_mode && /* the story gives zombie 0 more health on purpose */
                round_damage != rounds_log[round_num].total)
                error_at(&round_errors, "clearing the round did not take all its zombies' health in damage");
        }
    }
    if (ev.round_start)
    { /* the music must have played to the end */
        last_tune_ran = jingle_at < 0 ? -1 : ticks_seen - jingle_at;
        if (jingle_at < 0)
            error_at(&round_errors, "a round started without its music (the round music, or the boss's)");
        else if (ticks_seen - jingle_at < jingle_ticks)
            error_at(&round_errors, "a round started before its music ended");
        jingle_at = -1;
        check_new_round();
    }
    if (ev.restart)
    {
        restarts++;
        jingle_at = -1;
        last_bite_frame = -1;
        check_new_round();
    }
    heals += ev.healed;
    if (ev.bite)
    {
        bites++;
        if (last_bite_frame >= 0)
        {
            long gap = frame - last_bite_frame;
            if (gap < min_bite_gap)
                min_bite_gap = gap;
            bite_gaps++;
            bite_gap_ticks += ticks_seen - last_bite_ticks;
            if (gap < BITE_COOLDOWN)
                error_at(&round_errors, "bitten again within BITE_COOLDOWN wakes");
        }
        last_bite_frame = frame;
        last_bite_ticks = ticks_seen;
        bar_run = 0;
    }
    if (ev.game_over)
    {
        game_overs++;
        bar_run = -1;
    }
    if (bar_run >= 0 && game_state == GAME_PLAYING)
    { /* the red bars: on in the bite's frame and the next ones, HURT_WAKES frames in all */
        if (bars_seen)
            bar_run++;
        else
        {
            if (bar_run != HURT_WAKES)
            {
                char msg[80];
                snprintf(msg, sizeof msg, "the red bars showed for %d frames, not %d", bar_run, HURT_WAKES);
                error_at(&bar_errors, msg);
            }
            else
                bar_runs_ok++;
            bar_run = -1;
        }
    }
}

/* ================================================================ */
/*  Placing the player (rounds test, story, pictures)               */
/* ================================================================ */

static uint8_t angle_to(int32_t dx, int32_t dy) /* angle 0 = +x, 64 = +y, as in trig.c */
{
    return (uint8_t)(lround(atan2((double)dy, (double)dx) * 128.0 / M_PI) & 255);
}

static int empty_cell(int cx, int cy)
{
    return cx >= 1 && cx < MAP_WIDTH - 1 && cy >= 1 && cy < MAP_HEIGTH - 1 && spec_cell(cx, cy) == 0;
}

/* Room for the player: inside the map and at least 0.2 cells from every wall */
static int open_spot(double x, double y)
{
    for (int k = 0; k < 4; k++)
    {
        double px = x + ((k & 1) ? 0.2 : -0.2) * FIX, py = y + ((k & 2) ? 0.2 : -0.2) * FIX;
        if (!empty_cell((int)floor(px / FIX), (int)floor(py / FIX)))
            return 0;
    }
    return 1;
}

/* Only open cells along the straight line from (x0, y0) to (x1, y1), all x256 */
static int line_clear(double x0, double y0, double x1, double y1)
{
    int n = (int)(hypot(x1 - x0, y1 - y0) / 8) + 1; /* a point every 1/32 cell */
    for (int k = 0; k <= n; k++)
    {
        int cx = (int)floor((x0 + (x1 - x0) * k / n) / FIX);
        int cy = (int)floor((y0 + (y1 - y0) * k / n) / FIX);
        if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGTH || spec_cell(cx, cy))
            return 0;
    }
    return 1;
}

static void put_player(int x, int y, uint8_t angle)
{
    player.x = (int16_t)x;
    player.y = (int16_t)y;
    player.angle = angle;
    update_vectors(&player);
}

/* Move a zombie (and the model with it): it heads for you from there (not getting round a wall) */
static void put_zombie(uint8_t i, int x, int y, int hp)
{
    zombie_pos[i].x = m.z[i].x = (int16_t)x;
    zombie_pos[i].y = m.z[i].y = (int16_t)y;
    zombie_hp[i] = m.hp[i] = (uint8_t)hp;
    zombie_slide[i] = m.slide[i] = 0;
}

/* Put the player `cells` cells from zombie t, in direction k (of 32) seen from
   the zombie, facing the zombie turned by `turn` (256 = a full turn). clear = 1:
   the line to the zombie must be free of walls; 0: a wall must be on it; -1:
   either. No living zombie may be close enough to bite. */
static int place_player(uint8_t t, double cells, int k, int turn, int clear)
{
    double zx = zombie_pos[t].x, zy = zombie_pos[t].y, a = 2 * M_PI * k / 32;
    double px = zx + cos(a) * cells * FIX, py = zy + sin(a) * cells * FIX;
    if (!open_spot(px, py) || (clear >= 0 && line_clear(px, py, zx, zy) != clear))
        return 0;
    for (int i = 0; i < NUM_ZOMBIES; i++)
        if (zombie_hp[i] && fabs(zombie_pos[i].x - px) < FIX && fabs(zombie_pos[i].y - py) < FIX)
            return 0;
    int x = (int)lround(px), y = (int)lround(py);
    put_player(x, y, (uint8_t)(angle_to(zombie_pos[t].x - x, zombie_pos[t].y - y) + turn));
    return 1;
}

/* Is zombie t straight ahead (project() would center it on the crosshair)?
   0: no; 1: yes, and the wall at the crosshair is nearer than it; 2: yes, in
   sight (no wall in front of it there) */
static int straight_ahead(uint8_t t)
{
    int16_t rx = (int16_t)(zombie_pos[t].x - player.x), ry = (int16_t)(zombie_pos[t].y - player.y);
    int32_t f = ((int32_t)rx * player.dir_x + (int32_t)ry * player.dir_y) >> 8;
    int32_t s = ((int32_t)rx * player.dir_y - (int32_t)ry * player.dir_x) >> 8;
    if (f < 32)
        return 0;
    int32_t cx = 64 + (16384L * s) / ((int32_t)PLANE_LEN * f);
    if (cx < CROSSHAIR_X - 2 || cx > CROSSHAIR_X + 2)
        return 0;
    return true_dist8(CROSSHAIR_X / COL_WIDTH) < (f >> 5) ? 1 : 2;
}

static void press(int on) { P1IN = on ? (uint8_t)~SW_ACTION : 0xFF; }

/* ================================================================ */
/*  Random play                                                     */
/* ================================================================ */

static uint8_t moves, move_wakes, fire_wakes;

static void choose_buttons(void)
{
    static const uint8_t choices[] = {SW_FWD, SW_FWD, SW_FWD, SW_FWD | SW_LEFT, SW_FWD | SW_RIGHT,
                                      SW_LEFT, SW_RIGHT, SW_BACK, SW_BACK | SW_RIGHT, 0, 0,
                                      SW_LEFT | SW_RIGHT, SW_FWD | SW_BACK};
    if (move_wakes == 0)
    {
        moves = choices[rnd() % sizeof choices];
        move_wakes = (uint8_t)(1 + rnd() % 40);
    }
    move_wakes--;
    if (fire_wakes == 0 && rnd() % 100 < 5) /* a tap (1-2 wakes) or a long hold (empty: reloads) */
        fire_wakes = (uint8_t)(rnd() % 4 ? 1 + rnd() % 2 : 5 + rnd() % 36);
    uint8_t fire = fire_wakes > 0;
    if (fire_wakes)
        fire_wakes--;
    P2IN = (uint8_t)~moves; /* pressed = 0 */
    press(fire);
}

/* Teleport (test only): somewhere else on the island, usually near a zombie or a prop,
   facing it (or at one of the racks), standing still, then a tap of the fire button */
static void teleport(void)
{
    int cx, cy;
    teleports++;
    if (power >= SPEC_LYING && rnd() % 2)
    { /* a power-up lies in a zombie's place: half the time near it, facing it, walking onto it */
        int i = 0;
        while (!pickup_at(i))
            i++;
        for (int tries = 0; tries < 50; tries++)
        {
            int x = zombie_pos[i].x + (int)(rnd() % 513) - 256, y = zombie_pos[i].y + (int)(rnd() % 513) - 256;
            if (!open_spot(x, y) || !line_clear(x, y, zombie_pos[i].x, zombie_pos[i].y))
                continue;
            put_player(x, y, angle_to(zombie_pos[i].x - x, zombie_pos[i].y - y));
            moves = SW_FWD; /* walk onto it */
            move_wakes = 8;
            pickup_walks++;
            return;
        }
    }
    int pick = (int)(rnd() % 10);
    if (pick == 1)
    { /* the crate: in one of the 4 cells beside it, more or less facing it (up to 40 degrees past the
         45 either way); half the time with the points for it, so its guns (and its nothing) get played */
        static const int side[4][3] = {{-1, 0, 0}, {0, -1, 64}, {1, 0, 128}, {0, 1, 192}};
        int k = (int)(rnd() % 4);
        put_player((CRATE_X + side[k][0]) * FIX + 32 + (int)(rnd() % 192),
                   (CRATE_Y + side[k][1]) * FIX + 32 + (int)(rnd() % 192),
                   (uint8_t)(side[k][2] - 60 + (int)(rnd() % 121)));
        if (rnd() % 2 && points < CRATE_PRICE)
            points = m.points = (uint16_t)(CRATE_PRICE + rnd() % 3 * 10);
        moves = 0; /* stand still... */
        move_wakes = 12;
        fire_wakes = 2; /* ...and tap fire */
        return;
    }
    if (pick == 2)
    { /* a door, an upgrade or an upgrade machine: in a cell in front of it, more or less facing it (up
         to 40 degrees past the 45 either way); half the time with the points for it, so the doors open and
         the upgrades get bought (random play rarely earns that much) */
        static const struct
        {
            int x, y;
            uint8_t angle;
            int kind;
        } front[9] = {{8, 4, 0, CELL_DOORS},    {11, 11, 192, CELL_DOORS}, {11, 2, 192, FAST_RELOAD},
                      {8, 15, 128, LIGHT_DOOR}, {2, 28, 128, THICK_SKIN},  {2, 15, 128, PAP},
                      {10, 15, 0, RUN_FASTER},  {12, 2, 192, RAPID_FIRE},  {11, 29, 64, SPARE_LIFE}};
        int k = (int)(rnd() % 9);
        uint16_t price = (uint16_t)spec_price(front[k].kind);
        put_player(front[k].x * FIX + 32 + (int)(rnd() % 192), front[k].y * FIX + 32 + (int)(rnd() % 192),
                   (uint8_t)(front[k].angle - 60 + (int)(rnd() % 121)));
        if (rnd() % 2 && points < price)
            points = m.points = (uint16_t)(price + rnd() % 3 * 10);
        moves = 0; /* stand still... */
        move_wakes = 12;
        fire_wakes = 2; /* ...and tap fire */
        return;
    }
    if (pick == 0)
    { /* a rack: in the cell in front of it, more or less facing it (its angle, plus or minus 40); half
         the time with the points to buy its gun (random play rarely earns them), so the guns get played */
        static const struct
        {
            int x, y;
            uint8_t angle;
        } front[2] = {{RACK_X + 1, RACK_Y, 128}, {SHOTGUN_X, SHOTGUN_Y + 1, SHOTGUN_FACING}};
        int shotgun = (int)(rnd() % 2);
        uint16_t price = (uint16_t)spec_price(shotgun ? SHOTGUN : RIFLE);
        put_player(front[shotgun].x * FIX + 64 + (int)(rnd() % 128), front[shotgun].y * FIX + 64 + (int)(rnd() % 128),
                   (uint8_t)(front[shotgun].angle - 40 + rnd() % 81));
        if (rnd() % 2 && points < price)
            points = m.points = (uint16_t)(price + rnd() % 3 * 10);
        moves = 0; /* stand still... */
        move_wakes = 12;
        fire_wakes = 2; /* ...and tap fire */
        return;
    }
    if (rnd() % 3)
    {
        Pos p = world_pos((uint8_t)(rnd() % NUM_WORLD));
        for (int tries = 0; tries < 100; tries++)
        {
            cx = (p.x >> 8) + (int)(rnd() % 17) - 8;
            cy = (p.y >> 8) + (int)(rnd() % 17) - 8;
            if (!empty_cell(cx, cy) || (cx == p.x >> 8 && cy == p.y >> 8))
                continue;
            int x = (int)(cx * FIX + 32 + rnd() % 192), y = (int)(cy * FIX + 32 + rnd() % 192);
            put_player(x, y, angle_to(p.x - x, p.y - y));
            moves = 0; /* stand still facing it... */
            move_wakes = 12;
            fire_wakes = 2; /* ...and tap fire */
            return;
        }
    }
    do
    {
        cx = 1 + (int)(rnd() % (MAP_WIDTH - 2));
        cy = 1 + (int)(rnd() % (MAP_HEIGTH - 2));
    } while (!empty_cell(cx, cy));
    put_player((int)(cx * FIX + 32 + rnd() % 192), (int)(cy * FIX + 32 + rnd() % 192), (uint8_t)rnd());
}

static void random_plan(void)
{
    if (game_state == GAME_PLAYING && teleport_every && frame % teleport_every == 0)
    {
        teleport();
        render();       /* the game redraws only when something changes: show the new spot... */
        check_frame(0); /* ...and check that picture too */
    }
    choose_buttons();
}

/* ================================================================ */
/*  The rounds test: rounds 1-15 with the player next to a zombie   */
/* ================================================================ */
/* Before every wake the player is put near the first living zombie. Each round
   starts with a shot aimed 90 degrees away from it and one at it through a
   wall, which must both miss; then the player stands 1.5 cells away facing it
   (if no spot that near has room and a clear view of it, as at a dead end or
   with another zombie in the way, farther: as far as 4 cells), and every shot
   must hit: clearing the round takes exactly as many presses as its zombies
   have health together (a brute's counts three times). With no spot at all
   for what comes next, the player waits somewhere no zombie can reach. One shot
   per press: fire is let go in between. Empty: fire is held to reload. During
   the round music fire is pressed and let go in turn, which must do nothing.
   The player never presses at a rack or the crate (with no zombie under the
   crosshair that buys a gun, which would need fewer presses). No zombie may
   bite, the runners neither. Stops once round ROUNDS_TO_CLEAR is cleared. */
#define ROUNDS_TO_CLEAR 15 /* round 5 brings the first runner and brute, 10 the boss alone, 15 both kinds again */
enum
{
    PH_AWAY,
    PH_WALL,
    PH_AIMED
};
static int phase = PH_AWAY, phase_at_wake = -1; /* -1: no shot that counts */
static uint16_t phase_round;
static int away_turn = 64, wall_tries;
static long away_shots, away_hits, wall_shots, wall_hits, wall_skips, aimed_shots, aimed_misses;
static long break_presses, break_shots, rounds_bites;
static long far_places, out_of_reach; /* spots farther than 1.5 cells; wakes spent waiting out of reach */
static uint16_t round_pic[SCR_H][SCR_W];
static int round_pic_at = -1;

static void rounds_plan(void)
{
    P2IN = 0xFF; /* no walking: the test puts the player where it wants */
    phase_at_wake = -1;
    press(0);
    if (game_state != GAME_PLAYING)
        return;
    if (round_state != ROUND_PLAYING)
    { /* the round music: press, let go, press... */
        int on = !fire_held_before;
        break_presses += on;
        press(on);
        /* (wherever you stand, the next round's zombies start more than 2 cells away: model_spawn()) */
        if (spec_offer(player.x, player.y, player.angle, gun_kind, game_back()))
        { /* nor at a rack or the crate (the next round's first press would buy) */
            put_player(START_X, START_Y, START_ANGLE);
            render();
            check_frame(0);
        }
        return;
    }
    if (round_num != phase_round)
    { /* a new round: first the two shots that must miss */
        phase_round = round_num;
        phase = PH_AWAY;
        wall_tries = 0;
    }
    /* empty: hold fire to reload (still kept 1.5 cells or more from the zombie, out of reach) */
    int reloading = gun_state == GUN_RELOAD || (gun_state == GUN_IDLE && ammo == 0);
    int alive = 0;
    for (int i = 0; i < NUM_ZOMBIES; i++)
        alive += zombie_hp[i] != 0;
    if (!alive)
    { /* the last one is sinking */
        press(reloading);
        return;
    }
    uint8_t t = 0;
    while (!zombie_hp[t])
        t++; /* the first living zombie */
    int placed = 0, k0 = (int)(rnd() % 32);
    if (phase == PH_WALL && !reloading)
        for (int n = 0; n < 32 && !placed; n++)
            for (double d = 1.5; d <= 4.0 && !placed; d += 0.5)
                placed = place_player(t, d, (k0 + n) % 32, 0, 0);
    else
        for (double d = 1.5; d <= 4.0 && !placed; d += 0.5)
        { /* 1.5 cells away, wherever there is room for it (or else farther) */
            for (int n = 0; n < 32 && !placed; n++)
                placed = place_player(t, d, (k0 + n) % 32, phase == PH_AWAY && !reloading ? away_turn : 0, 1);
            far_places += placed && d > 1.5;
        }
    int moved = placed;
    for (double d = 1.5; d <= 6.0 && !moved; d += 0.5) /* no such spot: wait out of every zombie's reach */
        for (int n = 0; n < 32 && !moved; n++)
            moved = place_player(t, d, (k0 + n) % 32, 0, -1);
    out_of_reach += moved && !placed;
    if (moved)
    {
        render();       /* show the new spot... */
        check_frame(0); /* ...and check it. aim_at_wake: what a shot now would hit */
    }
    if (reloading)
    {
        press(1);
        return;
    }
    int ready = placed && gun_state == GUN_IDLE && !fire_held_before;
    if (phase == PH_AIMED && straight_ahead(t) != 2)
        ready = 0; /* a wall's corner at the crosshair, in front of the zombie (a tight spot): not from here */
    if (phase == PH_AWAY && placed &&
        (aim_at_wake != NO_ZOMBIE || spec_offer(player.x, player.y, player.angle, gun_kind, game_back())))
    { /* some other zombie under the crosshair, or a rack or the crate ahead: no shot;
         turn the other way next time */
        away_turn = -away_turn;
        ready = 0;
    }
    if (ready && aim_at_wake == NO_ZOMBIE && spec_offer(player.x, player.y, player.angle, gun_kind, game_back()))
        ready = 0; /* (a press would buy its gun, or try the crate) */
    if (phase == PH_WALL && (!placed || aim_at_wake != NO_ZOMBIE || straight_ahead(t) != 1))
    {
        ready = 0;
        if (++wall_tries >= 40)
        { /* no such spot: give up on this probe */
            wall_skips++;
            phase = PH_AIMED;
        }
    }
    if (ready)
    {
        press(1);
        phase_at_wake = phase;
    }
    if (showcase && round_num == 6 && phase == PH_AIMED && placed && round_pic_at < 0)
    {
        memcpy(round_pic, screen, sizeof screen);
        round_pic_at = frame;
    }
}

static void rounds_after_wake(void)
{
    rounds_bites += ev.bite;
    if (!ev.shot)
        return;
    switch (phase_at_wake)
    {
    case PH_AWAY:
        away_shots++;
        away_hits += ev.hit;
        phase = PH_WALL;
        wall_tries = 0;
        break;
    case PH_WALL:
        wall_shots++;
        wall_hits += ev.hit;
        phase = PH_AIMED;
        break;
    case PH_AIMED:
        aimed_shots++;
        aimed_misses += !ev.hit;
        if (round_num <= MAX_ROUNDS)
            rounds_log[round_num].aimed++;
        break;
    default:
        break_shots++; /* fired without being asked to: only possible during the music */
        break;
    }
}

/* ================================================================ */
/*  The story: the scripted checks                                  */
/* ================================================================ */
/* From power-on: stand in the guardhouse while zombie 0 comes from its spawn
   and bites you 3 times; hold fire on the GAME OVER screen, then let go and
   press (round 1 again, zombie 0 at a spawn cell the clock picks, not near
   you); with the pistol alone, forward and back held together do nothing;
   empty the gun, click, reload; shoot a zombie behind the guardhouse
   wall, then one straight through the doorway (white flash), kill it (it
   sinks), and see the round end only after it has sunk. In round 2, with
   zombies 0 and 1 lined up straight ahead, the crosshair and the shot must
   take the nearer one; then, standing still with zombie 0 right behind you,
   its bite must show the red bars and then clear them, walls drawn again;
   with zombie 0 shut in the cell wing, no health comes back while the
   zombies' clock goes round twice (~1 s a time), then a point (full again,
   3), then no more. With zombie 0 sent far off, walk from 2.5 cells away right up to the
   guardhouse's barred window (the textured wall) and turn left and right in
   front of it: every frame must still match a full redraw. Last, the rifle
   rack: its price shows when you face it up to exactly 45 degrees off, and
   not a step past that; with the 130 points the story earned, a press there
   only makes a puzzled sound; with exactly 500 but zombie 0 in the crosshair,
   it shoots the zombie; during the round music it does nothing; in round 3,
   with exactly 500 points again, it buys the rifle (0 points left, 10 rounds,
   the rifle's own picture in hand, the labels back; the pistol on your back
   with its rounds). One rifle shot kills a zombie with
   health 2; 9 more empty it, and the reload fills it to 10. At the rack with
   the rifle a press shoots. Forward and back held together: the pistol in
   hand with its rounds, the rifle on your back (reload_sound), once a press,
   and not a step taken; again, the rifle back. A rifle shot, and forward
   and back pressed while its flash shows and held through the kick: no
   swap. The pistol swapped in and emptied by the test: holding fire starts
   its reload, and forward and back 5 wakes into it bring the rifle, at rest,
   the pistol still empty on your back; at the rifle's rack with the rifle on
   your back, no price shows and a press only clicks. Then the boathouse's
   shotgun rack, with zombies 1
   and 2 sent off to the cell wing (shut in behind its doors): with the rifle
   and the story's 60 points its
   price shows in red and a press only makes a puzzled sound; with exactly
   2500 a press buys the shotgun in place of the rifle (0 points left, 2
   rounds, its own picture, the labels back; the pistol stays on your back).
   Zombie 0 outside the boathouse
   door with health 6: the first shotgun shot takes 5, the second kills it and
   empties the gun; a press clicks, holding fire reloads it to 2. With the
   shotgun the rifle's price shows at the rifle rack again, and at the
   shotgun's rack a press shoots. At the supply crate: from each of its 4
   sides (and exactly 45 degrees off) red RANDOM GUN 950, a step past 45
   degrees, from a corner cell or on the crate the labels; a press with 70
   points only makes a puzzled sound. With exactly 950 points, three presses
   timed by the watchdog clock (% 5): 0, the crate is empty (uh_oh, the points
   gone, still the shotgun); 4, the shotgun again, its magazine full; 3, the
   rifle. With zombies 1 and 2 sent to the quay's far west end (they end up
   shut in the boathouse), everything else for sale shows its price in red
   with 0 points (two of the cell wing's doors, also exactly 45 degrees off
   and not a step past; the fast-reload machine, the chapel's doors, the
   thick-skin machine, the running, rapid-fire and spare-life machines), and
   a press at the door only makes a puzzled sound. With exactly 750 a press
   opens all four cell wing doors, and walking forward takes you through; at
   the fast-reload machine 1500 buys the fast reload, and the emptied rifle
   then reloads in 15 wakes, not 30; 1000 opens the chapel's doors and you
   walk in, up the aisle; at the thick-skin machine in the infirmary 2500
   buys the thick skin: no health at once, but it comes back up to 5, a
   point each time the clock goes round.
   Inside the chapel, facing out of its doors with
   zombie 1 straight ahead: holding both turn buttons shows the island map
   (every frame as the test draws it) and turns you not at all; a press there
   shoots and misses; letting go brings back the 3D view, the zombie in the
   crosshair. At the upgrade machine at its altar, with the rifle and 0
   points: red UPGRADE GUN 3000, and a press only makes a puzzled sound; with
   exactly 3000 a press upgrades the rifle (20 rounds, the upgrade's colors,
   the labels back); zombie 0 3 cells off with health 5: the first shot takes
   4, its flash in the upgrade's colors, the second kills it; emptied, the
   reload fills it to 20. Forward and back put the upgraded rifle on your
   back (the empty pistol in hand, not upgraded); at the crate with exactly
   950 points a press timed for 3 brings it back to your hands, still
   upgraded, its magazine full, the pistol on your back again. At the crate
   with the upgraded rifle (7 rounds left)
   and exactly 950 points, three more presses timed by the clock: 3, the rifle
   again, still upgraded, 20 rounds; 1, the submachine gun, no longer
   upgraded (24 rounds), and the machine shows its price again; fire held for
   23 wakes at zombie 0 (health 3) through the guardhouse door, zombie 1
   behind it, fires 5 shots, 5 wakes apart: the first 3 kill zombie 0 alone,
   the last 2 hit zombie 1; 2, the harpoon gun (3 rounds), and with
   zombie 1 (health 8) and zombie 0 (health 4) lined up straight ahead, one
   harpoon goes through both. Then the three other machines: walking forward, every
   wake takes you 40 (x256 cells) further; at the watch tower's machine 1500
   buys running faster, and the same walk is 60 a wake; beside the
   fast-reload machine 2500 buys rapid fire, and three presses fire the harpoon gun 4 wakes
   apart (the flash 1 wake, the kick 2), not 9; at the end of the mess wing
   2000 buys a
   spare life, and bitten with 1 HP left you are back up with full health
   (5, with the thick skin; hurt_sound, then buy_sound), no GAME OVER, its
   price showing again. Each upgrade bought from a machine (the fast reload
   and the thick skin before, these three now) lights its symbol in the HUD
   in its machine's color (a bolt, a shield, a boot, a muzzle flash, a
   heart); the spare life's goes dim again once it is used up. Then
   the power-ups, on the quay below the lighthouse point, zombie 0 sinking out
   of sight 2 cells ahead, the clock as the game wakes (% 15) set by the
   test: 3, nothing drops; 0, a gold crate lies in its place (full ammo), and
   walking onto it refills the harpoon gun (1 -> 3) and the pistol on your
   back (0 -> 6); zombie 2 sinking out at
   0 while that boost runs leaves nothing; its last second gone, it is over.
   1: double points, DOUBLE POINTS 30 in yellow; a harpoon that hits zombie 2
   (health 7) earns 20, the one that kills it 120, and the label counts the
   seconds down. 2: one-shot kills, ONE-SHOT KILLS 30; one harpoon kills
   zombie 2 with health 9 (60 points). Last, every zombie dead and gone, a
   power-up lying there keeps the round going, and the round ends in the
   wake it goes. Then the zombie kinds, each round reached from the one before with
   every zombie gone: round 5, all 5 zombies: a brute with 3 x the health,
   three ordinary zombies and a runner; the brute and the runner walking up the
   lighthouse point, every clock step the brute 4 closer and the runner
   12; round 10, the boss fight: the boss alone, with a brute's health (3 x 2)
   and no runner; 6 cells off, in the darkness past BOSS_SIGHT, not a pixel of
   it shows (in its place black, as tall as a wall BOSS_SIGHT away in every
   column), and 5 1/4 cells off it shows in the darkest fog; walking up the
   lighthouse point 12 closer every clock step (a runner's speed), in its own colors;
   round 15, a brute, three ordinary zombies and a runner side by side, each
   in its own colors; round 30, the boss alone again (where 5 zombies would
   come); round 435, the brute's health stopped at 255 (3 x 87 would be 261),
   and in the round
   music before it forward and back pressed twice: the guns change places and
   back, without a sound, and the music plays to its end. Then, bitten to
   death, GAME OVER shows the points, and the restart gives you RESTART_POINTS
   points (the game's setting) and takes the harpoon gun, the pistol's place
   on your back, the open doors and the upgrades away (every HUD symbol dim,
   full health 3 again);
   with the pistol and 0
   points (the test takes the rest),
   straight from the rifle's rack to the shotgun's, each shows its own price
   in red. Last, a GAME OVER screen
   with the biggest numbers it can show: round 65535 and 65535 points (where
   points stop). */
enum
{
    S_COME,
    S_BITES,
    S_HOLD,
    S_LETGO,
    S_RESTART,
    S_KEEP,
    S_NO_SWAP,
    S_TURN,
    S_EMPTY,
    S_CLICK,
    S_RELOAD,
    S_WALL_SET,
    S_WALL_SHOT,
    S_DOOR_SET,
    S_DOOR_SHOT,
    S_FLASH,
    S_KILL,
    S_SINK,
    S_NEXT,
    S_LINEUP,
    S_LINEUP_SHOT,
    S_BEHIND,
    S_REGEN,
    S_WINDOW,
    S_RACK_POOR,
    S_RACK_AIM,
    S_RACK_BUY,
    S_RIFLE_KILL,
    S_RIFLE_EMPTY,
    S_RIFLE_RACK,
    S_SWAP,
    S_SWAP_KICK,
    S_SWAP_RELOAD,
    S_RACK_CARRIED,
    S_SHOTGUN_POOR,
    S_SHOTGUN_BUY,
    S_SHOTGUN_KILL,
    S_SHOTGUN_EMPTY,
    S_SHOTGUN_RACK,
    S_CRATE_POOR,
    S_CRATE_NOTHING,
    S_CRATE_SAME,
    S_CRATE_RIFLE,
    S_DOORS_POOR,
    S_DOORS_BUY,
    S_RELOAD_BUY,
    S_FAST_RELOAD,
    S_LIGHT_BUY,
    S_SKIN_BUY,
    S_SKIN_REGEN,
    S_MAP,
    S_PAP_POOR,
    S_PAP_BUY,
    S_PAP_KILL,
    S_PAP_RELOAD,
    S_CRATE_BACK,
    S_CRATE_KEEP,
    S_CRATE_SMG,
    S_SMG_FIRE,
    S_CRATE_HARPOON,
    S_HARPOON,
    S_WALK,
    S_RUN_BUY,
    S_RUN,
    S_RAPID_BUY,
    S_RAPID,
    S_LIFE_BUY,
    S_LIFE,
    S_POWER,
    S_KINDS,
    S_DEATH,
    S_DONE
};
static int story = S_COME, story_wakes;
#define MAX_NOTES 110
static char notes[MAX_NOTES][512];
static int n_notes;
static long came_frame = -1, came_ticks, story_bite_frame[8];
static int story_bites, door_seen, story_shots, hold_wakes, reload_wakes, flash_white_frames;
static double flash_white_min; /* the least white share of zombie 0 while it flashed */
static int sink_last_top, sink_moves, sink_steps;
static int on_dead_zombie, dead_wakes, dead_bites; /* S_NEXT: standing on dead zombie 0 */
static int behind_set;                             /* S_BEHIND: the scene is set */
/* the steps with two guns: wakes since the step's scene was set; swaps seen; the pistol's rounds when
   the rifle was bought; where you stood; how each part went */
static int sw, swap_count, swap_ammo, swap_moved, swap_first, swap_second, kick_shot, kick_flash;
static int swap_reload_wakes, reload_first, reload_swap_ok, carried_click, crate_back_swap;
static int16_t swap_x, swap_y;
static long behind_bite = -1;                      /* S_BEHIND: the frame of the bite */
static int regen_ticks;  /* S_BEHIND .. S_REGEN, S_SKIN_REGEN: times the zombies' clock went round since the bite (the buy) */
static int regen_heals;  /* ...bit k: a point of health came back the (k + 1)th time */
static int regen_bites;  /* ...bites since */
static int window_set;                             /* S_WINDOW: the scene is set */
static long window_problems, window_tall0;         /* S_WINDOW: the counts as it began */
static int hurt_pic_done, flash_pic_done, sink_pic_done, reload_pic_done;
static int rack_set;               /* the rack steps: how far the step got (0: the scene isn't set) */
static int rack_ok, rack_ammo;     /* ...what it found as it set the scene, and the ammo then */
static int rack_edges;             /* S_RACK_POOR: the edge angles whose label row was right (of 4) */
static int break_ok;               /* S_RACK_BUY: the press during the round music did nothing */
static int shotgun_first;          /* S_SHOTGUN_KILL: the first shot did what it should */
static int story_clicks;           /* S_SHOTGUN_EMPTY: dry-fire clicks */
static int over_at = -1;           /* S_DEATH: story_wakes at the game over */
static unsigned over_points;       /* ...the points then */
static long rack_over_errors;      /* ...and over_errors then */
static int crate_sides;            /* S_CRATE_POOR: the spots whose label row was right (of 9) */
static int kinds_wakes;            /* S_KINDS: wakes the runner and the brute have walked */
static int kinds_steps_ok;         /* ...in which each moved exactly its kind's steps toward you */
static int kinds_steps;            /* ...the clock steps in them */
static int kinds_r15;              /* ...round 15 started with the kinds and health the spec gives */
static int tune_r15;               /* ...after the round music, played to its end */
static Pos kinds_prev[NUM_ZOMBIES];
static uint8_t kinds_clock;        /* ...and clock_used before that wake */
static long boss_px;               /* ...the boss's pixels in its violet coat and trousers (zombie_pixels()) */
/* ...round 10, then the growl: the boss held in one spot (put back before every wake: it never comes to
   bite) 1 1/2 cells behind you, in front of you, 2 1/4 cells behind you, then past the side of the
   screen (rack_set 24 .. 27); in each scene: */
static int growl_wakes;            /* wakes */
static int growl_quiet;            /* ...that drew the 3D view with nothing playing as they woke */
static int growl_missed;           /* ...of those, with no growl */
static int growl_n, growl_kind;    /* growls; the model's case of the last (ev.growl: 1 behind, 2 to the side) */
static int growl_wrong;            /* ...said with a sound playing as the wake began, or with another sound */
static int growl_first;            /* the first quiet wake that drew the 3D view growled */
static long growl_at[2];           /* the clock (ticks) as the first two growls came */
static int growl_front_n, growl_front_quiet; /* rack_set 25 (in front of you): its growls and quiet wakes */
static int reward_kind, reward_boost, reward_roll; /* ...then its reward: the kind due (the clock % 3 + 1),
                                                       the boost running, the clock % 15 */
#define GROWL_WAKES 600 /* a growl scene gives up after this many wakes */
static void growl_scene(int scene)
{
    rack_set = scene;
    growl_wakes = growl_quiet = growl_missed = growl_n = growl_kind = growl_wrong = growl_first = 0;
    growl_at[0] = growl_at[1] = 0;
}
static int music_sw = -1;          /* ...the round music before round 435: wakes since the first swap press */
static int music_swaps, music_quiet_ok = 1, music_hand, music_back; /* ...swaps, each silent; the guns before */
static int sale_spots;             /* S_DOORS_POOR: the spots whose label row was right (of 11) */
#define WALK_WAKES 16              /* S_WALK, S_RUN: wakes walking forward */
static int walk_ok, walk_x, walk_y; /* ...in which the step was right; where you were */
static int rapid_wakes, rapid_n, rapid_flash, rapid_recoil; /* S_RAPID: wakes, shots, frames flash, kicked */
static int rapid_at[4];             /* ...the wakes the shots came in */
/* Are zombies from .. to - 1 all of kind k, with health hp? (the kinds scenes) */
static int zombies_are(int from, int to, int k, int hp)
{
    for (int i = from; i < to; i++)
        if (zombie_kind((uint8_t)i) != k || zombie_hp[i] != hp)
            return 0;
    return 1;
}

/* S_POWER, in phases: zombie 0 sinks out of sight at the drop spot with the clock giving 3 (nothing),
   0 (full ammo), then taken; zombie 2 sinks out during the boost; the boost's end; 1 (double
   points), taken, two hits, the label counting down, the end; 2 (one-shot kills), taken, a kill,
   the end; with every zombie gone, 0 again, the round held, the end; then, the round music
   playing, a double-points boost: its count with nothing else moving */
enum
{
    PW_NONE,
    PW_AMMO,
    PW_AMMO_TAKE,
    PW_ONE,
    PW_AMMO_END,
    PW_DOUBLE,
    PW_DOUBLE_TAKE,
    PW_DOUBLE_SHOOT,
    PW_COUNT,
    PW_DOUBLE_END,
    PW_KILLS,
    PW_KILLS_TAKE,
    PW_KILLS_SHOOT,
    PW_KILLS_END,
    PW_HOLD,
    PW_HOLD_END,
    PW_QUIET
};
static int pw;                      /* S_POWER: the phase */
static int pw_first, pw_from;       /* ...the first double-points hit was right; PW_COUNT: the seconds then */
static int held_round;              /* PW_HOLD: wakes the round stayed on with only the power-up there */
/* S_POWER: on the quay below the lighthouse point, facing north (-x) up it; the power-ups drop 2 cells ahead */
#define POWER_SPOT_X AT(21)
#define POWER_SPOT_Y AT(22)
#define DROP_X AT(19)
#define DROP_Y AT(22)
static int buy_ok;                 /* S_DOORS_BUY, S_LIGHT_BUY: the press bought what it should */
static int walk_wakes;             /* ...wakes walked forward since */
static int hp_before;              /* the machines: health before the press */
static int pap_first;              /* S_PAP_KILL: the first shot did what it should */
#define SMG_HOLD 23                /* S_SMG_FIRE: wakes fire is held */
static int smg_wakes, smg_shots, smg_hits, smg_kills, smg_auto; /* S_SMG_FIRE: what holding fire did */
static int smg_shot_at[8];         /* ...the wakes its first 8 shots came in */
#define MAP_WAKES 20               /* S_MAP: wakes holding both turn buttons */
static int map_wakes, map_aimed, map_still, map_shot; /* S_MAP: how far it got, and what it found */
static int map_x, map_y;
static long map_frames0, map_errors0, map_dots0;
/* Where the crate steps stand: at the back of the cell west of the crate (1.3 cells from it), facing it (+x) */
#define CRATE_SPOT_X ((CRATE_X - 1) * FIX + 48)
#define CRATE_SPOT_Y AT(CRATE_Y)
/* S_KINDS: on the quay, facing north (-x) up the lighthouse point's open ground (x 15 .. 22, y 20 .. 24) */
#define KINDS_SPOT_X AT(22)
#define KINDS_SPOT_Y AT(22)

/* Zombie i drawn alone against the walls of the frame checked last
   (true_wall), with the gun lowered, as aim_oracle() draws it: how many
   pixels it paints (0: hidden, behind a wall or a boss fight's darkness);
   and, unless NULL, *clothes: how many of them are in the boss's coat and
   trousers (colors 13-20) at any fog step, and coat[f]: in its violet coat
   and the coat's light (15, 16) at fog step f. Leaves the screen, the column
   cache and painted[] as they were. */
static long zombie_pixels(uint8_t i, long *clothes, long coat[4])
{
    static uint16_t kept_screen[SCR_H][SCR_W];
    static uint8_t kept_painted[SCR_H][SCR_W], kept_wall[NUM_COLS];
    uint8_t gun = gun_state;
    memcpy(kept_screen, screen, sizeof screen);
    memcpy(kept_painted, painted, sizeof painted);
    memcpy(kept_wall, last_wall, sizeof kept_wall);
    gun_state = GUN_RELOAD; /* the gun lowered: nothing in front */
    memcpy(last_wall, true_wall, sizeof true_wall);
    memset(painted, 0, sizeof painted);
    draw_sprite(zombie_pos[i].x, zombie_pos[i].y, spec_world_look(i), spec_texels(i), zombie_fx(i), 0);
    spi_flush();
    long n = 0;
    if (clothes)
        *clothes = coat[0] = coat[1] = coat[2] = coat[3] = 0;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
        {
            int dressed = 0;
            n += painted[y][x];
            for (int k = 13; clothes && painted[y][x] && k <= 20; k++)
                for (uint8_t f = 0; f <= 3; f++)
                    if (screen[y][x] == darken(spec_look(BOSS)->palette[k], f))
                    {
                        dressed = 1;
                        if (k == 15 || k == 16)
                            coat[f]++;
                    }
            if (clothes)
                *clothes += dressed;
        }
    gun_state = gun;
    memcpy(screen, kept_screen, sizeof screen);
    memcpy(painted, kept_painted, sizeof painted);
    memcpy(last_wall, kept_wall, sizeof kept_wall);
    clear_problems();
    return n;
}

/* Where the rack steps stand: in the cell in front of the rack, 0.98 cells from it, facing it (the rifle's
   from +x, angle 128) */
#define RACK_SPOT_X ((RACK_X + 1) * FIX + 250)
#define RACK_SPOT_Y (RACK_Y * FIX + FIX / 2)
#define SHOTGUN_SPOT_X (SHOTGUN_X * FIX + FIX / 2) /* the same in front of the shotgun's rack, from +y */
#define SHOTGUN_SPOT_Y ((SHOTGUN_Y + 1) * FIX + 250)

static void note(int ok, const char *fmt, ...)
{
    va_list ap;
    if (n_notes >= MAX_NOTES)
        return;
    int k = snprintf(notes[n_notes], sizeof notes[0], "%s ", ok ? "  [ok]  " : "  [FAIL]");
    va_start(ap, fmt);
    vsnprintf(notes[n_notes] + k, sizeof notes[0] - k, fmt, ap);
    va_end(ap);
    n_notes++;
    if (!ok)
    {
        story_errors++;
        printf("  frame %d: story: %s\n", frame, notes[n_notes - 1] + k);
        describe_frame();
    }
}

/* Everything the frame checks count as wrong in the 3D view, all together */
static long view_problems(void)
{
    return bad_frames + unpainted_frames + state_frames + column_errors + ray_errors + occlusion_errors +
           depth_errors + view_blink_errors + gun_errors + behind_gun_errors;
}
#define WINDOW_WAKES 60 /* S_WINDOW: 20 wakes walking, 12 turning left, 24 right, 4 standing */

/* S_REGEN, S_SKIN_REGEN: the clock's times round so far, '+' where a point of health came back */
static const char *heal_pattern(void)
{
    static char text[16];
    int k = 0;
    for (; k < regen_ticks && k < 15; k++)
        text[k] = regen_heals >> k & 1 ? '+' : '-';
    text[k] = 0;
    return text;
}

/* ...one more wake of them */
static void count_heals(void)
{
    regen_bites += ev.bite;
    if (ev.second && regen_ticks < 15)
        regen_heals |= ev.healed << regen_ticks++;
}

static void story_next(int step)
{
    story = step;
    story_wakes = 0;
    rack_set = 0;
}

/* Does the label row of the picture just checked say prompt in color (NULL:
   ROUND, HEALTH and AMMO)? */
static int label_row_says(const char *prompt, uint16_t color)
{
    static uint16_t img[SCR_H][SCR_W];
    label_row_into(img, prompt, color);
    for (int y = BAR_Y + 2; y < BAR_Y + 10; y++)
        for (int x = 0; x < SCR_W; x++)
            if (inc_screen[y][x] != img[y][x])
                return 0;
    return 1;
}

/* Does the HUD of the picture just checked show PTS pts and the upgrade
   symbols `own` lit (bit j: hud_perks[j]: the bolt, shield, boot, muzzle
   flash and heart), the others dim? */
static int hud_says(unsigned pts, int own)
{
    static uint16_t img[SCR_H][SCR_W];
    hud_into(img, pts, own);
    for (int y = 0; y < HUD_H; y++)
        for (int x = 0; x < SCR_W; x++)
            if (inc_screen[y][x] != img[y][x])
                return 0;
    return 1;
}

/* Pixels of the picture just checked that don't show picture s, twice as
   big, with its top-left corner at (x0, the 3D view's row y0) */
static long picture_off(const Sprite *s, int x0, int y0)
{
    long off = 0;
    for (int py = 0; py < s->height; py++)
        for (int px = 0; px < s->width; px++)
        {
            uint8_t idx = s->mask[py * s->width + px];
            if (idx == 0 || idx >= s->palette_size)
                continue;
            for (int d = 0; d < 4; d++)
            {
                int x = x0 + 2 * px + d % 2, y = y0 + 2 * py + d / 2;
                off += y >= 0 && y < VIEW_H && inc_screen[VIEW_Y + y][x] != s->palette[idx];
            }
        }
    return off;
}

/* ...that don't show gun `gun` at rest as the spec draws it (up: upgraded):
   a bought gun's picture, 2 * RIFLE_RAISE px higher, or the pistol's own */
static long gun_off(int gun, int up)
{
    return picture_off(gun_at_rest(gun, up), GUN_SPRITE_COL,
                       GUN_SPRITE_ROW - (gun != PISTOL ? 2 * RIFLE_RAISE : 0));
}

/* ...that don't show gun `gun`'s muzzle flash (up: in the upgrade's colors) */
static long flash_off(int gun, int up)
{
    return picture_off(up ? &upgraded_flash : &gunshot_sprite, GUNSHOT_SPRITE_COL,
                       GUNSHOT_SPRITE_ROW - (gun != PISTOL ? 2 * RIFLE_RAISE : 0));
}

/* Pixels of the picture just checked in a power-up's gold (its colors glow:
   the same at any distance, and nothing else on the island has them) */
static long gold_px(void)
{
    long n = 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < SCR_W; x++)
            for (int k = 5; k <= 7; k++)
                n += inc_screen[VIEW_Y + y][x] == pickup_sprite.palette[k];
    return n;
}

static void power_next(int phase)
{
    pw = phase;
    rack_set = 0;
    story_wakes = 0; /* (each phase gets its own wakes) */
}

/* S_POWER, before each wake (the clock already says what the wake will see) */
static void power_plan(void)
{
    int roll = wdt_ticks % SPEC_ROLL; /* what a zombie sinking out in the next wake rolls */
    int idle = gun_state == GUN_IDLE && !fire_held_before;
    switch (pw)
    {
    case PW_NONE:
    case PW_AMMO:
    case PW_DOUBLE:
    case PW_KILLS:
    case PW_HOLD:
    { /* you 2 cells from the drop spot facing it; zombie 0, dead, there sinks out of sight in the next
         wake, with the clock giving 3, 0, 1, 2 or 0; no power-up about (PW_HOLD: every zombie dead) */
        int want = pw == PW_NONE ? 3 : pw == PW_DOUBLE ? 1 : pw == PW_KILLS ? 2 : 0;
        if (rack_set || power || roll != want || zombie_sink[1] || zombie_sink[2])
            break;
        put_player(POWER_SPOT_X, POWER_SPOT_Y, 128);
        put_zombie(0, DROP_X, DROP_Y, 0);
        zombie_flash[0] = m.flash[0] = 0;
        zombie_sink[0] = m.sink[0] = 1;
        for (uint8_t i = 1; i < NUM_ZOMBIES; i++)
            if (zombie_hp[i]) /* the living ones off to the chapel (PW_HOLD: dead too) */
                put_zombie(i, AT(1 + i), AT(17), pw == PW_HOLD ? 0 : zombie_hp[i]);
        render();
        check_frame(0);
        rack_set = 1;
        break;
    }
    case PW_AMMO_TAKE:
    case PW_DOUBLE_TAKE:
    case PW_KILLS_TAKE: /* step onto it (the harpoon gun down to 1 round first: the refill shows) */
        if (rack_set || !idle)
            break;
        if (pw == PW_AMMO_TAKE)
            ammo = m.ammo = 1;
        put_player(DROP_X + FIX / 4, DROP_Y, 128);
        render();
        check_frame(0);
        rack_set = 1;
        break;
    case PW_ONE: /* zombie 2, dead, a cell from it sinks out of sight in the next wake, the clock giving 0 */
        if (rack_set || roll != 0)
            break;
        put_zombie(2, AT(19), AT(23), 0);
        zombie_flash[2] = m.flash[2] = 0;
        zombie_sink[2] = m.sink[2] = 1;
        render();
        check_frame(0);
        rack_set = 1;
        break;
    case PW_AMMO_END:
    case PW_DOUBLE_END:
    case PW_KILLS_END:
    case PW_HOLD_END: /* (zombie 2 done sinking first: it sank out while the boost ran) its last second */
        if (rack_set || zombie_sink[2])
            break;
        power_time = m.power_time = 1;
        render();
        check_frame(0);
        rack_set = 1;
        break;
    case PW_DOUBLE_SHOOT:
    case PW_KILLS_SHOOT: /* zombie 2 straight ahead, 1.25 cells off, health 7 (or 9); 0 points */
        if (!rack_set && idle)
        {
            put_zombie(2, AT(18), AT(22), pw == PW_DOUBLE_SHOOT ? 7 : 9);
            zombie_flash[2] = m.flash[2] = zombie_sink[2] = m.sink[2] = 0;
            points = m.points = 0;
            render();
            check_frame(0);
            rack_ok = aim_at_wake == 2 && aim_all_at_wake == 4 && ammo == (pw == PW_DOUBLE_SHOOT ? 3 : 1);
            pw_first = 0;
            rack_set = 1;
        }
        press(rack_set && idle);
        break;
    case PW_COUNT: /* wait for the next second */
        if (!rack_set)
        {
            pw_from = power_time;
            rack_set = 1;
        }
        break;
    case PW_QUIET: /* the round music has begun, every zombie gone: a double-points boost, as if just
                      taken (the music, 386 ticks, outlasts the 256 to the next second) */
        if (rack_set || round_state != ROUND_MUSIC)
            break;
        power = m.power = POWER_DOUBLE;
        power_time = m.power_time = SPEC_BOOST_SECONDS;
        render();
        check_frame(0);
        pw_from = power_time;
        rack_set = 1;
        break;
    }
}

/* S_POWER, after each wake */
static void power_after_wake(void)
{
    char row[32];
    if (!rack_set)
        return;
    int r = (int)((uint8_t)ticks_seen % SPEC_ROLL); /* the clock (% 15) as the game woke */
    switch (pw)
    {
    case PW_NONE:
        note(ev.rolls == 1 && !ev.drop && !power && !zombie_sink[0] && r == 3,
             "on the open ground, zombie 0 (dead) sank out of sight 2 cells ahead with the clock at %d (%% 15 ="
             " %d): it rolled for a power-up, and nothing dropped",
             (int)(uint8_t)ticks_seen, r);
        power_next(PW_AMMO);
        break;
    case PW_AMMO:
    {
        long gold = gold_px();
        note(ev.rolls == 1 && ev.drop == POWER_AMMO && power == (SPEC_LYING | POWER_AMMO) &&
                 power_time == SPEC_PICKUP_SECONDS && gold > 50 && round_state == ROUND_PLAYING &&
                 label_row_says(NULL, 0),
             "again, the clock at %d (%% 15 = %d): a power-up in its place, full ammo, for %d seconds: a"
             " little crate in gold on the ground 2 cells ahead (%ld gold pixels), the labels as they were",
             (int)(uint8_t)ticks_seen, r, power_time, gold);
        if (showcase)
            save_png("drop_frame.png", inc_screen);
        power_next(PW_AMMO_TAKE);
        break;
    }
    case PW_AMMO_TAKE:
        note(ev.pickup == POWER_AMMO && power == POWER_AMMO && power_time == SPEC_BOOST_SECONDS && ammo == 3 &&
                 n_said == 1 && said_this_wake(buy_sound) && gold_px() == 0 && label_row_says(NULL, 0) &&
                 other_gun == PISTOL && other_ammo == MAG_SIZE,
             "the harpoon gun down to 1 round, stepping onto the power-up took it (buy_sound): AMMO %d, a"
             " full magazine, and the empty pistol on your back full too (%d); the crate gone; no other"
             " power-up for %d seconds",
             ammo, other_ammo, power_time);
        power_next(PW_ONE);
        break;
    case PW_ONE:
        note(!ev.rolls && !ev.drop && power == POWER_AMMO && !zombie_sink[2] && r == 0 && gold_px() == 0,
             "zombie 2 (dead) sank out of sight a cell away with the clock at %d (%% 15 = 0) while those"
             " seconds ran: no roll, nothing dropped",
             (int)(uint8_t)ticks_seen);
        power_next(PW_AMMO_END);
        break;
    case PW_AMMO_END:
    case PW_DOUBLE_END:
    case PW_KILLS_END:
        if (!ev.expired)
            break;
        note(!power && !power_time && label_row_says(NULL, 0) && !ev.round_end,
             "the %s power-up's last second (the test left it 1) went with the zombies' clock going round:"
             " power 0, the labels back",
             pw == PW_AMMO_END ? "full-ammo" : pw == PW_DOUBLE_END ? "double-points" : "one-shot-kills");
        power_next(pw == PW_AMMO_END ? PW_DOUBLE : pw == PW_DOUBLE_END ? PW_KILLS : PW_HOLD);
        break;
    case PW_DOUBLE:
    case PW_KILLS:
        if (ev.drop == (pw == PW_DOUBLE ? POWER_DOUBLE : POWER_KILLS) && r == ev.drop - 1)
            power_next(pw + 1); /* (the take's note says it) */
        else
        {
            note(0, "zombie 0 sank out with the clock %% 15 at %d: dropped %d (power %#x)", r, ev.drop, power);
            story_next(S_KINDS);
        }
        break;
    case PW_DOUBLE_TAKE:
    case PW_KILLS_TAKE:
    {
        int kind = pw == PW_DOUBLE_TAKE ? POWER_DOUBLE : POWER_KILLS;
        snprintf(row, sizeof row, kind == POWER_DOUBLE ? "DOUBLE POINTS %d" : "ONE-SHOT KILLS %d",
                 SPEC_BOOST_SECONDS);
        note(ev.pickup == kind && power == kind && power_time == SPEC_BOOST_SECONDS && n_said == 1 &&
                 said_this_wake(buy_sound) && ammo == (kind == POWER_DOUBLE ? 3 : 1) &&
                 label_row_says(row, COLOR_YELLOW),
             "with the clock at %% 15 = %d the power-up was %s; stepping onto it took it (buy_sound), and the"
             " label row says %s in yellow",
             kind - 1, kind == POWER_DOUBLE ? "double points" : "one-shot kills", row);
        if (showcase && kind == POWER_DOUBLE)
            save_png("boost_frame.png", inc_screen);
        power_next(pw + 1);
        break;
    }
    case PW_DOUBLE_SHOOT:
        if (!ev.shot)
            break;
        if (!pw_first)
        {
            pw_first = 1 + (ev.hit && ev.struck == 1 && !ev.kill && ev.damage == 6 && zombie_hp[2] == 1 &&
                            points == 2 * POINTS_HIT);
            break;
        }
        note(rack_ok && pw_first == 2 && ev.kill == 1 && ev.struck == 1 && ev.damage == 1 && !zombie_hp[2] &&
                 zombie_sink[2] == SINK_WAKES && points == 2 * POINTS_HIT + 2 * (POINTS_HIT + POINTS_KILL) &&
                 ammo == 1,
             "double points, zombie 2 straight ahead with health 7: the first harpoon took 6 for 20 points"
             " (10, twice), the second killed it for 120 more (60, twice): %u in all, AMMO %d",
             (unsigned)points, ammo);
        power_next(PW_COUNT);
        break;
    case PW_COUNT:
        if (power_time != pw_from - 1)
            break;
        snprintf(row, sizeof row, "DOUBLE POINTS %d", power_time);
        note(power == POWER_DOUBLE && label_row_says(row, COLOR_YELLOW),
             "a second later the label row counts it down: %s", row);
        power_next(PW_DOUBLE_END);
        break;
    case PW_KILLS_SHOOT:
        if (!ev.shot)
            break;
        note(rack_ok && ev.kill == 1 && ev.struck == 1 && ev.damage == 9 && !zombie_hp[2] &&
                 zombie_sink[2] == SINK_WAKES && points == POINTS_HIT + POINTS_KILL && !ammo,
             "one-shot kills, zombie 2 straight ahead with health 9: one harpoon (6 damage) killed it, all"
             " 9 gone, for %u points (no doubling now), AMMO %d",
             (unsigned)points, ammo);
        power_next(PW_KILLS_END);
        break;
    case PW_HOLD:
        if (rack_set == 1)
        { /* the drop's wake */
            pw_first = ev.drop == POWER_AMMO && power == (SPEC_LYING | POWER_AMMO) && r == 0 && !ev.round_end;
            for (int i = 0; i < NUM_ZOMBIES; i++)
                pw_first &= !zombie_hp[i] && !zombie_sink[i];
            held_round = 0;
            rack_set = 2;
            break;
        }
        held_round += round_state == ROUND_PLAYING;
        if (power_time == SPEC_PICKUP_SECONDS - 1 || round_state != ROUND_PLAYING)
        {
            note(pw_first && round_state == ROUND_PLAYING && held_round > 0,
                 "every zombie dead and gone, zombie 0 left a power-up as it sank out of sight: the round went"
                 " on, %d wakes, a second gone (%d left)",
                 held_round, power_time);
            power_next(PW_HOLD_END);
        }
        break;
    case PW_HOLD_END:
        if (!ev.expired)
            break;
        note(ev.round_end && round_state == ROUND_BREAK && !power && gold_px() == 0,
             "its last second gone, the round ended in that same wake (the round music next)");
        power_next(PW_QUIET);
        break;
    case PW_QUIET:
    {
        if (power_time == pw_from)
            break; /* (the second hasn't gone yet) */
        int still = round_state == ROUND_MUSIC && !ev.round_start && !n_said && gun_state == GUN_IDLE &&
                    !hurt_left() && player.x == POWER_SPOT_X && player.y == POWER_SPOT_Y;
        for (int i = 0; i < NUM_ZOMBIES; i++)
            still &= !zombie_hp[i] && !zombie_sink[i];
        snprintf(row, sizeof row, "DOUBLE POINTS %d", power_time);
        note(still && power == POWER_DOUBLE && power_time == pw_from - 1 && wake_pixels > 0 &&
                 label_row_says(row, COLOR_YELLOW),
             "a double-points boost in the round music, every zombie gone, you standing still: a second"
             " later the count alone made the game redraw (%ld pixels sent), the label row saying %s",
             wake_pixels, row);
        power = m.power = 0; /* (the boost done with: the labels back) */
        power_time = m.power_time = 0;
        render();
        check_frame(0);
        story_next(S_KINDS);
        break;
    }
    }
}

static void story_after_wake(void)
{
    story_wakes++;
    if (story != S_DONE && story_wakes > 1500)
    {
        note(0, "step %d never finished", story);
        story_next(S_DONE);
        return;
    }
    switch (story)
    {
    case S_COME: /* stand still: zombie 0 walks from its spawn into the guardhouse */
        if (zombie_pos[0].x >> 8 == 5 && zombie_pos[0].y >> 8 == 4)
            door_seen = 1;
        if (came_frame < 0 && in_bite_range(0))
        {
            came_frame = frame;
            came_ticks = ticks_seen;
        }
        if (ev.bite)
        {
            note(came_frame == frame && door_seen,
                 "zombie 0 came from its spawn (8.5, 4.5) through the doorway to you at (3.5, 4.5) in %ld"
                 " wakes (%.1f s), and bit as it got there",
                 came_frame, came_ticks / 244.14);
            story_bites = 1;
            story_bite_frame[0] = frame;
            story_next(S_BITES);
        }
        break;
    case S_BITES:
        if (bars_seen && !hurt_pic_done && showcase)
        {
            save_png("hurt_frame.png", inc_screen);
            hurt_pic_done = 1;
        }
        if (ev.bite)
        {
            if (story_bites < 8)
                story_bite_frame[story_bites] = frame;
            story_bites++;
        }
        if (ev.game_over)
        {
            int gaps_ok = 1;
            for (int k = 1; k < story_bites && k < 8; k++)
                gaps_ok &= story_bite_frame[k] - story_bite_frame[k - 1] == BITE_COOLDOWN;
            note(story_bites == MAX_HP && gaps_ok && said_this_wake(game_over_sound) && player_hp == 0,
                 "%d bites, %d wakes apart (%.2f s), each -1 HP with hurt_sound; GAME OVER after the 3rd,"
                 " with game_over_sound",
                 story_bites, BITE_COOLDOWN,
                 bite_gaps ? bite_gap_ticks / (double)bite_gaps / 244.14 : 0.0);
            if (showcase)
                save_png("game_over.png", screen);
            story_next(S_HOLD);
        }
        break;
    case S_HOLD: /* fire held on the GAME OVER screen */
        if (game_state != GAME_OVER)
        {
            note(0, "holding fire on the GAME OVER screen restarted the game");
            story_next(S_DONE);
        }
        else if (story_wakes >= 40)
            story_next(S_LETGO);
        break;
    case S_LETGO:
        if (game_state != GAME_OVER)
        {
            note(0, "letting go of fire restarted the game");
            story_next(S_DONE);
        }
        else if (story_wakes >= 3)
        {
            note(!fire_held_before, "fire held for 40 wakes on the GAME OVER screen: no restart");
            story_next(S_RESTART);
        }
        break;
    case S_RESTART: /* pressed: back to round 1 */
    {
        int k = spawn_at(zombie_pos[0]);
        note(game_state == GAME_PLAYING && round_num == 1 && player_hp == MAX_HP && ammo == MAG_SIZE &&
                 player.x == START_X && player.y == START_Y && player.angle == START_ANGLE &&
                 gun_state == GUN_IDLE && zombie_hp[0] == 1 && !zombie_hp[1] && !zombie_hp[2] && k >= 0 &&
                 !spawn_near(k, START_X, START_Y) && other_gun == NO_GUN && points == RESTART_POINTS,
             "let go + press: round 1, HP %d, ammo %d, %u points (RESTART_POINTS), back in the guardhouse"
             " with the pistol alone; zombie 0 at spawn cell %d of 7, (%d, %d), as the clock (%d) picked",
             player_hp, ammo, (unsigned)points, k + 1, k >= 0 ? spec_spawn[k][0] : -1,
             k >= 0 ? spec_spawn[k][1] : -1, (int)(uint8_t)ticks_seen);
        points = m.points = 0; /* the story counts the points it earns from 0 (the rifle rack wants 130) */
        render();               /* (the HUD shows them: the game draws them only when a wake changes them) */
        check_frame(0);
        story_next(S_KEEP);
        break;
    }
    case S_KEEP: /* the restarting press, still held: no shot */
        if (ev.shot)
        {
            note(0, "the press that restarted the game fired a shot");
            story_next(S_DONE);
        }
        else if (story_wakes >= 20)
        {
            note(ammo == MAG_SIZE && gun_state == GUN_IDLE,
                 "the restarting press, held for 20 more wakes, fired nothing");
            story_next(S_NO_SWAP);
        }
        break;
    case S_NO_SWAP: /* the pistol alone, fire let go: forward and back held together for 6 wakes */
        if (!rack_set)
            break;
        swap_count += ev.swapped;
        swap_moved |= player.x != swap_x || player.y != swap_y || n_said;
        if (++sw == 8)
        {
            note(!swap_count && !swap_moved && gun_kind == PISTOL && other_gun == NO_GUN && ammo == MAG_SIZE &&
                     gun_state == GUN_IDLE,
                 "with the pistol alone, forward and back held together for 6 wakes did nothing: no swap, not a"
                 " sound, not a step (one cancels the other)");
            story_next(S_TURN);
        }
        break;
    case S_TURN:
        story_next(S_EMPTY);
        story_shots = 0;
        break;
    case S_EMPTY: /* facing the back wall: 6 presses, 6 misses */
        if (ev.shot)
        {
            story_shots++;
            if (ev.hit || ammo != MAG_SIZE - story_shots || !said_this_wake(gunshot))
                note(0, "shot %d: hit %d, ammo %d, gunshot %d", story_shots, ev.hit, ammo,
                     said_this_wake(gunshot));
        }
        if (story_shots == MAG_SIZE && gun_state == GUN_IDLE)
            story_next(S_CLICK);
        break;
    case S_CLICK: /* the 7th press */
        if (!wake_pressed)
            break;
        note(ev.click && !ev.shot && ammo == 0 && said_this_wake(click_sound),
             "6 presses fired 6 shots (each a miss: gunshot, and a bullet used); the 7th press clicked"
             " (click_sound), AMMO 0 in red");
        hold_wakes = 1;
        story_next(S_RELOAD);
        break;
    case S_RELOAD: /* ...still held */
        if (gun_state == GUN_RELOAD && ev.reload_start)
        {
            if (hold_wakes + 1 != HOLD_TO_RELOAD)
                note(0, "the reload started after %d wakes of holding, not %d", hold_wakes + 1,
                     HOLD_TO_RELOAD);
            reload_wakes = 0;
        }
        if (gun_state == GUN_RELOAD)
        {
            reload_wakes++;
            if (showcase && !reload_pic_done && reload_wakes == 10)
            {
                save_png("reload_frame.png", inc_screen);
                reload_pic_done = 1;
            }
        }
        if (ev.reload_done)
        {
            /* reload_wakes: frames with the gun lowered, the one it went down in included */
            note(ammo == MAG_SIZE && said_this_wake(reload_sound) && reload_wakes == RELOAD_WAKES,
                 "holding fire: the gun went down after %d wakes, came back %d wakes later with 6 rounds"
                 " (reload_sound)",
                 HOLD_TO_RELOAD, reload_wakes);
            story_next(S_WALL_SET);
        }
        hold_wakes++;
        break;
    case S_WALL_SET:
        story_next(S_WALL_SHOT);
        break;
    case S_WALL_SHOT:
        if (ev.shot)
        {
            note(!ev.hit && zombie_hp[0] == 1 && ammo == MAG_SIZE - 1 && said_this_wake(gunshot),
                 "aimed straight at zombie 0 behind the guardhouse wall: a miss (gunshot, a bullet used,"
                 " health still 1)");
            story_next(S_DOOR_SET);
        }
        break;
    case S_DOOR_SET:
        break;
    case S_DOOR_SHOT:
        if (ev.shot)
        {
            note(ev.hit && zombie_hp[0] == 1 && zombie_flash[0] == 2 && said_this_wake(gunshot_hit),
                 "straight through the doorway: a hit (gunshot_hit), health 2 -> 1");
            flash_white_frames = z0_white >= 0.9;
            flash_white_min = z0_white;
            if (showcase && !flash_pic_done)
            {
                save_png("flash_frame.png", inc_screen);
                flash_pic_done = 1;
            }
            story_next(S_FLASH);
        }
        break;
    case S_FLASH:
        if (zombie_flash[0])
        {
            flash_white_frames += z0_white >= 0.9;
            if (z0_white < flash_white_min)
                flash_white_min = z0_white;
        }
        else if (story_wakes <= 3)
        {
            note(flash_white_frames == 2 && z0_white >= 0 && z0_white < 0.1,
                 "it showed white for %d frames (at least %.0f%% of its pixels white), then its own"
                 " colors again (%.0f%% white)",
                 flash_white_frames, 100.0 * flash_white_min, 100.0 * z0_white);
            story_wakes = 4;
        }
        if (story_wakes >= 4 && gun_state == GUN_IDLE && !fire_held_before)
            story_next(S_KILL);
        break;
    case S_KILL:
        if (ev.shot)
        {
            note(ev.hit && ev.kill && zombie_hp[0] == 0 && zombie_sink[0] == SINK_WAKES,
                 "the second hit killed it: health 0, sinking for %d wakes", SINK_WAKES);
            sink_last_top = z0_top;
            sink_moves = sink_steps = 0;
            story_next(S_SINK);
        }
        break;
    case S_SINK:
        if (zombie_sink[0])
        {
            sink_steps++;
            if (z0_top < 0 || z0_top > sink_last_top)
                sink_moves++;
            sink_last_top = z0_top;
            if (round_state != ROUND_PLAYING)
            {
                note(0, "the round ended while zombie 0 was still sinking");
                story_next(S_DONE);
            }
            if (showcase && !sink_pic_done && zombie_sink[0] == SINK_WAKES / 2)
            {
                save_png("sink_frame.png", inc_screen);
                sink_pic_done = 1;
            }
        }
        else
        {
            note(ev.round_end && sink_steps == SINK_WAKES - 1 && sink_moves == sink_steps,
                 "it sank a little lower every wake for %d wakes, and the round ended in the wake it was"
                 " gone",
                 sink_steps + 1);
            story_next(S_NEXT);
        }
        break;
    case S_NEXT: /* standing right on dead zombie 0 (story_plan()) through the round music */
        if (game_state == GAME_PLAYING && round_state != ROUND_PLAYING && in_bite_range(0))
            dead_wakes++;
        dead_bites += ev.bite;
        if (ev.round_start)
        {
            note(round_num == 2 && zombie_hp[0] == 1 && zombie_hp[1] == 1 && !zombie_hp[2] &&
                     dead_wakes > BITE_COOLDOWN && !dead_bites,
                 "standing right on the dead zombie through the round music (%d wakes): %d bites;"
                 " then round 2, with 2 zombies",
                 dead_wakes, dead_bites);
            story_next(S_LINEUP);
        }
        break;
    case S_LINEUP_SHOT: /* fired at zombie 1, with zombie 0 right behind it (story_plan()) */
        if (ev.shot)
        {
            note(ev.hit && ev.kill && zombie_hp[1] == 0 && zombie_sink[1] == SINK_WAKES && zombie_hp[0] == 1,
                 "the shot killed zombie 1, the one in front; zombie 0 right behind it still has health 1");
            story_next(S_BEHIND);
        }
        break;
    case S_BEHIND: /* facing away, standing still, zombie 0 right behind you (story_plan()) */
        if (behind_bite >= 0)
            count_heals(); /* (the wakes after the bite's) */
        if (ev.bite && behind_bite < 0)
        {
            behind_bite = frame;
            regen_ticks = regen_heals = regen_bites = 0;
        }
        if (behind_bite >= 0 && frame - behind_bite == HURT_WAKES + 4)
        { /* the bars went 4 wakes ago: the edge columns must show the walls again */
            long left = 0;
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < SCR_W; x++)
                    if (x < EDGE_W || x >= SCR_W - EDGE_W)
                        left += inc_screen[VIEW_Y + y][x] != full_screen[VIEW_Y + y][x];
            note(player_hp == MAX_HP - 1 && !hurt_left() && !left,
                 "standing still, bitten by zombie 0 from behind: the red bars came and went, and the"
                 " walls under them were drawn again (%ld edge pixels left over)",
                 left);
            story_next(S_REGEN);
        }
        break;
    case S_REGEN: /* still standing there, zombie 0 shut in the cell wing (story_plan()) */
        count_heals();
        if (regen_ticks == SPEC_REGEN_SECONDS + 3)
        {
            note(regen_heals == 1 << SPEC_REGEN_SECONDS && !regen_bites && player_hp == MAX_HP,
                 "zombie 0 shut in the cell wing: no health back the first 2 times the zombies' clock went round"
                 " after the bite (~1 s a time), a point the 3rd (HEALTH 2 -> 3, full), none the 4th and 5th;"
                 " not a bite since (each time round, '+' a point back: %s)",
                 heal_pattern());
            story_next(S_WINDOW);
        }
        break;
    case S_WINDOW: /* walking up to the barred window, then turning (story_plan()) */
        if (story_wakes == 6 && showcase)
            save_png("window_frame.png", inc_screen); /* about 1.5 cells from it */
        if (story_wakes == WINDOW_WAKES)
        {
            long problems = view_problems() - window_problems;
            note(!problems && window_tall > window_tall0 && player.x >= 4 * FIX + FIX / 2,
                 "walking right up to the barred window and turning in front of it: every frame the same"
                 " as a full redraw, every column the wall and the texel its ray hits (%ld columns with the"
                 " window taller than the view), %ld problems",
                 window_tall - window_tall0, problems);
            story_next(S_RACK_POOR);
        }
        break;
    case S_RACK_POOR: /* at the rack with the points the story earned */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && !ev.bought && !ev.shot && n_said == 1 && said_this_wake(huh) &&
                     points == 130 && gun_kind == PISTOL && ammo == rack_ammo && hud_says(130, 0),
                 "at the rifle rack with the %u points the story earned (3 hits, 2 of them kills): red"
                 " BUY RIFLE 500 in the label row (also exactly 45 degrees off either way; a step further,"
                 " the labels), PTS 130 in the HUD, no upgrade lit; a press only made a puzzled sound (huh):"
                 " no shot, no rifle, points and ammo as they were",
                 (unsigned)points);
            story_next(S_RACK_AIM);
        }
        break;
    case S_RACK_AIM: /* exactly 500 points, zombie 0 in the crosshair */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.shot && ev.hit && ev.kill && !ev.buy_try && gun_kind == PISTOL && points == 560,
                 "at the rack with exactly 500 points (yellow FIRE: BUY RIFLE 500) and zombie 0 in the"
                 " crosshair: the press shot it instead (a kill, 60 points: %u), no rifle",
                 (unsigned)points);
            story_next(S_RACK_BUY);
        }
        break;
    case S_RACK_BUY: /* a press during the round music, then one in round 3 */
        if (rack_set == 1)
        {
            break_ok = !ev.buy_try && !ev.shot && n_said == 0 && gun_kind == PISTOL && round_state == ROUND_MUSIC;
            rack_set = 2;
        }
        else if (rack_set == 3)
        {
            note(break_ok && rack_ok && ev.buy_try && ev.bought == RIFLE && !ev.shot && n_said == 1 &&
                     said_this_wake(buy_sound) && gun_kind == RIFLE && points == 0 && ammo == RIFLE_MAG &&
                     label_row_says(NULL, 0) && gun_off(RIFLE, 0) == 0 && other_gun == PISTOL &&
                     other_ammo == swap_ammo,
                 "a press at the rack during the round music did nothing (not a sound); in round 3, with"
                 " exactly 500 points, one bought the rifle (buy_sound): all 500 paid (%u left), AMMO 10,"
                 " the rifle's own picture in hand, the labels back in place of the price; the pistol on"
                 " your back with its %d rounds",
                 (unsigned)points, swap_ammo);
            story_next(S_RIFLE_KILL);
        }
        break;
    case S_RIFLE_KILL:
        if (ev.shot)
        {
            note(rack_ok && ev.hit && ev.kill && ev.damage == 2 && zombie_hp[0] == 0 && points == 60 &&
                     ammo == RIFLE_MAG - 1,
                 "round 3, zombie 0 through the doorway with health 2: one rifle shot killed it (2 damage),"
                 " 60 points (%u)",
                 (unsigned)points);
            story_shots = 0;
            story_next(S_RIFLE_EMPTY);
        }
        break;
    case S_RIFLE_EMPTY: /* facing the back wall: shoot it empty, then hold fire */
        if (ev.shot)
        {
            story_shots++;
            if (ev.hit || ammo != RIFLE_MAG - 1 - story_shots)
                note(0, "rifle shot %d: hit %d, ammo %d", story_shots + 1, ev.hit, ammo);
        }
        if (ev.reload_done)
        {
            note(story_shots == RIFLE_MAG - 1 && ammo == RIFLE_MAG && said_this_wake(reload_sound),
                 "%d more shots at the back wall emptied the rifle (10 in all); holding fire reloaded it:"
                 " AMMO 10 again",
                 story_shots);
            story_next(S_RIFLE_RACK);
        }
        break;
    case S_RIFLE_RACK:
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.shot && !ev.hit && !ev.buy_try && ammo == RIFLE_MAG - 1 && points == 60,
                 "back at the rack with the rifle: no price, the labels stayed; a press fired a shot (a miss"
                 " at the wall)");
            story_next(S_SWAP);
        }
        break;
    case S_SWAP: /* facing the back wall: forward and back held 6 wakes, let go 2, held 3 */
        if (!rack_set)
            break;
        sw++;
        if (ev.swapped && ++swap_count == 1)
            swap_first = gun_kind == PISTOL && ammo == swap_ammo && other_gun == RIFLE &&
                         other_ammo == RIFLE_MAG - 1 && gun_state == GUN_IDLE && n_said == 1 &&
                         said_this_wake(reload_sound) && gun_off(PISTOL, 0) == 0;
        else if (ev.swapped && swap_count == 2)
            swap_second = gun_kind == RIFLE && ammo == RIFLE_MAG - 1 && other_gun == PISTOL &&
                          other_ammo == swap_ammo && said_this_wake(reload_sound) && gun_off(RIFLE, 0) == 0;
        swap_moved |= player.x != swap_x || player.y != swap_y || player.angle != 128;
        if (sw == 13)
        {
            note(swap_first && swap_second && swap_count == 2 && !swap_moved,
                 "forward and back held together for 6 wakes: one swap, the pistol in hand with its %d rounds"
                 " (its own picture), the rifle on your back with its 9 (reload_sound), and not a step taken;"
                 " let go and pressed again: the rifle back in hand, the pistol on your back",
                 swap_ammo);
            story_next(S_SWAP_KICK);
        }
        break;
    case S_SWAP_KICK: /* a shot, then forward and back pressed in its flash and held 12 wakes */
        if (!rack_set)
            break;
        if (++sw == 1)
            kick_shot = ev.shot && gun_state == GUN_FLASH;
        else if (sw == 2)
            kick_flash = gun_state == GUN_FLASH && wake_swap;
        swap_count += ev.swapped;
        if (sw == 15)
        {
            note(kick_shot && kick_flash && !swap_count && gun_kind == RIFLE && ammo == RIFLE_MAG - 2 &&
                     other_gun == PISTOL && gun_state == GUN_IDLE,
                 "a rifle shot at the back wall, then forward and back pressed while its flash showed and held"
                 " through the kick and after it: no swap (the gun was not at rest as they went down), still"
                 " the rifle (AMMO %d)",
                 ammo);
            story_next(S_SWAP_RELOAD);
        }
        break;
    case S_SWAP_RELOAD: /* swap to the pistol; emptied, hold fire; 5 wakes into the reload, swap; then back */
        if (rack_set == 1 && ev.swapped)
        {
            reload_first = gun_kind == PISTOL && other_gun == RIFLE;
            rack_set = 2; /* story_plan() empties it, then holds fire */
        }
        else if (rack_set == 2 && gun_state == GUN_RELOAD && ++swap_reload_wakes == 5)
            rack_set = 3;
        else if (rack_set == 3 && ev.swapped)
        {
            reload_swap_ok = reload_first && gun_kind == RIFLE && gun_state == GUN_IDLE &&
                             ammo == RIFLE_MAG - 2 && other_gun == PISTOL && other_ammo == 0 &&
                             said_this_wake(reload_sound) && gun_off(RIFLE, 0) == 0;
            sw = 0;
            rack_set = 4;
        }
        else if (rack_set == 4 && ++sw == 3)
            rack_set = 5;
        else if (rack_set == 5 && ev.swapped)
        {
            note(reload_swap_ok && gun_kind == PISTOL && ammo == 0 && gun_state == GUN_IDLE &&
                     other_gun == RIFLE && other_ammo == RIFLE_MAG - 2,
                 "the pistol swapped in and emptied: holding fire started its reload, and forward and back 5"
                 " wakes into it brought the rifle (AMMO %d), at rest, the pistol empty on your back (the"
                 " reload stopped); swapped back, the pistol is still empty and at rest",
                 RIFLE_MAG - 2);
            story_next(S_RACK_CARRIED);
        }
        break;
    case S_RACK_CARRIED: /* the empty pistol in hand, the rifle on your back, at the rifle's rack */
        if (rack_set == 1 && (ev.buy_try || ev.shot || ev.click))
        {
            carried_click = rack_ok && ev.click && !ev.buy_try && !ev.shot && points == 60 &&
                            gun_kind == PISTOL && other_gun == RIFLE;
            rack_set = 2; /* then the rifle back in hand */
        }
        else if (rack_set == 2 && ev.swapped)
        {
            note(carried_click && gun_kind == RIFLE && ammo == RIFLE_MAG - 2 && other_gun == PISTOL &&
                     other_ammo == 0,
                 "at the rifle's rack with the empty pistol in hand and the rifle on your back: no price (the"
                 " labels stayed), and a press only clicked: no rifle bought, the %u points kept; forward and"
                 " back: the rifle back in hand",
                 (unsigned)points);
            story_next(S_SHOTGUN_POOR);
        }
        break;
    case S_SHOTGUN_POOR: /* at the shotgun's rack with the rifle and the points the story has */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && !ev.bought && !ev.shot && n_said == 1 && said_this_wake(huh) &&
                     points == 60 && gun_kind == RIFLE && ammo == rack_ammo,
                 "at the boathouse's shotgun rack with the rifle and %u points: red BUY SHOTGUN 2500 in the"
                 " label row; a press only made a puzzled sound (huh): no shot, still the rifle, points and"
                 " ammo as they were",
                 (unsigned)points);
            story_next(S_SHOTGUN_BUY);
        }
        break;
    case S_SHOTGUN_BUY: /* ...with exactly 2500 points */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.bought == SHOTGUN && !ev.shot && n_said == 1 &&
                     said_this_wake(buy_sound) && gun_kind == SHOTGUN && points == 0 && ammo == SHOTGUN_MAG &&
                     label_row_says(NULL, 0) && gun_off(SHOTGUN, 0) == 0 && other_gun == PISTOL &&
                     other_ammo == 0,
                 "with exactly 2500 points (yellow FIRE:BUY SHOTGUN 2500) a press bought the shotgun in place"
                 " of the rifle (buy_sound): all 2500 paid (%u left), AMMO 2, the shotgun's own picture in"
                 " hand, the labels back in place of the price; the empty pistol stayed on your back",
                 (unsigned)points);
            story_shots = 0;
            story_next(S_SHOTGUN_KILL);
        }
        break;
    case S_SHOTGUN_KILL: /* zombie 0 outside the boathouse door with health 6: two shots */
        if (ev.shot)
        {
            if (++story_shots == 1)
                shotgun_first = ev.hit && !ev.kill && ev.damage == 5 && zombie_hp[0] == 1 && points == 10 &&
                                ammo == 1;
            else
            {
                note(rack_ok && shotgun_first && ev.hit && ev.kill && ev.damage == 1 && zombie_hp[0] == 0 &&
                         points == 70 && ammo == 0,
                     "zombie 0 outside the boathouse door with health 6: the first shotgun shot took 5 (1"
                     " left), the second killed it: 70 points (%u), AMMO 0 after 2 shots",
                     (unsigned)points);
                story_clicks = 0;
                story_next(S_SHOTGUN_EMPTY);
            }
        }
        break;
    case S_SHOTGUN_EMPTY: /* empty: a press clicks, holding fire reloads */
        story_clicks += ev.click;
        if (ev.shot)
            note(0, "the empty shotgun fired (ammo %d)", ammo);
        if (ev.reload_done)
        {
            note(story_clicks == 1 && ammo == SHOTGUN_MAG && said_this_wake(reload_sound),
                 "the empty shotgun clicked at the press (%d click); holding fire reloaded it: AMMO 2 again",
                 story_clicks);
            story_next(S_SHOTGUN_RACK);
        }
        break;
    case S_SHOTGUN_RACK:
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.shot && !ev.hit && !ev.buy_try && ammo == SHOTGUN_MAG - 1 && points == 70 &&
                     gun_kind == SHOTGUN,
                 "with the shotgun in hand the rifle is for sale again (red BUY RIFLE 500 at its rack);"
                 " at the shotgun's rack no price, the labels; a press fired a shot (a miss at the board)");
            story_next(S_CRATE_POOR);
        }
        break;
    case S_CRATE_POOR: /* beside the crate, facing it, with the shotgun and the story's 70 points */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && !ev.crate && !ev.bought && !ev.shot && n_said == 1 && said_this_wake(huh) &&
                     points == 70 && gun_kind == SHOTGUN && ammo == rack_ammo,
                 "at the supply crate, facing it from each of its 4 sides (also exactly 45 degrees off either"
                 " way): red RANDOM GUN 950; a step past 45 degrees, from a corner cell or standing on the"
                 " crate, the labels (%d of 10 spots right); a press with 70 points only made a puzzled sound"
                 " (huh): no shot, still the shotgun, points and ammo as they were",
                 crate_sides);
            story_next(S_CRATE_NOTHING);
        }
        break;
    case S_CRATE_NOTHING: /* exactly 950 points, a press with the clock % 5 = 0 */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.crate && ev.rolled == PISTOL && !ev.bought && !ev.shot &&
                     n_said == 1 && said_this_wake(uh_oh) && points == 0 && gun_kind == SHOTGUN &&
                     ammo == rack_ammo && label_row_says("RANDOM GUN 950", COLOR_RED),
                 "with exactly 950 points (yellow FIRE: RANDOM GUN 950) a press with the clock at %d (%% 5 = 0):"
                 " the crate was empty (uh_oh): all 950 paid (%u left, red RANDOM GUN 950), still the"
                 " shotgun with %d round(s)",
                 (int)(uint8_t)ticks_seen, (unsigned)points, ammo);
            story_next(S_CRATE_SAME);
        }
        break;
    case S_CRATE_SAME: /* 950 again, a press with the clock % 5 = 4: the shotgun, the gun in hand */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.crate && ev.rolled == SHOTGUN && ev.bought == SHOTGUN &&
                     !ev.shot && n_said == 1 && said_this_wake(buy_sound) && points == 0 &&
                     gun_kind == SHOTGUN && ammo == SHOTGUN_MAG && rack_ammo < SHOTGUN_MAG && gun_off(SHOTGUN, 0) == 0,
                 "950 again, a press with the clock at %d (%% 5 = 4): the shotgun, the gun already in hand"
                 " (buy_sound): 950 paid, its magazine full again (AMMO %d, from %d)",
                 (int)(uint8_t)ticks_seen, ammo, rack_ammo);
            story_next(S_CRATE_RIFLE);
        }
        break;
    case S_CRATE_RIFLE: /* 950 once more, a press with the clock % 5 = 3: the rifle */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.crate && ev.rolled == RIFLE && ev.bought == RIFLE && !ev.shot &&
                     n_said == 1 && said_this_wake(buy_sound) && points == 0 && gun_kind == RIFLE &&
                     ammo == RIFLE_MAG && gun_off(RIFLE, 0) == 0 && label_row_says("RANDOM GUN 950", COLOR_RED),
                 "950 once more, a press with the clock at %d (%% 5 = 3): the rifle in place of the shotgun"
                 " (buy_sound), AMMO 10, its own picture in hand; the crate's price still shows (red RANDOM"
                 " GUN 950): it is for sale whatever gun you hold",
                 (int)(uint8_t)ticks_seen);
            story_next(S_DOORS_POOR);
        }
        break;
    case S_DOORS_POOR: /* at the cell wing's door with the rifle and 0 points (the crate took the rest) */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && !ev.got && !ev.shot && n_said == 1 && said_this_wake(huh) &&
                     points == 0 && gun_kind == RIFLE && ammo == rack_ammo && map_cell(9, 4) == DOOR_WALL &&
                     map_cell(11, 10) == DOOR_WALL,
                 "with the rifle and 0 points, from the cell in front of each: red OPEN DOORS 750 at two of the"
                 " cell wing's doors (also exactly 45 degrees off either way; a step further, the labels), FAST"
                 " RELOAD 1500 at the fast-reload machine, OPEN DOOR 1000 at the chapel's doors, THICK SKIN 2500"
                 " at the thick-skin machine, RUN FASTER 1500 at the watch tower's running machine, RAPID FIRE"
                 " 2500 at the rapid-fire machine, SPARE LIFE 2000 at the spare-life machine (%d of 11 spots"
                 " right); a press at the door only made a puzzled sound (huh): no shot, the doors still shut",
                 sale_spots);
            story_next(S_DOORS_BUY);
        }
        break;
    case S_DOORS_BUY: /* ...with exactly 750; then walking forward */
        if (rack_set == 1 && (ev.buy_try || ev.shot))
        {
            buy_ok = rack_ok && ev.buy_try && ev.got == CELL_DOORS && !ev.shot && n_said == 1 &&
                     said_this_wake(buy_sound) && points == 0 && !map_cell(9, 4) && !map_cell(14, 4) &&
                     !map_cell(11, 10) && !map_cell(12, 10) &&
                     label_row_says(NULL, 0) && gun_kind == RIFLE && ammo == rack_ammo;
            if (showcase)
                save_png("doors_open_frame.png", inc_screen);
            walk_wakes = 0;
            rack_set = 2;
        }
        else if (rack_set == 2 && ++walk_wakes == 30)
        {
            note(buy_ok && player.y >> 8 == 4 && player.x >> 8 >= 11,
                 "with exactly 750 points (yellow FIRE: OPEN DOORS 750) a press opened all four of the cell"
                 " wing's doors (buy_sound): all 750 paid (0 left), open ground at (9, 4), (14, 4), (11, 10) and"
                 " (12, 10), the labels back in place of the price; walking forward for 30 wakes took you"
                 " through the doorway into the cell wing (to x %.1f)",
                 player.x / 256.0);
            story_next(S_RELOAD_BUY);
        }
        break;
    case S_RELOAD_BUY: /* at the far end of the cell wing, at the fast-reload machine, with exactly 1500 */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.got == FAST_RELOAD && !ev.shot && n_said == 1 &&
                     said_this_wake(buy_sound) && points == 0 && map_cell(11, 1) == RELOAD_WALL &&
                     label_row_says(NULL, 0) && gun_kind == RIFLE && ammo == rack_ammo && hud_says(0, 0x01),
                 "at the fast-reload machine at the far end of the cell wing, with exactly 1500 points (yellow"
                 " FIRE:FAST RELOAD 1500): a press bought the fast reload (buy_sound): all 1500 paid (%u left),"
                 " the machine still there, the labels back (nothing more to buy at it); in the HUD PTS 0 and"
                 " the bolt lit in the machine's green, the other four symbols dim (the doors bought before"
                 " have none)",
                 (unsigned)points);
            story_clicks = 0;
            hold_wakes = 0;
            reload_wakes = -1;
            story_next(S_FAST_RELOAD);
        }
        break;
    case S_FAST_RELOAD: /* the rifle emptied by the test: a press clicks, holding fire reloads */
        if (!rack_set)
            break;
        story_clicks += ev.click;
        hold_wakes += wake_pressed;
        if (ev.shot)
            note(0, "the empty rifle fired (ammo %d)", ammo);
        if (ev.reload_start)
        {
            if (hold_wakes != HOLD_TO_RELOAD)
                note(0, "the reload started after %d wakes of holding, not %d", hold_wakes, HOLD_TO_RELOAD);
            reload_wakes = 0;
        }
        if (gun_state == GUN_RELOAD && reload_wakes >= 0)
            reload_wakes++; /* frames with the gun lowered, the one it went down in included */
        if (ev.reload_done)
        {
            note(story_clicks == 1 && ammo == RIFLE_MAG && said_this_wake(reload_sound) && reload_wakes == 15,
                 "the rifle emptied, at the machine: a press clicked; holding fire, the gun went down after %d"
                 " wakes and came back %d wakes later (half of 30: the fast reload) with 10 rounds"
                 " (reload_sound)",
                 HOLD_TO_RELOAD, reload_wakes);
            story_next(S_LIGHT_BUY);
        }
        break;
    case S_LIGHT_BUY: /* at the chapel's doors with exactly 1000; then walking forward */
        if (rack_set == 1 && (ev.buy_try || ev.shot))
        {
            buy_ok = rack_ok && ev.buy_try && ev.got == LIGHT_DOOR && !ev.shot && n_said == 1 &&
                     said_this_wake(buy_sound) && points == 0 && !map_cell(7, 15) && !map_cell(7, 16) &&
                     label_row_says(NULL, 0) &&
                     ammo == rack_ammo;
            walk_wakes = 0;
            rack_set = 2;
        }
        else if (rack_set == 2 && ++walk_wakes == 30)
        {
            note(buy_ok && player.x < 5 * FIX && player.y >> 8 == 15,
                 "at the chapel's doors with exactly 1000 points (yellow FIRE: OPEN DOOR 1000) a press opened"
                 " them (buy_sound): all 1000 paid (0 left), open ground at (7, 15) and (7, 16), the labels"
                 " back; walking forward for 30 wakes took you in, up the aisle toward the altar (x %.2f)",
                 player.x / 256.0);
            story_next(S_SKIN_BUY);
        }
        break;
    case S_SKIN_BUY: /* in the infirmary at the thick-skin machine, with exactly 2500 */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.got == THICK_SKIN && !ev.shot && n_said == 1 &&
                     said_this_wake(buy_sound) && points == 0 && player_hp == hp_before && hp_before == MAX_HP &&
                     label_row_says(NULL, 0) && ammo == rack_ammo && hud_says(0, 0x03),
                 "at the thick-skin machine with exactly 2500 points (yellow FIRE: THICK SKIN 2500) a press"
                 " bought the thick skin (buy_sound): all 2500 paid (0 left), HEALTH %d as it was (full is 5"
                 " now, but none comes at once), the labels back (it sells once); the HUD's shield lit in the"
                 " machine's red beside the bolt",
                 player_hp);
            regen_ticks = regen_heals = regen_bites = 0;
            story_next(S_SKIN_REGEN);
        }
        break;
    case S_SKIN_REGEN: /* standing at the machine with the thick skin */
        count_heals();
        if (regen_ticks == 4)
        {
            note(regen_heals == 0x3 && !regen_bites && player_hp == SKIN_HP,
                 "standing at the machine with the thick skin: a point of health back the first 2 times the"
                 " zombies' clock went round (HEALTH 3 -> 4 -> 5, the new full), none the next 2; not a bite"
                 " (each time round, '+' a point back: %s)",
                 heal_pattern());
            story_next(S_MAP);
        }
        break;
    case S_MAP: /* both turn buttons held for MAP_WAKES wakes (a press in the middle), then let go */
        if (rack_set == 1)
        {
            map_wakes++;
            map_still &= player.map && player.angle == 0 && player.x == map_x && player.y == map_y;
            if (ev.shot)
                map_shot = !ev.hit && zombie_hp[1] && ammo == RIFLE_MAG - 1 && said_this_wake(gunshot);
            if (showcase && map_wakes == 12)
                save_png("map_frame.png", inc_screen);
            if (map_wakes == MAP_WAKES)
                rack_set = 2;
        }
        else if (rack_set == 2)
        {
            long frames = map_frames - map_frames0, dots = map_dots - map_dots0;
            note(map_aimed && map_still && map_shot && frames == MAP_WAKES && map_errors == map_errors0 &&
                     dots == 3 * MAP_WAKES && !player.map && player.angle == 0 && aim_at_wake == 1,
                 "inside the chapel facing out of its open doors, zombie 1 in the crosshair 3 cells off:"
                 " holding both turn buttons for %d wakes showed the island map in place of the 3D view, every"
                 " frame as the test draws it (%ld of %ld: the walls in their colors, the open doors as ground,"
                 " you and the 2 living zombies as dots), and turned you not at all; a press there shot"
                 " (gunshot, a bullet used) and missed, there is no crosshair on the map; letting go brought"
                 " back the 3D view, zombie 1 in the crosshair again",
                 MAP_WAKES, frames - (map_errors - map_errors0), frames);
            story_next(S_PAP_POOR);
        }
        break;
    case S_PAP_POOR: /* at the upgrade machine with the rifle and 0 points */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && !ev.got && !ev.shot && n_said == 1 && said_this_wake(huh) &&
                     points == 0 && gun_kind == RIFLE && ammo == rack_ammo && !(owned & UPGRADED),
                 "inside the chapel at the upgrade machine at its altar, with the rifle and"
                 " 0 points: red UPGRADE GUN 3000; a press only made a puzzled sound (huh): no shot, the rifle"
                 " as it was");
            story_next(S_PAP_BUY);
        }
        break;
    case S_PAP_BUY: /* ...with exactly 3000 */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.got == PAP && !ev.shot && n_said == 1 && said_this_wake(buy_sound) &&
                     points == 0 && gun_kind == RIFLE && (owned & UPGRADED) && ammo == 2 * RIFLE_MAG &&
                     rack_ammo < 2 * RIFLE_MAG && gun_off(RIFLE, 1) == 0 && gun_off(RIFLE, 0) > 0 &&
                     label_row_says(NULL, 0),
                 "with exactly 3000 points (yellow FIRE:UPGRADE GUN 3000) a press upgraded the rifle in hand"
                 " (buy_sound): all 3000 paid (%u left), its magazine filled with twice its rounds (AMMO %d,"
                 " from %d), the rifle in the upgrade's colors (violet steel, cyan where it was olive, the"
                 " hands as they were), the labels back (nothing for sale while the gun is upgraded)",
                 (unsigned)points, ammo, rack_ammo);
            story_next(S_PAP_KILL);
        }
        break;
    case S_PAP_KILL: /* the upgraded rifle, zombie 0 3 cells off with health 5: two shots */
        if (ev.shot && story_shots == 0)
        {
            story_shots = 1;
            pap_first = rack_ok && ev.hit && !ev.kill && ev.damage == 4 && zombie_hp[0] == 1 &&
                        zombie_flash[0] == 2 && points == POINTS_HIT && ammo == 2 * RIFLE_MAG - 1 &&
                        gun_state == GUN_FLASH && flash_off(RIFLE, 1) == 0 && flash_off(RIFLE, 0) > 0;
            if (showcase)
                save_png("upgraded_flash_frame.png", inc_screen);
        }
        else if (ev.shot)
        {
            note(pap_first && ev.hit && ev.kill && ev.damage == 1 && zombie_hp[0] == 0 &&
                     points == 2 * POINTS_HIT + POINTS_KILL && ammo == 2 * RIFLE_MAG - 2,
                 "the upgraded rifle, inside the chapel facing out of its doors, zombie 0 3 cells off with"
                 " health 5: the first shot took 4 (twice the rifle's 2: white, 1 left), its muzzle flash in"
                 " the upgrade's colors; the second killed it (70 points: %u), AMMO %d",
                 (unsigned)points, ammo);
            story_next(S_PAP_RELOAD);
        }
        break;
    case S_PAP_RELOAD: /* the upgraded rifle emptied by the test: a press clicks, holding fire reloads */
        if (!rack_set)
            break;
        story_clicks += ev.click;
        if (ev.shot)
            note(0, "the empty rifle fired (ammo %d)", ammo);
        if (ev.reload_done)
        {
            note(story_clicks == 1 && ammo == 2 * RIFLE_MAG && said_this_wake(reload_sound) && (owned & UPGRADED),
                 "the upgraded rifle emptied: a press clicked, holding fire reloaded it to AMMO %d (twice the"
                 " rifle's 10), still upgraded",
                 ammo);
            story_next(S_CRATE_BACK);
        }
        break;
    case S_CRATE_BACK: /* the upgraded rifle onto your back; at the crate, the clock % 5 = 3: the rifle */
        if (rack_set == 1 && ev.swapped)
        {
            crate_back_swap = gun_kind == PISTOL && ammo == 0 && !(owned & UPGRADED) &&
                              other_gun == (RIFLE | UPGRADED) && other_ammo == 2 * RIFLE_MAG &&
                              gun_off(PISTOL, 0) == 0;
            rack_set = 2; /* story_plan() sets the crate scene */
        }
        else if (rack_set == 3 && (ev.buy_try || ev.shot || ev.click))
        {
            note(crate_back_swap && rack_ok && ev.buy_try && ev.crate && ev.rolled == RIFLE && ev.bought == RIFLE &&
                     !ev.shot && n_said == 1 && said_this_wake(buy_sound) && points == 0 && gun_kind == RIFLE &&
                     (owned & UPGRADED) && ammo == 2 * RIFLE_MAG && other_gun == PISTOL && other_ammo == 0 &&
                     gun_off(RIFLE, 1) == 0,
                 "forward and back put the upgraded rifle on your back: the empty pistol in hand, not upgraded;"
                 " at the crate with exactly 950 points, a press with the clock at %d (%% 5 = 3): the rifle came"
                 " back from your back (buy_sound), still upgraded (its colors), its magazine full (AMMO %d),"
                 " the pistol on your back again",
                 (int)(uint8_t)ticks_seen, ammo);
            story_next(S_CRATE_KEEP);
        }
        break;
    case S_CRATE_KEEP: /* the upgraded rifle with 7 rounds left, 950 points, the clock % 5 = 3: the rifle */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.crate && ev.rolled == RIFLE && ev.bought == RIFLE && !ev.shot &&
                     n_said == 1 && said_this_wake(buy_sound) && points == 0 && gun_kind == RIFLE &&
                     (owned & UPGRADED) && ammo == 2 * RIFLE_MAG && rack_ammo == 7 && gun_off(RIFLE, 1) == 0,
                 "at the crate with the upgraded rifle (7 rounds left) and exactly 950 points, a press with the"
                 " clock at %d (%% 5 = 3): the rifle, the gun already in hand (buy_sound): still upgraded, its"
                 " magazine full (AMMO %d, twice 10)",
                 (int)(uint8_t)ticks_seen, ammo);
            story_next(S_CRATE_SMG);
        }
        break;
    case S_CRATE_SMG: /* 950 again, the clock % 5 = 1: the submachine gun */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.crate && ev.rolled == SMG && ev.bought == SMG && !ev.shot &&
                     n_said == 1 && said_this_wake(buy_sound) && points == 0 && gun_kind == SMG &&
                     !(owned & UPGRADED) && ammo == 24 && gun_off(SMG, 0) == 0,
                 "950 again, a press with the clock at %d (%% 5 = 1): the submachine gun in place of the"
                 " upgraded rifle (buy_sound), not upgraded: AMMO %d, its own picture in its own colors",
                 (int)(uint8_t)ticks_seen, ammo);
            story_next(S_SMG_FIRE);
        }
        break;
    case S_SMG_FIRE: /* fire held for SMG_HOLD wakes at zombie 0 (health 3) through the doorway, then let go */
        if (!rack_set)
            break;
        smg_wakes++;
        if (ev.shot)
        {
            if (smg_shots < 8)
                smg_shot_at[smg_shots] = smg_wakes;
            smg_shots++;
        }
        smg_hits += ev.hit;
        smg_kills += ev.kill;
        smg_auto += ev.auto_fire;
        if (smg_wakes == SMG_HOLD + 10)
        {
            int apart = smg_shots == 5 && smg_shot_at[0] == 1;
            for (int k = 1; k < 5; k++)
                apart &= smg_shot_at[k] - smg_shot_at[k - 1] == 5;
            note(rack_ok && apart && smg_auto == 4 && smg_hits == 5 && smg_kills == 1 && zombie_hp[0] == 0 &&
                     zombie_hp[1] == 3 && ammo == 24 - 5 && points == 5 * POINTS_HIT + POINTS_KILL,
                 "with the submachine gun (not upgraded) the machine's price is back (red UPGRADE GUN 3000);"
                 " at the start facing the door, zombie 0 3 cells off (health 3) and zombie 1 right behind it"
                 " (health 5): fire held for %d wakes fired %d shots, in wakes %d, %d, %d, %d and %d (the press,"
                 " then one every 5 wakes: the flash 3, the kick 1); the first 3 hit zombie 0 alone and killed"
                 " it, the last 2 hit zombie 1 (health %d left): its bullets stop at the first zombie; let go,"
                 " it stopped: AMMO %d, %u points",
                 SMG_HOLD, smg_shots, smg_shot_at[0], smg_shot_at[1], smg_shot_at[2], smg_shot_at[3],
                 smg_shot_at[4], zombie_hp[1], ammo, (unsigned)points);
            story_next(S_CRATE_HARPOON);
        }
        break;
    case S_CRATE_HARPOON: /* 950 once more, the clock % 5 = 2: the harpoon gun */
        if (ev.buy_try || ev.shot)
        {
            note(rack_ok && ev.buy_try && ev.crate && ev.rolled == HARPOON && ev.bought == HARPOON && !ev.shot &&
                     n_said == 1 && said_this_wake(buy_sound) && points == 0 && gun_kind == HARPOON && ammo == 3 &&
                     gun_off(HARPOON, 0) == 0,
                 "950 once more, a press with the clock at %d (%% 5 = 2): the harpoon gun in place of the"
                 " submachine gun (buy_sound), AMMO %d, its own picture",
                 (int)(uint8_t)ticks_seen, ammo);
            story_next(S_HARPOON);
        }
        break;
    case S_HARPOON: /* zombie 1 (health 8) and zombie 0 behind it (health 4) straight ahead: one harpoon */
        if (ev.shot)
        {
            note(rack_ok && ev.hit && ev.struck == 2 && ev.kill == 1 && ev.damage == 6 + 4 && zombie_hp[1] == 2 &&
                     zombie_flash[1] == 2 && zombie_hp[0] == 0 && zombie_sink[0] == SINK_WAKES &&
                     points == 2 * POINTS_HIT + POINTS_KILL && ammo == 2 && said_this_wake(gunshot_hit),
                 "with the harpoon gun at the start facing the door, zombie 1 3 cells off (health 8) and zombie"
                 " 0 right behind it (health 4), both straight ahead: one harpoon went through both, 6 each:"
                 " zombie 1 white with 2 left, zombie 0 killed (it sinks); 10 points a hit, 50 for the kill"
                 " (%u), AMMO %d",
                 (unsigned)points, ammo);
            story_next(S_WALK);
        }
        break;
    case S_WALK: /* forward every wake: MOVE_STEP (40) further, straight along +y */
    case S_RUN:  /* ...with the running upgrade: RUN_STEP (60) */
        if (!rack_set)
            break;
        walk_ok += player.x == walk_x && player.y == walk_y + (story == S_RUN ? 60 : 40);
        walk_x = player.x;
        walk_y = player.y;
        if (++walk_wakes == WALK_WAKES)
        {
            if (story == S_WALK)
                note(walk_ok == WALK_WAKES && !(owned & BOUGHT(RUN_FASTER)),
                     "walking forward along open ground past the chapel for %d wakes: every wake 40 (x256 cells)"
                     " further, straight ahead (%d of %d right)",
                     WALK_WAKES, walk_ok, WALK_WAKES);
            else
                note(walk_ok == WALK_WAKES && (owned & BOUGHT(RUN_FASTER)),
                     "the same walk with the running upgrade: every wake 60 further, half as far again (%d of %d"
                     " right)",
                     walk_ok, WALK_WAKES);
            story_next(story == S_WALK ? S_RUN_BUY : S_RAPID_BUY);
        }
        break;
    case S_RUN_BUY:   /* at the watch tower's machine with exactly 1500 */
    case S_RAPID_BUY: /* at the machine beside the fast-reload machine with exactly 2500 */
    case S_LIFE_BUY:  /* at the mess wing's machine with exactly 2000 */
        if (ev.buy_try || ev.shot)
        {
            int kind = story == S_RUN_BUY ? RUN_FASTER : story == S_RAPID_BUY ? RAPID_FIRE : SPARE_LIFE;
            int lit = kind == RUN_FASTER ? 0x07 : kind == RAPID_FIRE ? 0x0F : 0x1F; /* bolt, shield, then boot,
                                                                                      muzzle flash, heart */
            note(rack_ok && ev.buy_try && ev.got == kind && !ev.shot && n_said == 1 && said_this_wake(buy_sound) &&
                     points == 0 && (owned & BOUGHT(kind)) && label_row_says(NULL, 0) && gun_kind == HARPOON &&
                     ammo == rack_ammo && player_hp == hp_before && hud_says(0, lit),
                 "%s, with exactly %d points (yellow %s): a press bought it (buy_sound): all paid (0 left), the"
                 " labels back (nothing more for sale there); the HUD's %s",
                 kind == RUN_FASTER    ? "at the machine on the watch tower in the rotunda"
                 : kind == RAPID_FIRE ? "at the machine beside the fast-reload machine"
                                      : "at the machine at the end of the mess wing",
                 spec_price(kind),
                 kind == RUN_FASTER    ? "FIRE: RUN FASTER 1500"
                 : kind == RAPID_FIRE ? "FIRE: RAPID FIRE 2500"
                                      : "FIRE: SPARE LIFE 2000",
                 kind == RUN_FASTER    ? "boot lit in the machine's yellow (the bolt, shield and boot lit, the"
                                         " muzzle flash and heart dim)"
                 : kind == RAPID_FIRE ? "muzzle flash lit in its orange (only the heart dim)"
                                      : "heart lit in its light blue: all five symbols lit");
            story_next(story == S_RUN_BUY ? S_RUN : story == S_RAPID_BUY ? S_RAPID : S_LIFE);
        }
        break;
    case S_RAPID: /* a press each time the gun is back at rest, until it is empty; then fire held */
        if (!rack_set)
            break;
        if (rack_set == 2)
        { /* empty, fire held: the reload */
            reload_wakes += gun_state == GUN_RELOAD;
            if (ev.reload_done)
            {
                int fast = (owned & BOUGHT(FAST_RELOAD)) != 0;
                note(reload_wakes == (fast ? FAST_RELOAD_WAKES : RELOAD_WAKES) &&
                         ammo == spec_mag(gun_kind, (owned & UPGRADED) != 0) && said_this_wake(reload_sound),
                     "then, empty, fire held: the gun went down and came back %d wakes later, full (AMMO %d):"
                     " rapid fire leaves the reload alone (%d wakes%s)",
                     reload_wakes, ammo, fast ? FAST_RELOAD_WAKES : RELOAD_WAKES,
                     fast ? ", with the fast reload" : "");
                story_next(S_LIFE_BUY);
            }
            break;
        }
        rapid_wakes++;
        if (ev.shot && rapid_n < 4)
            rapid_at[rapid_n++] = rapid_wakes;
        rapid_flash += gun_state == GUN_FLASH;
        rapid_recoil += gun_state == GUN_RECOIL;
        if (!ammo && gun_state == GUN_IDLE)
        {
            note(rapid_n == 3 && rapid_at[0] == 1 && rapid_at[1] == 5 && rapid_at[2] == 9 && rapid_flash == 3 &&
                     rapid_recoil == 6,
                 "with rapid fire, the harpoon gun refilled to 3: a press each time it was back at rest fired"
                 " in wakes %d, %d and %d, 4 apart (without it, 9): its flash showed %d frames and its kick %d,"
                 " 1 and 2 a shot (3 and 5 without)",
                 rapid_at[0], rapid_n > 1 ? rapid_at[1] : 0, rapid_n > 2 ? rapid_at[2] : 0, rapid_flash,
                 rapid_recoil);
            reload_wakes = 0;
            rack_set = 2;
        }
        break;
    case S_LIFE: /* 1 HP left, zombie 1 right next to you, the spare life bought */
        if (!ev.bite)
            break;
        note(ev.saved && !ev.game_over && game_state == GAME_PLAYING && player_hp == SKIN_HP && n_said == 2 &&
                 said[0] == hurt_sound && said[1] == buy_sound && !(owned & BOUGHT(SPARE_LIFE)) &&
                 hurt_left() == HURT_WAKES && label_row_says("SPARE LIFE 2000", COLOR_RED) && hud_says(0, 0x0F),
             "bitten with 1 HP left and the spare life bought: no GAME OVER (hurt_sound, then buy_sound), back"
             " up with full health (HEALTH %d, the thick skin's), the red bars on; the spare life used up, so"
             " its price shows again (red SPARE LIFE 2000) and the HUD's heart is dim again",
             player_hp);
        put_zombie(1, AT(22), AT(1), zombie_hp[1]); /* off to the quay's far west end again */
        render();
        check_frame(0);
        power_next(PW_NONE);
        story_next(S_POWER);
        break;
    case S_POWER: /* the power-ups (power_plan() sets each phase up) */
        power_after_wake();
        break;
    case S_KINDS: /* rounds 5, 10, 15, 30 and 435 (story_plan() sets each up) */
        if (rack_set == 1 && ev.round_start)
        {
            note(round_num == 5 && zombie_kind(0) == BRUTE && zombie_hp[0] == 3 && zombies_are(1, 4, NORMAL, 1) &&
                     zombie_kind(4) == RUNNER && zombie_hp[4] == 1,
                 "round 5 (round 4 with every zombie gone, then the round music): all 5 zombies, zombie 0 a"
                 " brute with health 3 (3 x 1), zombies 1 to 3 ordinary ones and zombie 4, the round's last, a"
                 " runner, each with health 1");
            rack_set = 2;
        }
        else if (rack_set == 3)
        { /* the brute and the runner walk toward you, 6 cells off: each step its kind's speed in x */
            static const uint8_t walker[2] = {0, 4}; /* the brute, and the runner (the round's last) */
            int steps = (uint8_t)(clock_used - kinds_clock) / ZOMBIE_TICKS, ok = 1;
            for (int k = 0; k < 2; k++)
            {
                int i = walker[k];
                ok &= zombie_pos[i].x - kinds_prev[i].x == steps * (i == 0 ? 4 : 12);
                kinds_prev[i] = zombie_pos[i];
            }
            kinds_clock = clock_used;
            kinds_steps_ok += ok;
            kinds_steps += steps;
            if (++kinds_wakes == 30)
            {
                note(kinds_steps_ok == 30 && kinds_steps > 0,
                     "the brute and the runner, 6 cells north of you up the lighthouse point: every one of %d"
                     " clock steps in 30 wakes the brute came 4 (x256 cells) closer and the runner 12, an ordinary"
                     " zombie's 6 times 2/3 and 2 (%d of 30 wakes right)",
                     kinds_steps, kinds_steps_ok);
                rack_set = 4;
            }
        }
        else if (rack_set == 5 && ev.round_start)
        {
            note(round_num == 10 && zombie_kind(0) == BOSS && zombie_hp[0] == 6 &&
                     zombies_are(1, NUM_ZOMBIES, NORMAL, 0),
                 "round 10, a boss fight: its one zombie is the boss, with a brute's health 6 (3 x 2); no"
                 " other zombie, and no runner (it would have been that same zombie)");
            note(last_tune == boss_tune && last_tune_ran >= tune_ticks(boss_tune) &&
                     tune_ticks(boss_tune) != tune_ticks(round_tune),
                 "before it the boss's music, not the round music: boss_tune, %ld ticks (about %.1f s; the"
                 " round music %ld), and round 10 began %ld ticks after it started, once it had ended",
                 tune_ticks(boss_tune), tune_ticks(boss_tune) * 1024 / 250000.0, tune_ticks(round_tune),
                 last_tune_ran);
            rack_set = 20;
        }
        else if (rack_set == 21)
        { /* the boss walks toward you from 5 1/4 cells off: each step a runner's 12 in x */
            int steps = (uint8_t)(clock_used - kinds_clock) / ZOMBIE_TICKS;
            int ok = zombie_pos[0].x - kinds_prev[0].x == steps * 12 && zombie_pos[0].y == kinds_prev[0].y;
            kinds_prev[0] = zombie_pos[0];
            kinds_clock = clock_used;
            kinds_steps_ok += ok;
            kinds_steps += steps;
            if (++kinds_wakes == 30)
            {
                note(kinds_steps_ok == 30 && kinds_steps > 0 && boss_px >= 20 && zombie_hp[0] == 6,
                     "the boss, from 5 1/4 cells north of you up the lighthouse point: every one of %d clock steps"
                     " in 30 wakes it came 12 (x256 cells) closer, as fast as a runner (%d of 30 wakes right), in its"
                     " own colors"
                     " (%ld pixels of its violet coat and trousers as it set off)",
                     kinds_steps, kinds_steps_ok, boss_px);
                growl_scene(24);
            }
        }
        else if ((rack_set >= 24 && rack_set <= 27) || rack_set == 30)
        { /* the growl (story_plan() sets each scene before every wake): what each wake said */
            int quiet = game_drew && !wake_talking, growled = said_this_wake(zombie_growl);
            growl_wakes++;
            growl_quiet += quiet;
            growl_missed += quiet && !growled;
            growl_wrong += growled && (wake_talking || n_said != 1);
            if (quiet && growl_quiet == 1)
                growl_first = growled;
            if (growled)
            {
                if (growl_n < 2)
                    growl_at[growl_n] = ticks_seen;
                growl_n++;
                growl_kind = ev.growl;
            }
            if (rack_set == 24 && (growl_n == 2 || growl_wakes == GROWL_WAKES))
            {
                note(growl_n == 2 && growl_first && !growl_missed && !growl_wrong && growl_kind == 1 &&
                         growl_at[1] - growl_at[0] >= tune_ticks(zombie_growl),
                     "the boss held 1 1/2 cells behind you (you facing south): it growled (zombie_growl) in the"
                     " first wake that drew the 3D view with nothing playing, the wake's one sound, and again in"
                     " the first such wake once the growl had ended, %ld ticks later (the growl %ld ticks, about"
                     " %.2f s with its quiet end; %d of %d quiet wakes that drew it growled, none over a sound)",
                     growl_n == 2 ? growl_at[1] - growl_at[0] : -1L, tune_ticks(zombie_growl),
                     tune_ticks(zombie_growl) * 1024 / 250000.0, growl_quiet - growl_missed, growl_quiet);
                growl_scene(25);
            }
            else if ((rack_set == 25 || rack_set == 26) && (growl_quiet == 8 || growl_wakes == GROWL_WAKES))
            {
                if (rack_set == 25)
                {
                    growl_front_n = growl_n;
                    growl_front_quiet = growl_quiet;
                    growl_scene(26);
                }
                else
                {
                    note(!growl_front_n && growl_front_quiet == 8 && !growl_n && growl_quiet == 8,
                         "no growl from the boss 1 1/2 cells in front of you (in sight), nor from 2 1/4 cells"
                         " behind you (out of reach: 2 cells), in 8 wakes each that drew the 3D view with"
                         " nothing playing (growls: %d in front, %d behind)",
                         growl_front_n, growl_n);
                    growl_scene(27);
                }
            }
            else if (rack_set == 27 && (growl_n || growl_wakes == GROWL_WAKES))
            {
                note(growl_n == 1 && growl_first && !growl_wrong && growl_kind == 2,
                     "the boss held half a cell ahead and 1 1/4 cells to the side, its middle past the edge of"
                     " the screen (not a pixel of it to see): it growled in the first wake that drew the 3D view"
                     " with nothing playing");
                rack_set = 28;
            }
            else if (rack_set == 30 && (growl_quiet == 2 || growl_wakes == GROWL_WAKES))
            {
                note(!growl_n && growl_quiet == 2 && power == (SPEC_LYING | reward_kind),
                     "you turned around, the boss's power-up lying 1 1/2 cells behind you: no growl from it (only"
                     " a living zombie growls) in 2 wakes that drew the 3D view with nothing playing (%d growls)",
                     growl_n);
                power = m.power = 0; /* no power-up about for round 15 (story_plan() redraws it all) */
                power_time = m.power_time = 0;
                rack_set = 6;
            }
        }
        else if (rack_set == 29)
        { /* the boss sank out of sight (story_plan()), a boost running, the clock (% 15) at 3 or more */
            static const char *const kind_names[] = {"", "full ammo", "double points", "one-shot kills"};
            long gold = gold_px();
            note(ev.boss_drop && ev.drop == reward_kind && power == (SPEC_LYING | reward_kind) &&
                     power_time == SPEC_PICKUP_SECONDS && gold > 0,
                 "the boss's reward: it sank out of sight 1 1/2 cells ahead of you with a %s boost running and"
                 " the clock %% 15 at %d (an ordinary zombie would have left nothing either way): a %s power-up"
                 " in its place (the clock %% 3 is %d: kind %d), lying there %d seconds, in gold (%ld pixels),"
                 " the boost gone",
                 kind_names[reward_boost], reward_roll, kind_names[reward_kind], reward_kind - POWER_AMMO,
                 reward_kind, SPEC_PICKUP_SECONDS, gold);
            growl_scene(30); /* then turn around: it lies behind you */
        }
        else if (rack_set == 7 && ev.round_start)
        {
            kinds_r15 = round_num == 15 && zombie_kind(0) == BRUTE && zombie_hp[0] == 9 &&
                        zombies_are(1, 4, NORMAL, 3) && zombie_kind(4) == RUNNER && zombie_hp[4] == 3;
            tune_r15 = last_tune == round_tune && last_tune_ran >= tune_ticks(round_tune);
            rack_set = 8;
        }
        else if (rack_set == 23 && ev.round_start)
        {
            note(round_num == 30 && zombie_kind(0) == BOSS && zombie_hp[0] == 18 &&
                     zombies_are(1, NUM_ZOMBIES, NORMAL, 0) && last_tune == boss_tune &&
                     last_tune_ran >= tune_ticks(boss_tune),
                 "round 30, a boss fight again, after the boss's music again: the boss alone, with health 18"
                 " (3 x 6), where round 30 would otherwise bring 5 zombies, a runner among them");
            rack_set = 9;
        }
        else if (rack_set == 10 && ev.swapped)
        { /* in the round music: not a sound, and the music still on */
            music_swaps++;
            music_quiet_ok &= n_said == 0 && round_state == ROUND_MUSIC;
            if (music_swaps == 1)
                music_quiet_ok &= gun_kind == music_back && game_back() == music_hand;
        }
        else if (rack_set == 10 && ev.round_start)
        {
            note(round_num == 435 && zombie_kind(0) == BRUTE && zombie_hp[0] == 255 &&
                     zombies_are(1, 4, NORMAL, 87) && zombie_kind(4) == RUNNER && zombie_hp[4] == 87,
                 "round 435: zombie 0 a brute, its health stopped at 255 (3 x 87 = 261 would not fit), zombies"
                 " 1 to 3 ordinary ones and zombie 4 a runner, each with health 87");
            note(music_swaps == 2 && music_quiet_ok && music_back != NO_GUN && gun_kind == music_hand &&
                     game_back() == music_back,
                 "in the round music before it, forward and back pressed twice: the guns changed places and"
                 " back (the %s in hand again, the %s on your back), not a sound either time (reload_sound"
                 " would have cut the music short), and the music played to its end",
                 gun_name(music_hand), music_back == NO_GUN ? "nothing" : gun_name(music_back));
            story_next(S_DEATH);
        }
        break;
    case S_DEATH: /* 1 HP left, zombie 1 right next to you */
        if (ev.game_over)
        {
            over_at = story_wakes;
            over_points = points;
            rack_over_errors = over_errors;
        }
        if (ev.restart)
        {
            note(over_at >= 0 && over_points == 70 && over_errors == rack_over_errors &&
                     points == RESTART_POINTS && gun_kind == PISTOL && ammo == MAG_SIZE && round_num == 1 &&
                     gun_off(PISTOL, 0) == 0 && !power && !power_time && other_gun == NO_GUN &&
                     hud_says(RESTART_POINTS, 0),
                 "bitten with 1 HP left (the spare life used up): GAME OVER, the screen right with POINTS %u;"
                 " let go + press: round 1, %u points (RESTART_POINTS, in the HUD too), the pistol again"
                 " (AMMO 6, its own picture) and nothing on your back, the double-points boost that ran gone,"
                 " every upgrade symbol in the HUD dim",
                 over_points, (unsigned)points);
            points = m.points = 0; /* the checks below are with 0 points */
            /* straight from one rack to the other: the row must change to the other gun's */
            put_player(RACK_SPOT_X, RACK_SPOT_Y, 128);
            render();
            check_frame(0);
            int rifle_row = label_row_says("BUY RIFLE 500", COLOR_RED);
            put_player(SHOTGUN_SPOT_X, SHOTGUN_SPOT_Y, SHOTGUN_FACING);
            render();
            check_frame(0);
            note(rifle_row && label_row_says("BUY SHOTGUN 2500", COLOR_RED),
                 "with the pistol and 0 points, straight from the rifle's rack to the shotgun's: BUY RIFLE 500"
                 " in red, then BUY SHOTGUN 2500 in red (the other gun's row)");
            /* nothing bought is kept: the doors shut again, their price shows */
            put_player(AT(8), AT(4), 0);
            render();
            check_frame(0);
            int door_row = label_row_says("OPEN DOORS 750", COLOR_RED);
            put_player(AT(8), AT(15), 128);
            render();
            check_frame(0);
            note(door_row && label_row_says("OPEN DOOR 1000", COLOR_RED) && owned == 0 &&
                     map_cell(9, 4) == DOOR_WALL && map_cell(14, 4) == DOOR_WALL && map_cell(11, 10) == DOOR_WALL &&
                     map_cell(12, 10) == DOOR_WALL && map_cell(7, 15) == DOOR_WALL + 1 &&
                     map_cell(7, 16) == DOOR_WALL + 1 && player_hp == MAX_HP,
                 "the restart kept nothing bought: the cell wing's doors and the chapel's shut again (walls"
                 " at (9, 4), (14, 4), (11, 10), (12, 10), (7, 15) and (7, 16); in red OPEN DOORS 750 at the"
                 " one, OPEN DOOR 1000 at the other), no upgrades, HEALTH 3 (no thick skin)");
            /* the biggest numbers the GAME OVER screen can show (points stop at 65535) */
            long over_then = over_errors;
            points = round_num = 0xFFFF;
            game_over();
            check_frame(0);
            note(game_state == GAME_OVER && over_errors == over_then,
                 "GAME OVER in round 65535 with 65535 points (where points stop): ROUND 65535 and POINTS 65535"
                 " on the screen, as the spec draws it");
            story_next(S_DONE);
        }
        break;
    default:
        break;
    }
}

static void story_plan(void)
{
    P2IN = 0xFF;
    press(0);
    switch (story)
    {
    case S_HOLD:
    case S_RESTART:
    case S_KEEP:
        press(1);
        break;
    case S_NO_SWAP: /* fire let go; forward and back held together for 6 wakes */
        if (!rack_set)
        {
            swap_x = player.x;
            swap_y = player.y;
            sw = swap_count = swap_moved = 0;
            rack_set = 1;
        }
        if (sw < 6)
            P2IN = (uint8_t)~(SW_FWD | SW_BACK);
        break;
    case S_TURN: /* face the guardhouse's back wall: no zombie can be under the crosshair */
        put_player(START_X, START_Y, 128);
        render();
        check_frame(0);
        break;
    case S_EMPTY:
        press(gun_state == GUN_IDLE && !fire_held_before && ammo > 0);
        break;
    case S_CLICK:
        press(gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_RELOAD:
        press(1);
        break;
    case S_WALL_SET: /* you at (3.5, 3.5) facing +x; zombie 0 behind the wall at (8.5, 3.5) */
        put_player(3 * FIX + FIX / 2, 3 * FIX + FIX / 2, 0);
        put_zombie(0, AT(8), AT(3), 1);
        render();
        check_frame(0);
        if (straight_ahead(0) != 1 || aim_at_wake != NO_ZOMBIE)
            note(0, "zombie 0 is not straight ahead behind the guardhouse wall");
        break;
    case S_WALL_SHOT:
        if (straight_ahead(0) != 1 || aim_at_wake != NO_ZOMBIE)
            note(0, "zombie 0 is no longer straight ahead behind the wall");
        press(gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_DOOR_SET: /* you at the start facing the door; zombie 0 outside at (8.5, 4.5), health 2 */
        if (gun_state == GUN_IDLE && fire_held_before == 0)
        {
            put_player(START_X, START_Y, START_ANGLE);
            put_zombie(0, AT(8), AT(4), 2);
            render();
            check_frame(0);
            if (aim_at_wake != 0)
                note(0, "zombie 0 is not under the crosshair through the doorway");
            story_next(S_DOOR_SHOT);
            press(1);
        }
        break;
    case S_KILL:
        if (aim_at_wake != 0)
            note(0, "zombie 0 left the crosshair");
        press(gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_NEXT: /* the round is over: stand right where zombie 0 died (well in bite range) */
        if (!on_dead_zombie)
        {
            put_player(zombie_pos[0].x, zombie_pos[0].y, START_ANGLE);
            render();
            check_frame(0);
            on_dead_zombie = 1;
        }
        break;
    case S_BEHIND: /* you at the start facing the back wall; zombie 0 a quarter cell behind you */
        if (!behind_set)
        {
            put_player(START_X, START_Y, 128);
            put_zombie(0, START_X + FIX / 4, START_Y, zombie_hp[0]);
            render();
            check_frame(0);
            behind_set = 1;
        }
        break;
    case S_REGEN: /* still at the start facing the back wall; zombie 0 off to the cell wing (shut in) */
        if (!rack_set)
        {
            put_zombie(0, AT(11), AT(6), zombie_hp[0]);
            render();
            check_frame(0);
            rack_set = 1;
        }
        break;
    case S_WINDOW: /* in the guardhouse, 2.5 cells in front of the window (5, 6), facing it */
        if (!window_set)
        {
            put_player(AT(2), AT(6), START_ANGLE);
            put_zombie(0, AT(11), AT(6), zombie_hp[0]); /* off to the cell wing: shut in behind its doors */
            render();
            check_frame(0);
            window_set = 1;
            window_problems = view_problems();
            window_tall0 = window_tall;
        }
        if (story_wakes < 20)
            P2IN = (uint8_t)~SW_FWD; /* up to the window, until it stops you */
        else if (story_wakes < 32)
            P2IN = (uint8_t)~SW_LEFT; /* then turn left... */
        else if (story_wakes < 56)
            P2IN = (uint8_t)~SW_RIGHT; /* ...and right */
        break;
    case S_RACK_POOR:  /* at the rifle rack, facing it, with the points the story earned */
    case S_RACK_AIM:   /* ...with exactly 500, and zombie 0 0.7 cells in front of you */
    case S_RIFLE_RACK: /* ...with the rifle */
        if (!rack_set)
        {
            if (story == S_RACK_AIM)
            {
                points = m.points = RIFLE_PRICE;
                put_zombie(0, (RACK_X + 1) * FIX + 77, RACK_SPOT_Y, 1);
            }
            else if (story == S_RACK_POOR)
            {
                put_zombie(0, AT(11), AT(6), zombie_hp[0]); /* off to the cell wing again */
                /* first the edges of facing it: exactly 45 degrees off either way
                   (angles 160 and 96) shows the price, a step further (161, 95) the
                   labels (check_frame() checks the whole bar against the spec too) */
                static const uint8_t edge[4] = {160, 161, 96, 95};
                rack_edges = 0;
                for (int i = 0; i < 4; i++)
                {
                    put_player(RACK_SPOT_X, RACK_SPOT_Y, edge[i]);
                    render();
                    check_frame(0);
                    rack_edges += i % 2 ? label_row_says(NULL, 0) : label_row_says("BUY RIFLE 500", COLOR_RED);
                }
            }
            put_player(RACK_SPOT_X, RACK_SPOT_Y, 128);
            render();
            check_frame(0);
            rack_set = 1;
            rack_ammo = ammo;
            rack_ok = story == S_RACK_POOR  ? rack_edges == 4 && label_row_says("BUY RIFLE 500", COLOR_RED)
                      : story == S_RACK_AIM ? label_row_says("FIRE: BUY RIFLE 500", COLOR_YELLOW) && aim_at_wake == 0
                                            : label_row_says(NULL, 0);
        }
        press(gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_RACK_BUY: /* still at the rack: press once the round music plays, and again in round 3 */
        if (rack_set == 0 && round_state == ROUND_MUSIC && gun_state == GUN_IDLE && !fire_held_before)
        {
            press(1);
            rack_set = 1;
        }
        else if (rack_set == 2 && round_state == ROUND_PLAYING && gun_state == GUN_IDLE && !fire_held_before)
        {
            rack_ok = label_row_says("FIRE: BUY RIFLE 500", COLOR_YELLOW);
            swap_ammo = ammo; /* the pistol's rounds: they go on your back with it */
            if (showcase)
                save_png("rack_frame.png", inc_screen);
            points = m.points = RIFLE_PRICE; /* exactly the price (S_RACK_AIM left 560): enough */
            press(1);
            rack_set = 3;
        }
        break;
    case S_RIFLE_KILL: /* round 3: you at the start facing the door, zombie 0 outside with health 2 */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(START_X, START_Y, START_ANGLE);
            put_zombie(0, AT(8), AT(4), 2);
            render();
            check_frame(0);
            rack_ok = aim_at_wake == 0;
            rack_set = 1;
            press(1);
        }
        break;
    case S_RIFLE_EMPTY: /* at the start facing the back wall (not at the rack) */
        if (!rack_set)
        {
            put_player(START_X, START_Y, 128);
            render();
            check_frame(0);
            rack_set = 1;
        }
        if (showcase && rack_set == 1 && gun_state == GUN_IDLE && !fire_held_before)
        { /* before the first shot: the rack 1.5 cells off, the rifle in hand at rest */
            save_png("rifle_frame.png", inc_screen);
            rack_set = 2;
        }
        press(ammo == 0 || (gun_state == GUN_IDLE && !fire_held_before));
        break;
    case S_SWAP: /* at the start facing the back wall, zombies 1 and 2 off to the cell wing; forward and back */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_zombie(1, AT(11), AT(3), zombie_hp[1]);
            put_zombie(2, AT(12), AT(7), zombie_hp[2]);
            put_player(START_X, START_Y, 128);
            render();
            check_frame(0);
            swap_x = player.x;
            swap_y = player.y;
            sw = swap_count = swap_moved = 0;
            rack_set = 1;
        }
        if (rack_set && (sw < 6 || (sw >= 8 && sw < 11))) /* held 6 wakes, let go 2, held 3 */
            P2IN = (uint8_t)~(SW_FWD | SW_BACK);
        break;
    case S_SWAP_KICK: /* a shot; forward and back pressed the wake after (its flash), held 12 wakes */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            sw = swap_count = 0;
            rack_set = 1;
        }
        if (rack_set && sw == 0)
            press(1);
        else if (rack_set && sw < 13)
            P2IN = (uint8_t)~(SW_FWD | SW_BACK);
        break;
    case S_SWAP_RELOAD: /* swap; empty the pistol, hold fire; swap during the reload; let go; swap */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            swap_reload_wakes = 0;
            rack_set = 1;
        }
        if (rack_set == 1 || rack_set == 3 || rack_set == 5)
            P2IN = (uint8_t)~(SW_FWD | SW_BACK);
        else if (rack_set == 2)
        {
            if (ammo)
            { /* the pistol, just swapped in: the test empties it */
                ammo = m.ammo = 0;
                render();
                check_frame(0);
            }
            press(1); /* held: a click, then the reload */
        }
        break;
    case S_RACK_CARRIED: /* at the rifle's rack, facing it, the empty pistol in hand: a press; then swap */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(RACK_SPOT_X, RACK_SPOT_Y, 128);
            render();
            check_frame(0);
            rack_ok = label_row_says(NULL, 0); /* the labels: you carry the rifle */
            rack_set = 1;
        }
        if (rack_set == 1)
            press(gun_state == GUN_IDLE && !fire_held_before);
        else if (rack_set == 2)
            P2IN = (uint8_t)~(SW_FWD | SW_BACK);
        break;
    case S_CRATE_BACK: /* forward and back; then beside the crate with exactly 950: press at % 5 = 3 */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
            rack_set = 1;
        if (rack_set == 1)
            P2IN = (uint8_t)~(SW_FWD | SW_BACK);
        else if (rack_set == 2)
        { /* swapped: zombies 1 and 2 (alive) off to the quay's far west end, the points, the crate */
            put_zombie(1, AT(21), AT(1), zombie_hp[1]);
            put_zombie(2, AT(22), AT(1), zombie_hp[2]);
            points = m.points = CRATE_PRICE;
            put_player(CRATE_SPOT_X, CRATE_SPOT_Y, 0);
            render();
            check_frame(0);
            rack_ok = aim_at_wake == NO_ZOMBIE && label_row_says("FIRE: RANDOM GUN 950", COLOR_YELLOW);
            rack_set = 3;
        }
        if (rack_set == 3)
            press(gun_state == GUN_IDLE && !fire_held_before && wdt_ticks % 5 == RIFLE);
        break;
    case S_SHOTGUN_POOR: /* at the shotgun's rack, facing it, with the rifle and the points the story has */
    case S_SHOTGUN_BUY:  /* ...with exactly 2500 */
        if (!rack_set)
        {
            if (story == S_SHOTGUN_POOR)
            { /* zombies 1 and 2 (dead or alive) off to the cell wing: shut in behind its doors */
                put_zombie(1, AT(11), AT(3), zombie_hp[1]);
                put_zombie(2, AT(12), AT(7), zombie_hp[2]);
            }
            else
                points = m.points = SHOTGUN_PRICE;
            put_player(SHOTGUN_SPOT_X, SHOTGUN_SPOT_Y, SHOTGUN_FACING);
            render();
            check_frame(0);
            rack_set = 1;
            rack_ammo = ammo;
            rack_ok = story == S_SHOTGUN_POOR ? label_row_says("BUY SHOTGUN 2500", COLOR_RED)
                                              : label_row_says("FIRE:BUY SHOTGUN 2500", COLOR_YELLOW);
            if (showcase && story == S_SHOTGUN_BUY)
                save_png("shotgun_rack_frame.png", inc_screen);
        }
        press(gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_SHOTGUN_KILL: /* in the boathouse facing its door, zombie 0 just outside with health 6: fire twice */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(AT(19), AT(3), 0);
            put_zombie(0, AT(21), AT(3), 6);
            render();
            check_frame(0);
            rack_ok = aim_at_wake == 0;
            if (showcase)
                save_png("shotgun_frame.png", inc_screen);
            rack_set = 1;
        }
        press(rack_set && gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_SHOTGUN_EMPTY: /* once the gun is at rest and fire let go: press, and hold it until reloaded */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
            rack_set = 1;
        press(rack_set && ammo == 0);
        break;
    case S_SHOTGUN_RACK: /* with the shotgun: at the rifle's rack (its price), then at the shotgun's: press */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(RACK_SPOT_X, RACK_SPOT_Y, 128);
            render();
            check_frame(0);
            int rifle_price = label_row_says("BUY RIFLE 500", COLOR_RED);
            put_player(SHOTGUN_SPOT_X, SHOTGUN_SPOT_Y, SHOTGUN_FACING);
            render();
            check_frame(0);
            rack_ok = rifle_price && label_row_says(NULL, 0);
            rack_set = 1;
        }
        press(rack_set && gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_CRATE_POOR:    /* beside the crate, facing it, with the shotgun and the story's 70 points */
    case S_CRATE_NOTHING: /* ...with exactly 950: press when the clock says nothing (% 5 = 0) */
    case S_CRATE_SAME:    /* ...the shotgun (% 5 = 4) */
    case S_CRATE_RIFLE:   /* ...the rifle (% 5 = 3) */
    case S_CRATE_KEEP:    /* the upgraded rifle with 7 rounds left: the rifle again (% 5 = 3) */
    case S_CRATE_SMG:     /* ...the submachine gun (% 5 = 1) */
    case S_CRATE_HARPOON: /* ...the harpoon gun (% 5 = 2) */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            if (story == S_CRATE_POOR)
            { /* zombies 1 and 2 (alive) off to the cell wing: shut in behind its doors */
                put_zombie(1, AT(11), AT(3), zombie_hp[1]);
                put_zombie(2, AT(12), AT(7), zombie_hp[2]);
                /* the 4 sides, exactly 45 degrees off and a step past, a corner cell, the crate's own */
                static const struct
                {
                    int dx, dy;
                    uint8_t angle;
                    int shows;
                } spot[10] = {{-1, 0, 0, 1},   {0, -1, 64, 1},  {1, 0, 128, 1}, {0, 1, 192, 1},
                              {-1, 0, 32, 1},  {-1, 0, 224, 1}, {-1, 0, 33, 0}, {-1, 0, 223, 0},
                              {-1, -1, 32, 0}, {0, 0, 0, 0}};
                crate_sides = 0;
                for (int k = 0; k < 10; k++)
                {
                    put_player(AT(CRATE_X + spot[k].dx), AT(CRATE_Y + spot[k].dy), spot[k].angle);
                    render();
                    check_frame(0);
                    crate_sides += spot[k].shows ? label_row_says("RANDOM GUN 950", COLOR_RED)
                                                 : label_row_says(NULL, 0);
                }
            }
            else
                points = m.points = CRATE_PRICE;
            if (story == S_CRATE_KEEP || story == S_CRATE_HARPOON)
            { /* zombies 1 and 2 (alive) off to the quay's far west end again */
                put_zombie(1, AT(21), AT(1), zombie_hp[1]);
                put_zombie(2, AT(22), AT(1), zombie_hp[2]);
            }
            if (story == S_CRATE_KEEP)
                ammo = m.ammo = 7; /* 7 rounds left in the upgraded rifle */
            put_player(CRATE_SPOT_X, CRATE_SPOT_Y, 0);
            render();
            check_frame(0);
            rack_set = 1;
            rack_ammo = ammo;
            rack_ok = aim_at_wake == NO_ZOMBIE &&
                      (story == S_CRATE_POOR ? crate_sides == 10 && label_row_says("RANDOM GUN 950", COLOR_RED)
                                             : label_row_says("FIRE: RANDOM GUN 950", COLOR_YELLOW));
            if (showcase && story == S_CRATE_NOTHING)
                save_png("crate_frame.png", inc_screen);
        }
        {
            int want = story == S_CRATE_NOTHING ? PISTOL
                       : story == S_CRATE_SAME    ? SHOTGUN
                       : story == S_CRATE_SMG     ? SMG
                       : story == S_CRATE_HARPOON ? HARPOON
                                                  : RIFLE;
            press(rack_set && gun_state == GUN_IDLE && !fire_held_before &&
                  (story == S_CRATE_POOR || wdt_ticks % 5 == want)); /* the clock the press will see */
        }
        break;
    case S_DOORS_POOR: /* every new thing for sale, from the cell in front of it; then a press at the door */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            /* zombies 1 and 2 (alive) off to the quay's far west end: they end up shut in the boathouse */
            put_zombie(1, AT(22), AT(1), zombie_hp[1]);
            put_zombie(2, AT(21), AT(1), zombie_hp[2]);
            static const struct
            {
                int x, y;
                uint8_t angle;
                const char *row; /* the price, red; NULL: the labels */
            } spot[11] = {{8, 4, 32, "OPEN DOORS 750"},    {8, 4, 33, NULL},
                          {8, 4, 224, "OPEN DOORS 750"},   {8, 4, 223, NULL},
                          {11, 11, 192, "OPEN DOORS 750"}, {11, 2, 192, "FAST RELOAD 1500"},
                          {8, 15, 128, "OPEN DOOR 1000"},  {2, 28, 128, "THICK SKIN 2500"},
                          {10, 15, 0, "RUN FASTER 1500"},  {12, 2, 192, "RAPID FIRE 2500"},
                          {11, 29, 64, "SPARE LIFE 2000"}};
            sale_spots = 0;
            for (int k = 0; k < 11; k++)
            {
                put_player(AT(spot[k].x), AT(spot[k].y), spot[k].angle);
                render();
                check_frame(0);
                sale_spots += spot[k].row ? label_row_says(spot[k].row, COLOR_RED) : label_row_says(NULL, 0);
            }
            put_player(AT(8), AT(4), 0);
            render();
            check_frame(0);
            rack_set = 1;
            rack_ammo = ammo;
            rack_ok = aim_at_wake == NO_ZOMBIE && sale_spots == 11 && label_row_says("OPEN DOORS 750", COLOR_RED);
            if (showcase)
                save_png("doors_frame.png", inc_screen);
        }
        press(rack_set && gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_DOORS_BUY:  /* ...with exactly 750: a press; then walk forward through the doorway */
    case S_RELOAD_BUY: /* the fast-reload machine, with exactly 1500 */
    case S_LIGHT_BUY:  /* the chapel's doors, with exactly 1000; then walk in */
    case S_SKIN_BUY:   /* in the infirmary, at the thick-skin machine, with exactly 2500 */
    case S_RUN_BUY:    /* the watch tower's machine, with exactly 1500 */
    case S_RAPID_BUY:  /* the machine beside the fast-reload machine, with exactly 2500 */
    case S_LIFE_BUY:    /* the mess wing's machine, with exactly 2000 */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            static const struct
            {
                int step, x, y;
                uint8_t angle;
                unsigned price;
                const char *row; /* the label row then, yellow */
                const char *png;
            } scene[7] = {
                {S_DOORS_BUY, 8, 4, 0, DOORS_PRICE, "FIRE: OPEN DOORS 750", NULL},
                {S_RELOAD_BUY, 11, 2, 192, RELOAD_PRICE, "FIRE:FAST RELOAD 1500", "reload_machine_frame.png"},
                {S_LIGHT_BUY, 8, 15, 128, DOOR_PRICE, "FIRE: OPEN DOOR 1000", "chapel_frame.png"},
                {S_SKIN_BUY, 2, 28, 128, SKIN_PRICE, "FIRE: THICK SKIN 2500", "skin_machine_frame.png"},
                {S_RUN_BUY, 10, 15, 0, RUN_PRICE, "FIRE: RUN FASTER 1500", "run_machine_frame.png"},
                {S_RAPID_BUY, 12, 2, 192, RAPID_PRICE, "FIRE: RAPID FIRE 2500", "rapid_machine_frame.png"},
                {S_LIFE_BUY, 11, 29, 64, LIFE_PRICE, "FIRE: SPARE LIFE 2000", "life_machine_frame.png"},
            };
            int k = 0;
            while (scene[k].step != story)
                k++;
            points = m.points = scene[k].price;
            put_player(AT(scene[k].x), AT(scene[k].y), scene[k].angle);
            render();
            check_frame(0);
            rack_set = 1;
            rack_ammo = ammo;
            hp_before = player_hp;
            rack_ok = aim_at_wake == NO_ZOMBIE && label_row_says(scene[k].row, COLOR_YELLOW);
            if (showcase && scene[k].png)
                save_png(scene[k].png, inc_screen);
        }
        if (rack_set == 1)
            press(gun_state == GUN_IDLE && !fire_held_before);
        else if (rack_set == 2)
            P2IN = (uint8_t)~SW_FWD;
        break;
    case S_FAST_RELOAD: /* still at the machine: the test empties the rifle; press and hold fire until reloaded */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            ammo = m.ammo = 0;
            render();
            check_frame(0);
            rack_set = 1;
        }
        press(rack_set && ammo == 0);
        break;
    case S_MAP: /* in the chapel facing out of its doors, zombie 1 3 cells off: hold both turn buttons */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(AT(5), AT(15), 0);
            put_zombie(1, AT(8), AT(15), zombie_hp[1]);
            render();
            check_frame(0);
            map_aimed = aim_at_wake == 1;
            map_x = player.x;
            map_y = player.y;
            map_frames0 = map_frames;
            map_errors0 = map_errors;
            map_dots0 = map_dots;
            map_wakes = map_shot = 0;
            map_still = 1;
            rack_set = 1;
        }
        if (rack_set == 1)
        {
            P2IN = (uint8_t)~(SW_LEFT | SW_RIGHT);
            press(map_wakes == 8); /* one press, in the 9th wake of the map */
        }
        break;
    case S_PAP_POOR: /* inside the chapel at the upgrade machine, facing it, with the rifle and 0 points */
    case S_PAP_BUY:  /* ...with exactly 3000 */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            if (story == S_PAP_POOR)
            { /* zombies 1 and 2 (alive) off to the quay's far west end: they end up shut in the boathouse */
                put_zombie(1, AT(22), AT(1), zombie_hp[1]);
                put_zombie(2, AT(21), AT(1), zombie_hp[2]);
            }
            else
                points = m.points = (uint16_t)spec_price(PAP);
            put_player(AT(2), AT(15), 128);
            render();
            check_frame(0);
            rack_set = 1;
            rack_ammo = ammo;
            rack_ok = aim_at_wake == NO_ZOMBIE && (story == S_PAP_POOR
                                                       ? label_row_says("UPGRADE GUN 3000", COLOR_RED)
                                                       : label_row_says("FIRE:UPGRADE GUN 3000", COLOR_YELLOW));
            if (showcase && story == S_PAP_BUY)
                save_png("pap_frame.png", inc_screen);
        }
        press(rack_set && gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_PAP_KILL: /* inside the chapel facing out of its doors; zombie 0 3 cells off with health 5 */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(AT(5), AT(15), 0);
            put_zombie(0, AT(8), AT(15), 5);
            render();
            check_frame(0);
            rack_ok = aim_at_wake == 0;
            story_shots = 0;
            if (showcase)
                save_png("upgraded_frame.png", inc_screen);
            rack_set = 1;
        }
        press(rack_set && gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_PAP_RELOAD: /* the test empties the upgraded rifle; press and hold fire until reloaded */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            ammo = m.ammo = 0;
            story_clicks = 0;
            render();
            check_frame(0);
            rack_set = 1;
        }
        press(rack_set && ammo == 0);
        break;
    case S_SMG_FIRE: /* the machine's price back; at the start facing the door, zombies 0 and 1 lined up outside
                        (health 3 and 5): hold fire */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(AT(2), AT(15), 128);
            render();
            check_frame(0);
            int machine = label_row_says("UPGRADE GUN 3000", COLOR_RED);
            put_player(START_X, START_Y, START_ANGLE);
            put_zombie(0, AT(6), AT(4), 3);
            put_zombie(1, AT(8), AT(4), 5);
            for (int i = 0; i < 2; i++)
                zombie_flash[i] = m.flash[i] = zombie_sink[i] = m.sink[i] = 0;
            render();
            check_frame(0);
            rack_ok = machine && straight_ahead(0) == 2 && straight_ahead(1) == 2 && aim_at_wake == 0 &&
                      aim_all_at_wake == 3;
            if (showcase)
                save_png("smg_frame.png", inc_screen);
            smg_wakes = smg_shots = smg_hits = smg_kills = smg_auto = 0;
            rack_set = 1;
        }
        press(rack_set && smg_wakes < SMG_HOLD);
        break;
    case S_HARPOON: /* at the start facing the door; zombie 1 3 cells off (health 8), zombie 0 5 (health 4) */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            put_player(START_X, START_Y, START_ANGLE);
            put_zombie(1, AT(6), AT(4), 8);
            put_zombie(0, AT(8), AT(4), 4);
            for (int i = 0; i < 2; i++)
                zombie_flash[i] = m.flash[i] = zombie_sink[i] = m.sink[i] = 0;
            render();
            check_frame(0);
            rack_ok = straight_ahead(0) == 2 && straight_ahead(1) == 2 && aim_at_wake == 1 && aim_all_at_wake == 3;
            if (showcase)
                save_png("harpoon_frame.png", inc_screen);
            rack_set = 1;
        }
        press(rack_set && gun_state == GUN_IDLE && !fire_held_before);
        break;
    case S_WALK: /* past the chapel, facing +y along open ground: hold forward for WALK_WAKES wakes */
    case S_RUN:  /* the same with the running upgrade */
        if (!rack_set)
        {
            put_player(AT(8), AT(12), 64);
            put_zombie(1, AT(22), AT(1), zombie_hp[1]); /* the living zombies off to the quay's far west end */
            put_zombie(2, AT(21), AT(1), zombie_hp[2]);
            render();
            check_frame(0);
            walk_x = player.x;
            walk_y = player.y;
            walk_ok = walk_wakes = 0;
            rack_set = 1;
        }
        P2IN = (uint8_t)~SW_FWD;
        break;
    case S_RAPID: /* still at the machine: the harpoon gun full (3), a press each time it is back at rest;
                     then, empty, fire held till it has reloaded */
        if (!rack_set && gun_state == GUN_IDLE && !fire_held_before)
        {
            ammo = m.ammo = 3;
            render();
            check_frame(0);
            rapid_wakes = rapid_n = rapid_flash = rapid_recoil = 0;
            rack_set = 1;
        }
        press(rack_set == 2 || (rack_set && ammo && gun_state == GUN_IDLE && !fire_held_before));
        break;
    case S_LIFE: /* still at the spare-life machine: 1 HP, zombie 1 a quarter cell away */
        if (!rack_set)
        {
            player_hp = m.hp_player = 1;
            bite_cooldown = m.cooldown = 0;
            regen_wait = m.regen = REGEN_DELAY; /* (no health back before the bite) */
            put_zombie(1, player.x + FIX / 4, player.y, zombie_hp[1] ? zombie_hp[1] : 1);
            render();
            check_frame(0);
            rack_set = 1;
        }
        break;
    case S_POWER:
        power_plan();
        break;
    case S_KINDS: /* rounds 5, 10, 15, 30 and 435, each from the round before with every zombie gone */
        if (rack_set == 0 || rack_set == 4 || rack_set == 6 || rack_set == 22 || rack_set == 9)
        { /* on the quay facing north; the round before, every zombie gone: the round music, then the round */
            round_num = m.round = rack_set == 0    ? 4
                                  : rack_set == 4  ? 9
                                  : rack_set == 6  ? 14
                                  : rack_set == 22 ? 29
                                                   : 434;
            kinds = spec_kinds(round_num); /* that round's kinds, as start_round() would have left them (the */
            for (int c = 0; c < NUM_COLS; c++) /* boss's fog goes with them), and every column redrawn, as  */
                last_wall[c] = 0xFF;           /* every new round redraws them                              */
            for (uint8_t i = 0; i < NUM_ZOMBIES; i++)
            {
                put_zombie(i, spec_spawn[i][0] * FIX + FIX / 2, spec_spawn[i][1] * FIX + FIX / 2, 0);
                zombie_flash[i] = m.flash[i] = 0;
                zombie_sink[i] = m.sink[i] = 0;
            }
            put_player(KINDS_SPOT_X, KINDS_SPOT_Y, 128);
            render();
            check_frame(0);
            rack_set++;
        }
        else if (rack_set == 20)
        { /* round 10: the boss half a cell past the darkness (BOSS_SIGHT ahead), straight north, in the open */
            put_zombie(0, KINDS_SPOT_X - BOSS_SIGHT - FIX / 2, AT(22), zombie_hp[0]);
            render();
            check_frame(0);
            long hidden = zombie_pixels(0, NULL, NULL);
            int dark = 0, flat = 1, want_h = spec_dark_h(); /* the black columns, each want_h px tall */
            for (int c = 0; c < NUM_COLS; c++)
                if (!true_look[c])
                {
                    dark++;
                    flat &= true_wall[c] == want_h;
                }
            note(want_h && !hidden && flat && dark >= NUM_COLS / 4,
                 "the boss's darkness: the boss %.2f cells off, past BOSS_SIGHT (%.2f cells), not a pixel of it"
                 " (%ld); %d of %d columns black in its place, every one %d px tall, as a wall %.2f cells off:"
                 " the darkness flat, as far ahead in every column", (BOSS_SIGHT + FIX / 2) / 256.0,
                 BOSS_SIGHT / 256.0, hidden, dark, NUM_COLS, want_h, BOSS_SIGHT / 256.0);
            put_zombie(0, AT(17) - FIX / 4, AT(22), zombie_hp[0]); /* 5 1/4 cells off: nearer than the darkness */
            render();
            check_frame(0);
            if (showcase)
                save_png("boss_frame.png", inc_screen);
            long coat[4], shown = zombie_pixels(0, &boss_px, coat);
            long walls = boss_fog_walls();
            note(shown >= 100 && coat[3] >= 5 && !coat[0] && !coat[1] && !coat[2] && walls >= 500,
                 "the boss's fog: the boss 5 1/4 cells off, nearer than the darkness (%ld pixels of it), in"
                 " the darkest fog, its coat 3 steps darker (%ld pixels of it; in any other round 5 1/4 cells"
                 " are 1 step: %ld), as dark as 10 1/2 cells away; and %ld pixels of wall darker than the fog"
                 " of any other round would make them", shown, coat[3], coat[1], walls);
            kinds_prev[0] = zombie_pos[0];
            kinds_clock = clock_used;
            kinds_wakes = kinds_steps_ok = kinds_steps = 0;
            rack_set = 21;
        }
        else if (rack_set >= 24 && rack_set <= 27)
        { /* round 10, the growl: you on the quay, the boss put back in its spot before every wake (so it
             never comes to bite): 1 1/2 cells north, you facing south (behind you), then north (in front);
             2 1/4 cells north, you facing south; half a cell north and 1 1/4 cells west, you facing north
             (its middle past the edge of the screen: off the side). In the open, every one */
            static const int16_t spot[4][2] = {
                {-3 * FIX / 2, 0}, {-3 * FIX / 2, 0}, {-9 * FIX / 4, 0}, {-FIX / 2, -5 * FIX / 4}};
            static const uint8_t facing[4] = {0, 128, 0, 128};
            int k = rack_set - 24;
            put_player(KINDS_SPOT_X, KINDS_SPOT_Y, facing[k]);
            put_zombie(0, KINDS_SPOT_X + spot[k][0], KINDS_SPOT_Y + spot[k][1], zombie_hp[0]);
            render();
            check_frame(0);
        }
        else if (rack_set == 28)
        { /* its reward: the boss, dead, sinks out of sight 1 1/2 cells north in the next wake, a boost
             running (another kind than the one due), with the clock (% 15) at 3 or more: an ordinary zombie
             would leave nothing then, nor while a boost runs */
            reward_roll = wdt_ticks % SPEC_ROLL;
            if (reward_roll < 3)
                break;
            reward_kind = POWER_AMMO + wdt_ticks % 3;
            reward_boost = reward_kind % 3 + 1;
            put_player(KINDS_SPOT_X, KINDS_SPOT_Y, 128);
            put_zombie(0, KINDS_SPOT_X - 3 * FIX / 2, KINDS_SPOT_Y, 0);
            zombie_flash[0] = m.flash[0] = 0;
            zombie_sink[0] = m.sink[0] = 1;
            power = m.power = (uint8_t)reward_boost;
            power_time = m.power_time = 20;
            render();
            check_frame(0);
            rack_set = 29;
        }
        else if (rack_set == 30 && !growl_wakes)
        { /* then you turn around (facing south): its power-up lies 1 1/2 cells behind you */
            put_player(KINDS_SPOT_X, KINDS_SPOT_Y, 0);
            render();
            check_frame(0);
        }
        else if (rack_set == 2)
        { /* round 5: the brute and the runner 6 cells north, a cell to either side, in the open; the
             other three off to the quay's far west end */
            put_zombie(0, AT(16), AT(21), zombie_hp[0]);
            put_zombie(4, AT(16), AT(23), zombie_hp[4]);
            static const uint8_t park[3][2] = {{21, 1}, {21, 2}, {22, 1}};
            for (uint8_t i = 1; i < 4; i++)
                put_zombie(i, AT(park[i - 1][0]), AT(park[i - 1][1]), zombie_hp[i]);
            render();
            check_frame(0);
            for (int i = 0; i < NUM_ZOMBIES; i++)
                kinds_prev[i] = zombie_pos[i];
            kinds_clock = clock_used;
            kinds_wakes = kinds_steps_ok = kinds_steps = 0;
            rack_set = 3;
        }
        else if (rack_set == 8)
        { /* round 15: all five side by side, 3 cells north: the brute, three ordinary zombies, the runner */
            put_player(KINDS_SPOT_X, KINDS_SPOT_Y, 128);
            for (uint8_t i = 0; i < NUM_ZOMBIES; i++)
                put_zombie(i, AT(19), AT(22) + (i - 2) * 280, zombie_hp[i]);
            render();
            check_frame(0);
            if (showcase)
                save_png("kinds_frame.png", inc_screen);
            long px[3] = {0, 0, 0}; /* the 3D view's pixels in each kind's shirt color (color 15), at any fog step */
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < SCR_W; x++)
                    for (int k = 0; k < 3; k++)
                        for (uint8_t f = 0; f <= 3; f++)
                            px[k] += inc_screen[VIEW_Y + y][x] == darken(spec_look(k)->palette[15], f);
            note(kinds_r15 && px[NORMAL] >= 60 && px[RUNNER] >= 20 && px[BRUTE] >= 20,
                 "round 15: zombie 0 is a brute with health 9 (3 x 3), zombies 1 to 3 ordinary zombies and"
                 " zombie 4, the last, a runner, each with health 3; side by side 3 cells away, each in its"
                 " own colors: %ld pixels of the brute's orange jumpsuit, %ld of the zombies' blue-gray"
                 " shirts, %ld of the runner's red track top",
                 px[BRUTE], px[NORMAL], px[RUNNER]);
            long walls = boss_fog_walls();
            int dark = dark_columns();
            note(tune_r15 && walls >= 1000 && !dark,
                 "round 15 is no boss fight: the round music before it (round_tune, %ld ticks), the boss's fog"
                 " gone (%ld pixels of wall it would have darkened show in the fog of any other round), and"
                 " its darkness: no column black (%d)", tune_ticks(round_tune), walls, dark);
            rack_set = 22;
        }
        else if (rack_set == 10 && round_state == ROUND_MUSIC && gun_state == GUN_IDLE && music_sw < 3)
        { /* the round music before round 435: forward and back pressed, let go, pressed again */
            if (music_sw < 0)
            {
                music_hand = gun_kind;
                music_back = game_back();
                music_sw = 0;
            }
            if (music_sw != 1)
                P2IN = (uint8_t)~(SW_FWD | SW_BACK);
            music_sw++;
        }
        break;
    case S_DEATH: /* 1 HP, zombie 1 a quarter cell away, a double-points boost running; at GAME OVER let
                     go, then press */
        if (!rack_set)
        {
            player_hp = m.hp_player = 1;
            bite_cooldown = m.cooldown = 0;
            regen_wait = m.regen = REGEN_DELAY; /* (no health back before the bite) */
            points = m.points = 70; /* (the crate took the rest) the GAME OVER screen must show these */
            power = m.power = POWER_DOUBLE; /* (the restart must end it) */
            power_time = m.power_time = SPEC_BOOST_SECONDS;
            put_zombie(1, player.x + FIX / 4, player.y, zombie_hp[1] ? zombie_hp[1] : 1);
            render();
            check_frame(0);
            rack_set = 1;
        }
        if (game_state == GAME_OVER && over_at >= 0)
            press(story_wakes - over_at >= 3);
        break;
    case S_LINEUP: /* you at the start facing the door; zombies 0 and 1 outside, 3 and 5 cells away */
        if (gun_state == GUN_IDLE && fire_held_before == 0)
        {
            uint8_t aim[2];
            int in_sight = 1;
            for (uint8_t near = 0; near < 2; near++)
            {
                put_player(START_X, START_Y, START_ANGLE);
                put_zombie(near, AT(6), AT(4), 1);
                put_zombie(1 - near, AT(8), AT(4), 1);
                render();
                check_frame(0);
                in_sight &= straight_ahead(0) == 2 && straight_ahead(1) == 2;
                aim[near] = aim_zombie;
            }
            note(in_sight && aim[0] == 0 && aim[1] == 1,
                 "round 2, zombies 0 and 1 lined up straight ahead 3 and 5 cells away: the crosshair is on"
                 " the nearer one (zombie 0 in front: aims at %d; zombie 1 in front: aims at %d)",
                 aim[0], aim[1]);
            story_next(S_LINEUP_SHOT); /* zombie 1 in front: fire */
            press(1);
        }
        break;
    default:
        break;
    }
}

/* ================================================================ */
/*  End of the run                                                  */
/* ================================================================ */

/* start_round()'s spawn cells against the spec's (model_spawn()), for every clock value (256), with you
   at each spawn cell's middle, at the start and at SPAWN_SPOTS random open spots. The game's state that
   start_round() changes (and the model's zombies) are put back after. Returns the cases where any
   zombie starts elsewhere; *cases: how many there were */
#define SPAWN_SPOTS 60
static long check_spawns(long *cases)
{
    uint16_t round_was = round_num;
    uint16_t kinds_was = kinds;
    uint8_t state_was = round_state, ticks_was = wdt_ticks;
    uint8_t hp_was[NUM_ZOMBIES], flash_was[NUM_ZOMBIES], sink_was[NUM_ZOMBIES], slide_was[NUM_ZOMBIES];
    Pos pos_was[NUM_ZOMBIES], model_was[NUM_ZOMBIES];
    int16_t px_was = player.x, py_was = player.y;
    memcpy(hp_was, zombie_hp, sizeof hp_was);
    memcpy(flash_was, zombie_flash, sizeof flash_was);
    memcpy(sink_was, zombie_sink, sizeof sink_was);
    memcpy(slide_was, zombie_slide, sizeof slide_was);
    memcpy(pos_was, zombie_pos, sizeof pos_was);
    memcpy(model_was, m.z, sizeof model_was);
    long bad = 0;
    *cases = 0;
    for (int spot = 0; spot < SPEC_SPAWNS + 1 + SPAWN_SPOTS; spot++)
    {
        int x = START_X, y = START_Y;
        if (spot < SPEC_SPAWNS)
        {
            x = spec_spawn[spot][0] * FIX + FIX / 2;
            y = spec_spawn[spot][1] * FIX + FIX / 2;
        }
        else if (spot > SPEC_SPAWNS)
            do
            {
                x = (int)(rnd() % (MAP_WIDTH * FIX));
                y = (int)(rnd() % (MAP_HEIGTH * FIX));
            } while (!open_spot(x, y));
        player.x = (int16_t)x;
        player.y = (int16_t)y;
        for (int t = 0; t < 256; t++)
        {
            wdt_ticks = (uint8_t)t;
            start_round();
            model_spawn(NUM_ZOMBIES, t, x, y);
            for (int i = 0; i < NUM_ZOMBIES; i++)
                if (zombie_pos[i].x != m.z[i].x || zombie_pos[i].y != m.z[i].y)
                {
                    if (++bad <= 3)
                        printf("  spawns: clock %d, you at (%d,%d): zombie %d starts at (%d,%d), the spec says"
                               " (%d,%d)\n",
                               t, x, y, i, zombie_pos[i].x, zombie_pos[i].y, m.z[i].x, m.z[i].y);
                    break;
                }
            (*cases)++;
        }
    }
    round_num = round_was;
    kinds = kinds_was;
    round_state = state_was;
    wdt_ticks = ticks_was;
    memcpy(zombie_hp, hp_was, sizeof hp_was);
    memcpy(zombie_flash, flash_was, sizeof flash_was);
    memcpy(zombie_sink, sink_was, sizeof sink_was);
    memcpy(zombie_slide, slide_was, sizeof slide_was);
    memcpy(zombie_pos, pos_was, sizeof pos_was);
    memcpy(m.z, model_was, sizeof model_was);
    player.x = px_was;
    player.y = py_was;
    return bad;
}

/* zombie_step() against the spec's (model_zombie_step()): zombie 0 at SLIDE_SPOTS random spots in open
   cells (anywhere in the cell, so near walls too), as each kind (its speed), in each way of getting round
   a wall (zombie_slide), with the doors shut and open, and you at a random open spot, level with it in x,
   level with it in y, or right where it is: the same step and the same state after it. The game's state
   it uses (and the model's) is put back after. Returns the cases that differ; *cases: how many there were */
#define SLIDE_SPOTS 300
static long check_slides(long *cases)
{
    static const uint8_t states[] = {0, ALONG_X, ALONG_Y, ALONG_X | BACK, ALONG_Y | BACK, CROSSING | ALONG_X,
                                     CROSSING | ALONG_Y};
    uint16_t kinds_was = kinds;
    uint8_t owned_was = owned, model_owned_was = m.owned;
    uint8_t slide_was = zombie_slide[0], model_slide_was = m.slide[0];
    Pos pos_was = zombie_pos[0], model_was = m.z[0];
    int16_t px_was = player.x, py_was = player.y;
    long bad = 0;
    *cases = 0;
    for (int spot = 0; spot < SLIDE_SPOTS; spot++)
    {
        int x, y, ox, oy; /* (x, y): the zombie; (ox, oy): an open spot for you */
        do
        {
            x = (int)(rnd() % (MAP_WIDTH * FIX));
            y = (int)(rnd() % (MAP_HEIGTH * FIX));
        } while (!empty_cell(x / FIX, y / FIX));
        do
        {
            ox = (int)(rnd() % (MAP_WIDTH * FIX));
            oy = (int)(rnd() % (MAP_HEIGTH * FIX));
        } while (!open_spot(ox, oy));
        for (int doors = 0; doors < 2; doors++)
            for (int k = NORMAL; k <= BOSS; k++)
                for (int st = 0; st < (int)sizeof states; st++)
                    for (int you = 0; you < 4; you++)
                    {
                        int px = (you & 1) ? x : ox, py = (you & 2) ? y : oy; /* 1: level in x, 2: in y */
                        owned = m.owned = (uint8_t)(doors ? 3 : 0); /* (bits 0 and 1: the two doors' sets) */
                        kinds = (uint16_t)k; /* zombie 0's kind */
                        zombie_pos[0].x = m.z[0].x = (int16_t)x;
                        zombie_pos[0].y = m.z[0].y = (int16_t)y;
                        zombie_slide[0] = m.slide[0] = states[st];
                        player.x = (int16_t)px;
                        player.y = (int16_t)py;
                        zombie_step(0);
                        model_zombie_step(0, spec_speed(k), px, py);
                        (*cases)++;
                        if (zombie_pos[0].x != m.z[0].x || zombie_pos[0].y != m.z[0].y ||
                            zombie_slide[0] != m.slide[0])
                        {
                            if (++bad <= 3)
                                printf("  zombie steps: a %s at (%d,%d), slide %d, doors %s, you at (%d,%d): the"
                                       " game steps to (%d,%d), slide %d; the spec says (%d,%d), slide %d\n",
                                       kind_name(k), x, y, states[st], doors ? "open" : "shut", px, py,
                                       zombie_pos[0].x, zombie_pos[0].y, zombie_slide[0], m.z[0].x, m.z[0].y,
                                       m.slide[0]);
                        }
                    }
    }
    kinds = kinds_was;
    owned = owned_was;
    m.owned = model_owned_was;
    zombie_slide[0] = slide_was;
    m.slide[0] = model_slide_was;
    zombie_pos[0] = pos_was;
    m.z[0] = model_was;
    player.x = px_was;
    player.y = py_was;
    return bad;
}

/* Sprites must sit where the walls' rays put them: a sprite is drawn centered on
   the screen x whose ray (worked out exactly like render_world() does) points at
   it. Random spots 1..12 cells ahead with nothing in the way, using the zombie.
   Returns the worst error in pixels; *tested = spots drawn fully on the screen.
   Sprites must also stand on the floor: a solid test picture one wall tall
   (texels = its height), drawn at the same spot, must cover exactly the rows a
   wall at that distance covers: a wall `cell` = WALL_SCALE * 256 / forward px
   tall, centered in the 3D view, is its rows (VIEW_H - cell) / 2 .. that + cell
   - 1 (the screen's are VIEW_Y lower), cut off at the top and bottom of the view. *floor_err = the worst error in
   rows (top or bottom), *floor_tested = spots where it was drawn.
   Run at the end: it moves the player and scribbles on the column state. */
#define PROJECTION_LIMIT 3.0 /* rounding: 2-px columns (~2 px) plus the x256 math (~0.7 px) */
#define FLOOR_LIMIT 0        /* rows: 8 picture rows of cell * 32 / 256 px each land exactly */
static const uint8_t solid_mask[8][4] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1},
                                         {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}};
static const uint16_t solid_palette[2] = {0, COLOR_WHITE};
static const Sprite solid_sprite = {4, 8, 2, &solid_mask[0][0], solid_palette};

static double check_projection(int spots, int *tested, double *floor_err, int *floor_tested)
{
    double worst = 0;
    *tested = 0;
    *floor_err = 0;
    *floor_tested = 0;
    gun_state = GUN_RELOAD; /* the gun lowered: it would hide the bottom of some test pictures */
    for (int n = 0; n < spots; n++)
    {
        player.angle = (uint8_t)rnd();
        update_vectors(&player);
        player.x = (int16_t)(8 * FIX + rnd() % (8 * FIX));
        player.y = (int16_t)(8 * FIX + rnd() % (16 * FIX));
        double f = 1.0 + (rnd() % 1101) / 100.0;             /* 1..12 cells ahead */
        double s = f * ((int)(rnd() % 1801) - 900) / 1000.0; /* up to 0.9 * f to the side */
        double dx = player.dir_x / 256.0, dy = player.dir_y / 256.0; /* right = (dy, -dx) */
        int16_t sx = (int16_t)lround(player.x + (f * dx + s * dy) * FIX);
        int16_t sy = (int16_t)lround(player.y + (f * dy - s * dx) * FIX);
        int32_t rx = sx - player.x, ry = sy - player.y;

        double expect = -1;
        int64_t prev = 0;
        for (int col = 0; col < NUM_COLS; col++)
        {
            int16_t camX = (int16_t)((((int32_t)col * 2 + 1) * FIX) / NUM_COLS) - FIX;
            int16_t rayX = player.dir_x + (int16_t)(((int32_t)PLANE_X * camX) >> 8);
            int16_t rayY = player.dir_y + (int16_t)(((int32_t)PLANE_Y * camX) >> 8);
            int64_t cross = (int64_t)rayX * ry - (int64_t)rayY * rx; /* which side of the ray */
            if (col > 0 && (prev < 0) != (cross < 0))
            {
                double t = (double)prev / (double)(prev - cross);
                expect = (col - 1) * COL_WIDTH + COL_WIDTH / 2.0 + t * COL_WIDTH;
                break;
            }
            prev = cross;
        }
        if (expect < 0)
            continue;

        /* the solid wall-tall picture first: which rows does it cover? */
        memset(last_wall, 0, sizeof last_wall); /* height 0 everywhere: no wall in the way */
        spi_flush(); /* (the last zombie's last pixel is still on its way to the screen) */
        memset(painted, 0, sizeof painted);
        draw_sprite(sx, sy, &solid_sprite, solid_sprite.height, 0, 0);
        spi_flush();
        int top = -1, bottom = -1;
        for (int y = 0; y < SCR_H; y++)
            for (int x = 0; x < SCR_W; x++)
                if (painted[y][x])
                {
                    if (top < 0)
                        top = y;
                    bottom = y;
                }
        if (top >= 0)
        {
            int32_t fwd = ((int32_t)rx * player.dir_x + (int32_t)ry * player.dir_y) >> 8;
            int cell = (int)((WALL_SCALE * 256L) / fwd);
            int want_top = (VIEW_H - cell) / 2, want_bottom = want_top + cell - 1;
            want_top = want_top < 0 ? 0 : want_top;
            want_bottom = want_bottom > VIEW_H - 1 ? VIEW_H - 1 : want_bottom;
            double e = fabs((double)(top - VIEW_Y - want_top)) + fabs((double)(bottom - VIEW_Y - want_bottom));
            if (e > *floor_err)
                *floor_err = e;
            (*floor_tested)++;
        }

        memset(last_wall, 0, sizeof last_wall);
        draw_sprite(sx, sy, &zombie_sprite, ZOMBIE_TEXELS, 0, 0);
        int first = -1, last = -1;
        for (int c = 0; c < NUM_COLS; c++)
            if (last_wall[c] == 0xFF)
            {
                if (first < 0)
                    first = c;
                last = c;
            }
        if (first <= 0 || last >= NUM_COLS - 1)
            continue;
        double err = fabs((first + last + 1) * COL_WIDTH / 2.0 - expect);
        if (err > worst)
            worst = err;
        (*tested)++;
    }
    return worst;
}

/* Two pictures of the same zombie one walking step apart (the picture mirrored) */
static void save_walk_pictures(void)
{
    memset(zombie_hp, 0, sizeof zombie_hp);
    memset(zombie_sink, 0, sizeof zombie_sink);
    memset(zombie_flash, 0, sizeof zombie_flash);
    zombie_hp[0] = 1;
    bite_cooldown = 0; /* (no red bars) */
    for (int k = 0; k < 32 && !place_player(0, 2.5, k, 0, 1); k++)
        ;
    gun_state = GUN_IDLE;
    for (int s = 0; s < 2; s++)
    {
        anim = s ? FLIP_STEPS : 0;
        for (int c = 0; c < NUM_COLS; c++)
            last_wall[c] = 0xFF;
        bar_drawn = 0;
        render();
        spi_flush();
        save_png(s ? "walk_b.png" : "walk_a.png", screen);
    }
}

static void finish(void)
{
    int mode_ok = 1;
    if (rounds_mode)
    {
        mode_ok = round_num > ROUNDS_TO_CLEAR && !away_hits && !wall_hits && !aimed_misses &&
                  away_shots == ROUNDS_TO_CLEAR && wall_shots + wall_skips == ROUNDS_TO_CLEAR &&
                  break_presses > 0 && !break_shots && !rounds_bites;
        for (int r = 1; r <= ROUNDS_TO_CLEAR; r++)
        {
            int total = 0;
            for (int i = 0; i < NUM_ZOMBIES; i++)
                total += spec_health(r, i);
            mode_ok &= rounds_log[r].aimed == total && rounds_log[r].total == total &&
                       rounds_log[r].zombies == spec_count(r) && rounds_log[r].health == (r - 1) / 5 + 1;
        }
    }
    if (story_mode)
        mode_ok = story == S_DONE && n_notes == 100 && !story_errors;
    int spots, floor_spots;
    double floor_err;
    double proj = check_projection(2000, &spots, &floor_err, &floor_spots);
    long spawn_cases, spawn_bad = check_spawns(&spawn_cases);
    long slide_cases, slide_bad = check_slides(&slide_cases);
    int ok = !bad_frames && !unpainted_frames && !state_frames && !lcd_frames && !status_errors &&
             !status_write_errors && !column_errors && !gun_errors && !gun_blink_errors &&
             !view_blink_errors && !behind_gun_errors && !bar_errors && !crosshair_errors && !over_errors &&
             !occlusion_errors && !depth_errors && !aim_errors && !wall_code_errors &&
             !model_errors && !wall_errors && !round_errors && !map_errors && mode_ok &&
             proj <= PROJECTION_LIMIT &&
             floor_err <= FLOOR_LIMIT && !spec_errors && !sprite_math_errors && !ray_errors && !spawn_bad &&
             !slide_bad;
    printf("seed %d (%s): %d wakes + the power-on frame%s: %s\n", seed,
           story_mode ? "story" : rounds_mode ? "rounds test" : "random play", frame,
           teleports ? ", with teleports" : "", ok ? "PASS" : "FAIL");
    printf("  pictures checked: %ld (%ld while playing, %ld of the GAME OVER screen); each wake, and"
           " each time the test moved things\n",
           checks, play_checks, over_checks);
    printf("  playing: same as a full redraw %ld/%ld | full redraw paints every pixel %ld/%ld | same column"
           " state %ld/%ld | clean LCD bus %ld/%ld\n",
           play_checks - bad_frames, play_checks, play_checks - unpainted_frames, play_checks,
           play_checks - state_frames, play_checks, checks - lcd_frames, checks);
    printf("           status bar and HUD right %ld/%ld | walls (and the gun in them) centered in the 3D view,"
           " ending at row %d %ld/%ld | crosshair %ld/%ld | red bars right %ld/%ld | 3D view same as painting each sprite"
           " on its own, farthest first, with the real wall heights %ld/%ld | no sprite in front of a nearer"
           " wall %ld/%ld | aim %ld/%ld\n",
           play_checks - status_errors, play_checks, BAR_Y - 1, play_checks - column_errors, play_checks,
           play_checks - crosshair_errors, play_checks, play_checks - bar_errors, play_checks,
           play_checks - occlusion_errors, play_checks, play_checks - depth_errors, play_checks,
           play_checks - aim_errors, play_checks);
    printf("  status bar and HUD: drawn whole %ld times (power-on, after GAME OVER); %ld frames sent them"
           " nothing (no number changed, nor the label row); %ld frames redrew only the numbers (or the label"
           " row) that changed (the HUD's points in %ld, its upgrade symbols in %ld); frames that drew on them"
           " anywhere else, or made a pixel blink: %ld\n",
           bar_wholes, bar_quiet, bar_updates, hud_updates[0], hud_updates[1], status_write_errors);
    printf("  gun: all there, in front of everything %ld/%ld (%ld gun pixels checked) | never blinked %ld/%ld |"
           " sprites drawn behind it exactly %ld/%ld (%ld sprite pixels hidden by it) | pictures with it at"
           " rest %ld, firing %ld, kicked up %ld, lowered %ld\n",
           play_checks - gun_errors, play_checks, gun_px_checked, gun_blink_frames - gun_blink_errors,
           gun_blink_frames, play_checks - behind_gun_errors, play_checks, hidden_px, gun_frames[GUN_IDLE],
           gun_frames[GUN_FLASH], gun_frames[GUN_RECOIL], gun_frames[GUN_RELOAD]);
    printf("  3D view: no world sprite or wall pixel showed two colors in one frame %ld/%ld | the crosshair and"
           " the red bars (painted over the view) did in %ld of %ld frames, %.1f pixels per frame on average\n",
           gun_blink_frames - view_blink_errors, gun_blink_frames, top_blink_frames, gun_blink_frames,
           gun_blink_frames ? (double)top_blink_px / gun_blink_frames : 0.0);
    printf("  walls: %ld columns showed the wall type, the side and the texel their ray hits, at the height"
           " its distance gives: worst %.1f/256 cell off, %ld problems (%ld columns at a wall's corner not"
           " checked; %ld with the barred window taller than the view); %ld columns black in a boss fight's"
           " darkness, their walls farther than BOSS_SIGHT, as tall as a wall that far away; cast_ray() gave"
           " the plain 32-bit math's look and height on %ld of %ld rays; the column cache (last_wall,"
           " last_look) decoded to the column's ray %ld/%ld (%ld of them machines' walls, types 16 and up)\n",
           ray_columns, tex_worst, ray_errors, ray_corners, window_tall, ray_dark, exact_rays - exact_misses,
           exact_rays, wall_codes - wall_code_errors, wall_codes, wall_codes_high);
    printf("  GAME OVER screen right %ld/%ld | every wake matched the test's model of the game %ld/%ld |"
           " zombies inside a wall: %ld of %ld positions\n",
           over_checks - over_errors, over_checks, model_wakes - model_errors, model_wakes, wall_errors,
           zombie_checks);
    printf("  events: %ld shots (%ld hits, %ld kills), %ld clicks, %ld reloads, %ld bites (closest two:"
           " %ld wakes apart), %ld points of health back, %ld game overs, %ld restarts; rounds cleared %ld,"
           " highest round %d\n",
           shots, hits, kills, clicks, reloads, bites, bite_gaps ? min_bite_gap : 0, heals, game_overs,
           restarts, rounds_cleared, top_round);
    printf("  for sale: frames in front of the rifle's rack %ld and the shotgun's %ld (without that gun in"
           " hand), the crate %ld, the cell wing's doors %ld, the chapel's doors %ld, the fast-reload machine"
           " %ld, the thick-skin machine %ld, the upgrade machine %ld, the running machine %ld, the rapid-fire"
           " machine %ld, the spare-life machine %ld (%ld label row redraws in all); %ld presses there, bought:"
           " %ld rifles, %ld shotguns, the doors %ld, the door %ld, fast reloads %ld, thick skins %ld, upgrades"
           " %ld, running %ld, rapid fire %ld, spare lives %ld; the crate gave nothing %ld times, a submachine"
           " gun %ld, a harpoon gun %ld, a rifle %ld, a shotgun %ld | frames (kills) with the pistol %ld"
           " (%ld), the submachine gun %ld (%ld), the harpoon gun %ld (%ld), the rifle %ld (%ld), the shotgun"
           " %ld (%ld); frames upgraded %ld; shots fired by fire held %ld, harpoons through 2 or more zombies"
           " %ld, shots with rapid fire %ld\n",
           offer_frames[RIFLE], offer_frames[SHOTGUN], offer_frames[CRATE], offer_frames[CELL_DOORS],
           offer_frames[LIGHT_DOOR], offer_frames[FAST_RELOAD], offer_frames[THICK_SKIN], offer_frames[PAP],
           offer_frames[RUN_FASTER], offer_frames[RAPID_FIRE], offer_frames[SPARE_LIFE], label_updates,
           buy_tries, buys[RIFLE], buys[SHOTGUN], buys[CELL_DOORS], buys[LIGHT_DOOR], buys[FAST_RELOAD],
           buys[THICK_SKIN], buys[PAP], buys[RUN_FASTER], buys[RAPID_FIRE], buys[SPARE_LIFE],
           crate_rolls[PISTOL], crate_rolls[SMG], crate_rolls[HARPOON], crate_rolls[RIFLE], crate_rolls[SHOTGUN],
           gun_frames_by[PISTOL], kills_by[PISTOL], gun_frames_by[SMG], kills_by[SMG], gun_frames_by[HARPOON],
           kills_by[HARPOON], gun_frames_by[RIFLE], kills_by[RIFLE], gun_frames_by[SHOTGUN], kills_by[SHOTGUN],
           upgraded_frames, held_shots, pierced_shots, rapid_shots);
    printf("  two guns: %ld swaps (forward and back), %ld frames with a gun on your back | swaps and reloads"
           " done during the round music (silent): %ld | zombies that"
           " started a round at each spawn cell: %ld, %ld, %ld, %ld, %ld, %ld, %ld\n",
           swaps, back_frames, music_quiet, spawns_used[0], spawns_used[1], spawns_used[2], spawns_used[3],
           spawns_used[4], spawns_used[5], spawns_used[6]);
    printf("  power-ups: %ld rolls (a zombie sank out of sight with none about, or the boss), dropped: full"
           " ammo %ld, double points %ld, one-shot kills %ld (by the boss: %ld); taken: %ld, %ld, %ld; %ld ran"
           " out | frames with one lying there %ld, with double points %ld, with one-shot kills %ld (%ld hits"
           " doubled, %ld kills) | spare lives used %ld | teleports onto one %ld | wakes slept through so as"
           " not to drop one (rounds test, story) %ld\n",
           power_rolls, drops[POWER_AMMO], drops[POWER_DOUBLE], drops[POWER_KILLS], boss_drops,
           pickups[POWER_AMMO], pickups[POWER_DOUBLE], pickups[POWER_KILLS], power_expired, lying_frames,
           boost_frames[POWER_DOUBLE], boost_frames[POWER_KILLS], doubled_hits, boosted_kills, lives_saved,
           pickup_walks, drop_vetoes);
    printf("  zombie growls (a living zombie within 2 cells that you couldn't see, nothing else playing):"
           " %ld behind you, %ld off the side of the screen\n",
           growls[1], growls[2]);
    printf("  island map (both turn buttons held): %ld frames, same as the test's own picture of it (the"
           " island, you and the zombies as dots, the status bar) %ld/%ld, %ld dots in all\n",
           map_frames, map_frames - map_errors, map_frames, map_dots);
    printf("  frames with: a white (hit) zombie %ld, a sinking zombie %ld, a prop left out (no room: %d world"
           " sprites at most) %ld, the gun lowered %ld, red bars shown the full %d frames %ld times | LCD: %ld"
           " pixels (%ld SPI bytes) per frame on average, %ld (%ld bytes) for a full redraw\n",
           flash_frames, sink_frames, SPEC_ROOM, props_left_out, gun_frames[GUN_RELOAD], HURT_WAKES, bar_runs_ok,
           inc_frames ? inc_pixels / inc_frames : 0, inc_frames ? inc_bytes / inc_frames : 0,
           full_frames ? full_pixels / full_frames : 0, full_frames ? full_bytes / full_frames : 0);
    double seconds = ticks_seen / 244.14;
    printf("  game time %.0f s (%.1f ticks per wake) | problems: model %ld, rounds %ld, status bar %ld,"
           " red bars %ld, aim %ld, walls %ld, map %ld\n",
           seconds, frame ? (double)ticks_seen / frame : 0.0, model_errors, round_errors,
           status_errors + status_write_errors, bar_errors, aim_errors, wall_errors, map_errors);
    if (rounds_mode)
    {
        printf("  round  zombies (Z zombie, R runner, B brute, X boss)  health  aimed presses to clear (expected)"
               "  all shots  hits\n");
        for (int r = 1; r <= ROUNDS_TO_CLEAR && r < round_num; r++)
            printf("  %5d  %7d %-6s%37d  %8ld (%d)%24ld  %4ld\n", r, rounds_log[r].zombies, rounds_log[r].kinds,
                   rounds_log[r].health, rounds_log[r].aimed, rounds_log[r].total, rounds_log[r].shots,
                   rounds_log[r].hits);
        printf("  aimed 90 degrees away: %ld shots, %ld hits | at a zombie behind a wall: %ld shots, %ld"
               " hits (%ld rounds found no such spot) | at a zombie 1.5 cells away (or up to 4): %ld shots, %ld"
               " misses\n",
               away_shots, away_hits, wall_shots, wall_hits, wall_skips, aimed_shots, aimed_misses);
        printf("  spots farther than 1.5 cells (no room nearer): %ld | wakes waiting out of reach (no spot at"
               " all): %ld\n",
               far_places, out_of_reach);
        printf("  presses during the round music: %ld, shots from them: %ld | bites: %ld\n", break_presses,
               break_shots, rounds_bites);
    }
    if (story_mode)
        for (int k = 0; k < n_notes; k++)
            printf("%s\n", notes[k]);
    printf("  sprites sit where the walls' rays put them: worst %.1f px off over %d random spots"
           " (limit %.1f), and a wall-tall one covers the rows of a wall at its distance: worst %.0f rows"
           " off over %d (limit %d) | the spec's numbers: %d of %d match | world sprites small enough for the"
           " game's 16-bit sprite math: %s\n",
           proj, spots, PROJECTION_LIMIT, floor_err, floor_spots, FLOOR_LIMIT,
           spec_numbers - (int)spec_errors, spec_numbers, sprite_math_errors ? "NO" : "yes");
    printf("  spawn cells: start_round() put every zombie where the spec says (model_spawn()) for every clock"
           " value, with you at each spawn cell, the start and %d random spots: %ld of %ld cases\n",
           SPAWN_SPOTS, spawn_cases - spawn_bad, spawn_cases);
    printf("  zombie steps: zombie_step() stepped and got round walls as the spec says (model_zombie_step()) from"
           " %d random spots, as each kind, in each way of getting round a wall, the doors shut and open, with"
           " you at a random spot, level with it in x or y, or where it is: %ld of %ld cases\n",
           SLIDE_SPOTS, slide_cases - slide_bad, slide_cases);
    if (showcase && !rounds_mode && !story_mode)
    {
        save_png("town_frame.png", town_pic);
        save_png("zombie_frame.png", zombie_pic);
        save_walk_pictures();
        printf("  pictures in %s: first_frame.png, town_frame.png (frame %d), zombie_frame.png (frame"
               " %d), walk_a.png and walk_b.png\n",
               out_dir, town_at, zombie_at);
    }
    if (showcase && rounds_mode && round_pic_at >= 0)
    {
        save_png("round_frame.png", round_pic);
        printf("  picture in %s: round_frame.png (round 6, frame %d)\n", out_dir, round_pic_at);
    }
    if (showcase && story_mode)
        printf("  pictures in %s: hurt_frame.png, game_over.png, reload_frame.png, flash_frame.png,"
               " sink_frame.png, window_frame.png, rack_frame.png, rifle_frame.png, shotgun_rack_frame.png,"
               " shotgun_frame.png, crate_frame.png, doors_frame.png, doors_open_frame.png,"
               " reload_machine_frame.png, chapel_frame.png, skin_machine_frame.png, map_frame.png, pap_frame.png, upgraded_frame.png,"
               " upgraded_flash_frame.png, smg_frame.png, harpoon_frame.png, run_machine_frame.png,"
               " rapid_machine_frame.png, life_machine_frame.png, drop_frame.png, boost_frame.png,"
               " boss_frame.png, kinds_frame.png\n",
               out_dir);
    exit(ok ? 0 : 1);
}

/* ================================================================ */
/*  Time, sleep and wake                                            */
/* ================================================================ */

/* Time passes. The watchdog keeps ticking while the game draws a frame (0..10
   ticks here: some frames take longer than others), and a wake-up asked for
   then is lost (the CPU is already awake). Then the game sleeps until the
   handler wakes it, every INPUT_TICKS ticks. The handler is the game's own
   WDT(): it moves the zombies' clock and plays the buzzer sounds. */
static int woken;
void host_wake(void) { woken = 1; }

static void tick(void)
{
    WDT();
    ticks_total++;
}

/* Is a zombie about to sink out of sight in the next wake? */
static int sinking_out(void)
{
    for (int i = 0; i < NUM_ZOMBIES; i++)
        if (zombie_sink[i] == 1)
            return 1;
    return 0;
}

static void pass_time(void)
{
    for (int busy = (int)(rnd() % 11); busy > 0; busy--)
        tick();
    woken = 0;
    while (!woken)
        tick();
    /* The rounds test and the story count on no power-up they did not set up: a zombie sinking out
       with none about rolls the clock as the game wakes (% SPEC_ROLL 0, 1 or 2: one drops). Then the
       game sleeps on to the next wake-up. (The story's own drops are set up after this.) The boss
       (every 10th round) leaves one whatever the clock says: no use sleeping on there. */
    while ((rounds_mode || story_mode) && !power && sinking_out() && wdt_ticks % SPEC_ROLL < 3 &&
           round_num % 10 != 0)
    {
        drop_vetoes++;
        woken = 0;
        while (!woken)
            tick();
    }
}

/* The game's sleep: check what it just did and drew, then set up the next wake */
void host_sleep(void)
{
    game_drew = n_seen != 0xFF; /* (left 0xFF below: see_world_sprites() counts from 0 again when it runs) */
    check_frame(1);
    after_wake();
    if (rounds_mode && frame > 0)
        rounds_after_wake();
    if (story_mode && frame > 0)
        story_after_wake();
    if (frame == 0 && showcase && !rounds_mode && !story_mode)
        save_png("first_frame.png", screen);
    if (frame == frames || (rounds_mode && round_num > ROUNDS_TO_CLEAR) || (story_mode && story == S_DONE))
        finish();
    frame++;
    pass_time();
    if (story_mode)
        story_plan();
    else if (rounds_mode)
        rounds_plan();
    else
        random_plan();
    wake_pressed = (~P1IN & SW_ACTION) != 0;
    wake_swap = (P2IN & (SW_FWD | SW_BACK)) == 0;
    ticks_seen = ticks_total; /* the game is about to wake: it has seen every tick so far */
    wake_talking = is_talking();
    n_said = 0;
    n_seen = 0xFF; /* not a count: the wake leaves it so unless the game draws the 3D view (the test's own
                      redraws are all done by now) */
}

/* The test's model works with the game's own constants, so first check them
   against the numbers the spec gives (reference_main_survival.c). The spec's
   HUD layout (HUD_X0, HUD_LEFT_X1, HUD_ROW) is gone: the status bar replaced it.
   The spec has no points or guns for sale: their numbers are the game's own
   design, pinned here: 10 points a hit, 50 more for a kill, the rifle 500
   points, 2 damage, 10 rounds, on the guardhouse's back wall at (1, 4) (the
   one cell of its wall type, one open cell beside it). Its picture
   (rifle_picture) reaches RIFLE_RAISE = 8 picture rows above the gun's, its
   front sight right in the top row, and below its own rows it is the gun's
   picture from row RIFLE_HAND = 11 (the hand) down; its runs are well formed
   (decode_runs()); its colors: the gun's own for 1-11 (the metal, the hand)
   and olive drab for 12-15 (more green than red, more red than blue). The
   shotgun 2500 points, 5 damage, 2 rounds, on the boathouse's back wall at
   (18, 1) (again the one cell of its wall type, one open cell beside it); its
   picture is made like the rifle's, its bead in the top row, its runs well
   formed, in the gun's own colors only, and its own rows the same mirrored
   about its middle column (two barrels seen from behind), all but row 9,
   where the off hand's thumb is on one side; its board shows the rifle board's
   picture with the same gap and wood, the gun on it in a light steel (each
   of red, green and blue over 150, none 40 apart) and a dark walnut (more
   red than green, more green than blue, red under 128). The crate 950
   points, the supply crate at (18, 27) in the lighthouse, in an open cell with
   the 4 beside it open. The kinds: runners from round 5, a brute every 5th
   round; a step 6, a runner's 12, a brute's 4; the runner and the brute are
   the zombie's picture (its mask and size, the eyes glowing) in their own
   colors: the runner the zombie's own skin, black, hair, bone and blood,
   red eyes (red over 190, twice green and blue), a red track top (13-16:
   red over 60 and twice green and blue) and black track pants (17-20: none
   of red, green, blue 100 or more); the brute the zombie's black, hair, bone
   and blood, green-gray skin (2-6: more green than red or blue), green eyes
   (green over 180) and an orange jumpsuit (13-20: more red than green, more
   green than blue, red twice blue). The crate's own guns: the submachine gun
   1 damage, 24 rounds, its kick 1 wake (fire held, a shot every 5 wakes); the
   harpoon gun 6 damage, 3 rounds; each picture made like the shotgun's (its
   runs well formed, in the gun's own colors only, mirrored about its middle
   column), the submachine gun's front sight in row 2 (its rows 0 and 1
   see-through), the harpoon's tip in the top row. The upgrade machine 3000
   points, at (1, 15), the chapel's altar (the one cell of its wall type),
   open ground in front of it at (2, 15), inside the chapel; the
   upgrade's colors: 1-5 violet (more blue than red, more red than green),
   6-11 the gun's own (the hands, the wood), 12-15 cyan (more blue than
   green, more green than red); its flash a hot core (red, green and blue
   each over 200), a violet flame and cyan sparks. */
/* Can you walk from the start cell to cell (tx, ty), cell to cell (not across
   a corner), with the doors in `open` open (bit 0: the cell wing's four, bit
   1: the chapel's two) and every other wall in the way? */
static int reachable(int open, int tx, int ty)
{
    static uint8_t seen[MAP_WIDTH][MAP_HEIGTH];
    static int qx[MAP_WIDTH * MAP_HEIGTH], qy[MAP_WIDTH * MAP_HEIGTH];
    static const int step[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int n = 0, head = 0;
    memset(seen, 0, sizeof seen);
    qx[n] = START_X / FIX;
    qy[n++] = START_Y / FIX;
    seen[START_X / FIX][START_Y / FIX] = 1;
    while (head < n)
    {
        int x = qx[head], y = qy[head++];
        if (x == tx && y == ty)
            return 1;
        for (int k = 0; k < 4; k++)
        {
            int nx = x + step[k][0], ny = y + step[k][1];
            if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGTH || seen[nx][ny])
                continue;
            int t = world_map[nx][ny];
            if (t && !(t == DOOR_WALL && (open & 1)) && !(t == DOOR_WALL + 1 && (open & 2)))
                continue;
            seen[nx][ny] = 1;
            qx[n] = nx;
            qy[n++] = ny;
        }
    }
    return 0;
}

/* With every zombie dead and done sinking: in how many of the 5 zombies' places does a power-up lying
   there keep the round going (zombies_around()), or (lying 0) does a boost running keep it going? */
static long round_held_by(int lying)
{
    __typeof__(zombie_hp) hp;
    __typeof__(zombie_sink) sink;
    uint8_t was = power;
    long n = 0;
    memcpy(hp, zombie_hp, sizeof hp);
    memcpy(sink, zombie_sink, sizeof sink);
    memset(zombie_hp, 0, sizeof zombie_hp);
    memset(zombie_sink, 0, sizeof zombie_sink);
    for (int i = 0; i < (lying ? NUM_ZOMBIES : 1); i++)
    {
        power = (uint8_t)(lying ? SPEC_LYING << i | POWER_AMMO : POWER_DOUBLE);
        n += zombies_around();
    }
    power = was;
    memcpy(zombie_hp, hp, sizeof hp);
    memcpy(zombie_sink, sink, sizeof sink);
    return n;
}

static void check_spec_numbers(void)
{
    int rack_cells = 0, shotgun_cells = 0, rifle_colors = 0, rifle_top = 0, shotgun_top = 0, board = 0;
    int type_cells[NUM_WALL_TYPES + 1] = {0}, two_sellers = 0, rack_open[2] = {0, 0};
    for (int x = 0; x < MAP_WIDTH; x++)
        for (int y = 0; y < MAP_HEIGTH; y++)
        {
            rack_cells += world_map[x][y] == RACK_WALL;
            shotgun_cells += world_map[x][y] == SHOTGUN_WALL;
            if (!world_map[x][y]) /* an open cell beside a rack (not across a corner)? */
                for (int r = 0; r < 2; r++)
                    rack_open[r] += abs(x - (r ? SHOTGUN_X : RACK_X)) + abs(y - (r ? SHOTGUN_Y : RACK_Y)) == 1;
            if (world_map[x][y] <= NUM_WALL_TYPES)
                type_cells[world_map[x][y]]++;
            int t = world_map[x][y], sellers = 0;
            if (t && t != DOOR_WALL && t != DOOR_WALL + 1)
                continue; /* (a cell you can stand in, now or once its door is bought) */
            static const int side[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int k = 0; k < 4; k++)
            {
                int sx = x + side[k][0], sy = y + side[k][1];
                if (sx < 0 || sy < 0 || sx >= MAP_WIDTH || sy >= MAP_HEIGTH)
                    continue;
                int s = world_map[sx][sy];
                sellers += s == RACK_WALL || s == SHOTGUN_WALL || s == DOOR_WALL || s == DOOR_WALL + 1 ||
                           s == RELOAD_WALL || s == SKIN_WALL || s == PAP_WALL || s == RUN_WALL ||
                           s == RAPID_WALL || s == LIFE_WALL || (sx == CRATE_X && sy == CRATE_Y);
            }
            two_sellers += sellers > 1;
        }
    static const int front[9][2] = {{8, 4}, {11, 11}, {8, 15}, {11, 2}, {2, 28}, {2, 15}, {10, 15}, {12, 2}, {11, 29}};
    int fronts_open = 0, fronts_reached = 0;
    for (int k = 0; k < 9; k++)
    {
        fronts_open += world_map[front[k][0]][front[k][1]] == 0;
        fronts_reached += k < 3 && reachable(0, front[k][0], front[k][1]);
    }
    /* the five machines that sell upgrades: the upgrade machine's picture (spec_picture[]), its first
       color the wall it stands in (the cell wing's concrete, the infirmary's whitewash, the watch tower's
       whitewash, the cell wing's concrete, the mess wing's brick), then its body and its glow: green with
       a green glow (fast reload), red with a red glow (the thick skin), gold with a yellow glow
       (running), orange-brown with an orange glow (rapid fire), blue with a light blue glow (the spare
       life) */
    int machine_colors = 0;
    for (int t = RELOAD_WALL; t <= LIFE_WALL; t++)
    {
        if (t == PAP_WALL)
            continue;
        const uint16_t *p = wall_palettes[t - 1];
        int rgb[2][3];
        for (int k = 0; k < 2; k++)
        {
            uint16_t c = p[k ? 3 : 1];
            rgb[k][0] = (c & 31) * 255 / 31, rgb[k][1] = ((c >> 5) & 63) * 255 / 63, rgb[k][2] = (c >> 11) * 255 / 31;
        }
        int r = rgb[0][0], g = rgb[0][1], b = rgb[0][2], gr = rgb[1][0], gg = rgb[1][1], gb = rgb[1][2];
        machine_colors += t == SKIN_WALL || t == RUN_WALL       ? p[0] == wall_palettes[FLOODLIT_WALL - 1][0]
                          : t == RELOAD_WALL || t == RAPID_WALL ? p[0] == wall_palettes[3 - 1][0]
                                                                : p[0] == wall_palettes[5 - 1][1];
        machine_colors += t == RELOAD_WALL ? g > r && g > b && gg > 180 && gg > gr && gg > gb
                          : t == SKIN_WALL ? r > 2 * g && r > 2 * b && gr > 180 && gr > 2 * gg && gr > 2 * gb
                          : t == RUN_WALL  ? r > g && g > 2 * b && 2 * g > r && gr > 180 && gg > 180 && 2 * gb < gg
                          : t == RAPID_WALL
                              ? r > g && g > b && 2 * g < r && gr > 180 && gg > 100 && gg < 200 && gg > gb
                              : b > g && g > r && gb > 180 && gg > 180 && gr < gg;
    }
    /* the power-ups: the crate's picture (the same mirrored: it may be drawn either way round), all of it
       glowing, in 3 golds (red over green over blue, red over 120) that no wall, zombie or prop shows */
    int gold = 0, gold_elsewhere = 0, crate_unmirrored = 0;
    for (int k = 5; k <= 7; k++)
    {
        uint16_t c = pickup_sprite.palette[k];
        int r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        gold += r > g && g > b && r > 120;
        for (int t = 0; t < NUM_WALL_TYPES; t++)
            for (int i = 0; i < TEX_COLORS; i++)
                for (uint8_t s = 0; s <= 4; s++)
                    gold_elsewhere += darken(wall_palettes[t][i], s) == c;
        for (int z = NORMAL; z <= BOSS; z++)
            for (int i = 1; i < spec_look(z)->palette_size; i++)
                for (uint8_t s = 0; s <= 3; s++)
                    gold_elsewhere += darken(spec_look(z)->palette[i], s) == c;
        for (int i = 1; i < WORLD_PALETTE_SIZE; i++)
            for (uint8_t s = 0; s <= 3; s++)
                gold_elsewhere += darken(world_palette[i], s) == c;
    }
    for (int y = 0; y < crate_sprite.height; y++)
        for (int x = 0; x < crate_sprite.width; x++)
            crate_unmirrored += crate_sprite.mask[y * crate_sprite.width + x] !=
                                crate_sprite.mask[y * crate_sprite.width + crate_sprite.width - 1 - x];
    int pickup_pic = pickup_sprite.mask == crate_sprite.mask && pickup_sprite.width == crate_sprite.width &&
                     pickup_sprite.height == crate_sprite.height && pickup_sprite.glow == (GLOW(5) | GLOW(6) | GLOW(7));
    for (int i = 0; i < crate_sprite.width * crate_sprite.height; i++)
        pickup_pic &= crate_sprite.mask[i] >= 5 && crate_sprite.mask[i] <= 7; /* (every pixel one of those) */
    for (int i = 1; i < 16; i++)
    {
        uint16_t c = rifle_palette[i];
        int r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        rifle_colors += i < 12 ? c == gun_sprite_palette[i] : g > r && r > b;
    }
    for (int x = 0; x < GUN_SPRITE_W; x++)
    {
        rifle_top += rifle_mask[0][x] != 0;
        shotgun_top += shotgun_mask[0][x] != 0;
    }
    int unmirrored = 0; /* the shotgun's own pixels that differ from the one mirrored across (row 9: the thumb) */
    int smg_unmirrored = 0, harpoon_unmirrored = 0, smg_top = -1, harpoon_top = -1; /* (and their first rows) */
    for (int r = 0; r < RIFLE_OWN; r++)
        for (int c = RIFLE_COL0; c < RIFLE_COL0 + RIFLE_COLS; c++)
        {
            int across = 2 * RIFLE_COL0 + RIFLE_COLS - 1 - c;
            unmirrored += r != 9 && shotgun_mask[r][c] != shotgun_mask[r][across];
            smg_unmirrored += smg_mask[r][c] != smg_mask[r][across];
            harpoon_unmirrored += harpoon_mask[r][c] != harpoon_mask[r][across];
            if (smg_mask[r][c] && smg_top < 0)
                smg_top = r;
            if (harpoon_mask[r][c] && harpoon_top < 0)
                harpoon_top = r;
        }
    int pap_colors = 0, pap_flash_colors = 0;
    for (int i = 0; i < 16; i++)
    {
        uint16_t c = pap_palette[i];
        int r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        pap_colors += i == 0 ? c == 0
                      : i <= 5 ? b > r && r > g                         /* violet */
                      : i <= 11 ? c == rifle_palette[i]                 /* the hands, the wood: as they were */
                                : b > g && g > r;                       /* cyan */
        if (i >= 4)
            continue;
        c = pap_flash_palette[i];
        r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        pap_flash_colors += i == 0   ? c == 0
                            : i == 1 ? r > 200 && g > 200 && b > 200 /* a hot core */
                            : i == 2 ? b > r && r > g                /* a violet flame */
                                     : b > g && g > r;               /* cyan sparks */
    }
    for (int i = 0; i < TEX_COLORS; i++)
    {
        uint16_t c = wall_palettes[SHOTGUN_WALL - 1][i];
        int r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        int hi = r > g ? (r > b ? r : b) : (g > b ? g : b), lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
        board += i < 2   ? c == wall_palettes[RACK_WALL - 1][i]
                 : i == 2 ? lo > 150 && hi - lo < 40
                          : r > g && g > b && r < 128;
    }
    int crate_at = 0, crate_open = 0, same_pic = 0, runner_colors = 0, brute_colors = 0, boss_colors = 0;
    for (unsigned k = NUM_ZOMBIES; k < NUM_WORLD; k++)
        crate_at += PROP(k).spr == &crate_sprite && PROP(k).x == AT(18) && PROP(k).y == AT(27);
    /* the spawn cells: the spec's, in its order, on open ground; and wherever you stand, at most 2
       within 2 cells of you (so a round's 5 zombies always find cells: the last finds 7 - 2 near - 4 taken) */
    int spawns_right = 0, spawns_open = 0, most_near = 0;
    for (int k = 0; k < SPEC_SPAWNS && k < NUM_SPAWNS; k++)
    {
        spawns_right += spawns[k].x == spec_spawn[k][0] * FIX + FIX / 2 &&
                        spawns[k].y == spec_spawn[k][1] * FIX + FIX / 2;
        spawns_open += world_map[spec_spawn[k][0]][spec_spawn[k][1]] == 0;
    }
    for (int cx = 0; cx < MAP_WIDTH; cx++)
        for (int cy = 0; cy < MAP_HEIGTH; cy++)
        {
            int near = 0;
            for (int k = 0; k < SPEC_SPAWNS; k++)
                near += spawn_near(k, cx * FIX + FIX / 2, cy * FIX + FIX / 2);
            if (near > most_near)
                most_near = near;
        }
    static const int around[5][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int k = 0; k < 5; k++)
        crate_open += world_map[CRATE_X + around[k][0]][CRATE_Y + around[k][1]] == 0;
    for (int k = RUNNER; k <= BOSS; k++)
    {
        const Sprite *s = spec_look(k);
        same_pic += s->mask == zombie_sprite.mask && s->width == zombie_sprite.width &&
                    s->height == zombie_sprite.height && s->palette_size == zombie_sprite.palette_size &&
                    s->glow == (GLOW(7) | GLOW(8)) && s->palette[0] == zombie_sprite.palette[0];
    }
    for (int i = 1; i < zombie_sprite.palette_size; i++)
    {
        int same = i == 1 || (i >= 9 && i <= 12); /* black, hair, bone, blood: as the zombie's */
        uint16_t c = runner_sprite.palette[i];
        int r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        int hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
        runner_colors += same || i <= 6 ? c == zombie_sprite.palette[i] /* and its skin */
                         : i <= 8      ? r > 190 && r > 2 * g && r > 2 * b /* red eyes */
                         : i <= 16     ? r > 60 && r > 2 * g && r > 2 * b  /* a red track top */
                                       : hi < 100;                         /* black track pants */
        c = brute_sprite.palette[i];
        r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        brute_colors += same    ? c == zombie_sprite.palette[i]
                        : i <= 6 ? g > r && g > b                     /* green-gray skin */
                        : i <= 8 ? g > 180 && g > r && g > b          /* green eyes */
                                 : r > g && g > b && r > 2 * b;       /* an orange jumpsuit */
        c = boss_sprite.palette[i];
        r = (c & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c >> 11) * 255 / 31;
        boss_colors += same    ? c == zombie_sprite.palette[i]
                       : i <= 6 ? b > g && g > r                      /* corpse-blue skin */
                       : i <= 8 ? g > 180 && b > 180 && b > r         /* ice white and cyan eyes */
                                : b > r && r > 2 * g;                 /* a violet coat and trousers */
    }
    const struct
    {
        const char *name;
        long game, spec;
    } n[] = {
        {"START_X", START_X, 3 * 256 + 128},
        {"START_Y", START_Y, 4 * 256 + 128},
        {"START_ANGLE", START_ANGLE, 0},
        {"MAX_HP", MAX_HP, 3},
        {"SKIN_HP", SKIN_HP, 5},
        {"REGEN_DELAY", REGEN_DELAY, SPEC_REGEN_SECONDS},
        {"MAG_SIZE", MAG_SIZE, 6},
        {"FLASH_WAKES", FLASH_WAKES, 3},
        {"RECOIL_WAKES", RECOIL_WAKES, 5},
        {"HOLD_TO_RELOAD", HOLD_TO_RELOAD, 15},
        {"RELOAD_WAKES", RELOAD_WAKES, 30},
        {"SINK_WAKES", SINK_WAKES, 12},
        {"ZOMBIE_SPEED", ZOMBIE_SPEED, 6},
        {"ZOMBIE_RADIUS", ZOMBIE_RADIUS, 64},
        {"BITE_RANGE", BITE_RANGE, 128},
        {"BITE_COOLDOWN", BITE_COOLDOWN, 30},
        {"HURT_WAKES", HURT_WAKES, 6},
        {"EDGE_W", EDGE_W, 4},
        {"CROSSHAIR_X", CROSSHAIR_X, 64},
        {"NUM_SPAWNS", NUM_SPAWNS, SPEC_SPAWNS},
        {"spawns[]: the spec's spawn cells' middles, in order (of 7)", spawns_right, SPEC_SPAWNS},
        {"spawn cells on open ground (of 7)", spawns_open, SPEC_SPAWNS},
        {"the most spawn cells within 2 cells of any one cell, 2 or fewer", most_near <= 2, 1},
        {"ZOMBIE_TEXELS", ZOMBIE_TEXELS, 36},
        {"POINTS_HIT", POINTS_HIT, 10},
        {"POINTS_KILL", POINTS_KILL, 50},
        {"RIFLE_PRICE", RIFLE_PRICE, 500},
        {"RIFLE_DAMAGE", RIFLE_DAMAGE, 2},
        {"RIFLE_MAG", RIFLE_MAG, 10},
        {"RIFLE_RAISE", RIFLE_RAISE, 8},
        {"RIFLE_HAND", RIFLE_HAND, 11},
        {"RACK_X", RACK_X, 1},
        {"RACK_Y", RACK_Y, 4},
        {"the wall type at (1, 4)", world_map[1][4], RACK_WALL},
        {"the cells of the rack's wall type", rack_cells, 1},
        {"the wall type in front of the rack, at (2, 4)", world_map[2][4], 0},
        {"open cells beside the rack", rack_open[0], 1},
        {"rifle colors as the spec says (of 15)", rifle_colors, 15},
        {"broken columns in the rifle's runs", rifle_runs_bad, 0},
        {"the rifle's top row has its front sight (pixels, > 0)", rifle_top > 0, 1},
        {"SHOTGUN_PRICE", SHOTGUN_PRICE, 2500},
        {"SHOTGUN_DAMAGE", SHOTGUN_DAMAGE, 5},
        {"SHOTGUN_MAG", SHOTGUN_MAG, 2},
        {"SHOTGUN_X", SHOTGUN_X, 18},
        {"SHOTGUN_Y", SHOTGUN_Y, 1},
        {"the wall types of the two racks differ", RACK_WALL != SHOTGUN_WALL, 1},
        {"the wall type at (18, 1)", world_map[18][1], SHOTGUN_WALL},
        {"the cells of the shotgun rack's wall type", shotgun_cells, 1},
        {"the wall type in front of the shotgun rack, at (18, 2)", world_map[18][2], 0},
        {"open cells beside the shotgun rack", rack_open[1], 1},
        {"broken columns in the shotgun's runs", shotgun_runs_bad, 0},
        {"shotgun pixels not in the gun's own colors", shotgun_off_colors, 0},
        {"the shotgun's top row has its bead (pixels, > 0)", shotgun_top > 0, 1},
        {"shotgun pixels not mirrored about its middle column (but row 9)", unmirrored, 0},
        {"shotgun board colors as the spec says (of 4)", board, 4},
        {"CRATE_PRICE", CRATE_PRICE, 950},
        {"CRATE_X", CRATE_X, 18},
        {"CRATE_Y", CRATE_Y, 27},
        {"props[]' supply crates at (18, 27)", crate_at, 1},
        {"open cells: the crate's and the 4 beside it", crate_open, 5},
        {"RUNNERS_FROM", RUNNERS_FROM, 5},
        {"BRUTE_EVERY", BRUTE_EVERY, 5},
        {"BOSS_EVERY", BOSS_EVERY, 10},
        {"an ordinary zombie's step", zombie_speed[NORMAL], 6},
        {"a runner's step", zombie_speed[RUNNER], 12},
        {"a brute's step", zombie_speed[BRUTE], 4},
        {"the boss's step", zombie_speed[BOSS], 12},
        {"the runner's, the brute's and the boss's pictures: the zombie's, eyes glowing (of 3)", same_pic, 3},
        {"the runner's colors as the spec says (of 20)", runner_colors, 20},
        {"the brute's colors as the spec says (of 20)", brute_colors, 20},
        {"the boss's colors as the spec says (of 20)", boss_colors, 20},
        {"the boss's music in ticks (boss_tune: about 1.5 s)", tune_ticks(boss_tune), 370},
        {"the boss's music in steps (a siren up and back, two notes, a growl)", tune_steps(boss_tune), 5},
        {"the round music in ticks (round_tune: about 1.6 s)", tune_ticks(round_tune), 386},
        {"DOORS_PRICE", DOORS_PRICE, 750},
        {"DOOR_PRICE", DOOR_PRICE, 1000},
        {"RELOAD_PRICE", RELOAD_PRICE, 1500},
        {"SKIN_PRICE", SKIN_PRICE, 2500},
        {"FAST_RELOAD_WAKES", FAST_RELOAD_WAKES, 15},
        {"the wall type at (9, 4)", world_map[9][4], DOOR_WALL},
        {"the wall type at (14, 4)", world_map[14][4], DOOR_WALL},
        {"the wall type at (11, 10)", world_map[11][10], DOOR_WALL},
        {"the wall type at (12, 10)", world_map[12][10], DOOR_WALL},
        {"the wall type at (7, 15)", world_map[7][15], DOOR_WALL + 1},
        {"the wall type at (7, 16)", world_map[7][16], DOOR_WALL + 1},
        {"the wall type at (11, 1)", world_map[11][1], RELOAD_WALL},
        {"the wall type at (1, 28)", world_map[1][28], SKIN_WALL},
        {"the cells of the cell wing doors' wall type", type_cells[DOOR_WALL], 4},
        {"the cells of the chapel doors' wall type", type_cells[DOOR_WALL + 1], 2},
        {"the cells of the fast-reload machine's wall type", type_cells[RELOAD_WALL], 1},
        {"the cells of the thick-skin machine's wall type", type_cells[SKIN_WALL], 1},
        {"cells you can stand in beside two things for sale", two_sellers, 0},
        {"(8, 4), (11, 11), (8, 15), at the doors, reachable from the start with every door shut",
         fronts_reached, 3},
        {"(11, 2), at the fast-reload machine, reachable with the doors shut", reachable(0, 11, 2), 0},
        {"(11, 2) reachable with the cell wing's doors open", reachable(1, 11, 2), 1},
        {"(2, 28), at the thick-skin machine, reachable with every door shut", reachable(0, 2, 28), 1},
        {"SMG_DAMAGE", SMG_DAMAGE, 1},
        {"SMG_MAG", SMG_MAG, 24},
        {"SMG_RECOIL_WAKES", SMG_RECOIL_WAKES, 1},
        {"HARPOON_DAMAGE", HARPOON_DAMAGE, 6},
        {"HARPOON_MAG", HARPOON_MAG, 3},
        {"broken columns in the submachine gun's runs", smg_runs_bad, 0},
        {"submachine gun pixels not in the gun's own colors", smg_off_colors, 0},
        {"submachine gun pixels not mirrored about its middle column", smg_unmirrored, 0},
        {"the submachine gun's first row with pixels (its front sight)", smg_top, 2},
        {"broken columns in the harpoon gun's runs", harpoon_runs_bad, 0},
        {"harpoon gun pixels not in the gun's own colors", harpoon_off_colors, 0},
        {"harpoon gun pixels not mirrored about its middle column", harpoon_unmirrored, 0},
        {"the harpoon gun's first row with pixels (the harpoon's tip)", harpoon_top, 0},
        {"PAP_PRICE", PAP_PRICE, 3000},
        {"the wall type at (1, 15)", world_map[1][15], PAP_WALL},
        {"the cells of the upgrade machine's wall type", type_cells[PAP_WALL], 1},
        {"open cells in front of them: the 5 above, (2, 15), (10, 15), (12, 2), (11, 29)", fronts_open, 9},
        {"(2, 15), at the upgrade machine, reachable with only the cell wing's doors open",
         reachable(1, 2, 15), 0},
        {"(2, 15) reachable with the chapel's doors open", reachable(2, 2, 15), 1},
        {"the upgrade's colors as the spec says (of 16)", pap_colors, 16},
        {"the upgraded muzzle flash's colors as the spec says (of 4)", pap_flash_colors, 4},
        {"RUN_PRICE", RUN_PRICE, 1500},
        {"RAPID_PRICE", RAPID_PRICE, 2500},
        {"LIFE_PRICE", LIFE_PRICE, 2000},
        {"MOVE_STEP", MOVE_STEP, 40},
        {"RUN_STEP", RUN_STEP, 60},
        {"player.c's running bit is what owned keeps for it", RUN_BIT, BOUGHT(RUN_FASTER)},
        {"the wall type at (11, 15)", world_map[11][15], RUN_WALL},
        {"the wall type at (12, 1)", world_map[12][1], RAPID_WALL},
        {"the wall type at (11, 30)", world_map[11][30], LIFE_WALL},
        {"the cells of the running machine's wall type", type_cells[RUN_WALL], 1},
        {"the cells of the rapid-fire machine's wall type", type_cells[RAPID_WALL], 1},
        {"the cells of the spare-life machine's wall type", type_cells[LIFE_WALL], 1},
        {"(10, 15), at the running machine, reachable with every door shut", reachable(0, 10, 15), 1},
        {"(12, 2), at the rapid-fire machine, reachable with the doors shut", reachable(0, 12, 2), 0},
        {"(12, 2) reachable with the cell wing's doors open", reachable(1, 12, 2), 1},
        {"(11, 29), at the spare-life machine, reachable with every door shut", reachable(0, 11, 29), 1},
        {"the machines' colors as the spec says (of 10)", machine_colors, 10},
        {"POWER_ROLL", POWER_ROLL, SPEC_ROLL},
        {"PICKUP_SECONDS", PICKUP_SECONDS, SPEC_PICKUP_SECONDS},
        {"BOOST_SECONDS", BOOST_SECONDS, SPEC_BOOST_SECONDS},
        {"PICKUP_TEXELS", PICKUP_TEXELS, SPEC_PICKUP_TEXELS},
        {"GROWL_RANGE", GROWL_RANGE, SPEC_GROWL_RANGE},
        {"the power-up's picture: the crate's, in colors 5..7, all glowing", pickup_pic, 1},
        {"the power-up's golds as the spec says (of 3)", gold, 3},
        {"walls, zombies and props in a power-up's gold (at any fog step)", gold_elsewhere, 0},
        {"crate pixels not the same mirrored", crate_unmirrored, 0},
        {"pictures of wall types 15 and up the column cache gets wrong (check_wall_codes())", check_wall_codes(), 0},
        {"zombies whose power-up, lying in its place, holds the round with every zombie gone (of 5)",
         round_held_by(1), 5},
        {"NUM_ZOMBIES: the most zombies at once", NUM_ZOMBIES, 5},
        {"MAX_SEEN: the room for world sprites in a frame", MAX_SEEN, SPEC_ROOM},
        {"a boost running holds the round with every zombie gone", round_held_by(0), 0},
    };
    spec_numbers = (int)(sizeof n / sizeof n[0]);
    for (int k = 0; k < spec_numbers; k++)
        if (n[k].game != n[k].spec)
        {
            printf("  %s is %ld in the game, %ld in the spec\n", n[k].name, n[k].game, n[k].spec);
            spec_errors++;
        }
}

/* project() keeps the step in 16 bits and sprite_column() works out the image
   column in 16 bits: (x - left) * w with x - left < width. Both hold when the
   sprite is closest (1/8 cell away, forward = 32): width = 97 * 256 * w /
   (texels * 32), step = WALL_SCALE * 8 * 256 / texels. Checked for every
   world sprite and the test's own picture. */
static void check_sprite_math(void)
{
    struct
    {
        const Sprite *s;
        uint8_t texels;
    } all[NUM_WORLD + 2];
    for (unsigned k = 0; k < NUM_WORLD; k++)
    { /* (the zombie kinds' pictures are the zombie's in other colors) */
        all[k].s = k < NUM_ZOMBIES ? &zombie_sprite : PROP(k).spr;
        all[k].texels = k < NUM_ZOMBIES ? ZOMBIE_TEXELS : PROP(k).texels;
    }
    all[NUM_WORLD].s = &solid_sprite;
    all[NUM_WORLD].texels = solid_sprite.height;
    all[NUM_WORLD + 1].s = &pickup_sprite; /* a power-up, a quarter of a wall tall */
    all[NUM_WORLD + 1].texels = SPEC_PICKUP_TEXELS;
    for (unsigned k = 0; k <= NUM_WORLD + 1; k++)
    {
        long w = all[k].s->width, t = all[k].texels;
        long width = 97L * 256 * w / (t * 32), step = (long)WALL_SCALE * 8 * 256 / t;
        if ((width - 1) * w > 32767 || step > 65535)
        {
            printf("  world sprite %u (%ld px wide, %ld image rows per wall) is too big for the 16-bit math\n",
                   k, w, t);
            sprite_math_errors++;
        }
    }
}

int main(int argc, char **argv)
{
    if (argc != 6 && !(argc == 7 && (strcmp(argv[6], "rounds") == 0 || strcmp(argv[6], "story") == 0)))
    {
        fprintf(stderr, "usage: %s SEED WAKES TELEPORT_EVERY OUT_DIR SHOWCASE [rounds|story]\n", argv[0]);
        return 2;
    }
    seed = atoi(argv[1]);
    frames = atoi(argv[2]);
    teleport_every = atoi(argv[3]);
    out_dir = argv[4];
    showcase = atoi(argv[5]);
    rounds_mode = argc == 7 && strcmp(argv[6], "rounds") == 0;
    story_mode = argc == 7 && strcmp(argv[6], "story") == 0;
    rng = 2463534242u ^ ((uint32_t)seed * 2654435761u);
    if (!rng)
        rng = 1;
    crc_init();
    for (int i = 0; i < 32; i++)
    { /* the colors that glow: zombie eyes (every kind's), the lamps' lanterns */
        for (int k = NORMAL; k <= BOSS; k++)
            if (spec_look(k)->glow & (1UL << i))
                eye_colors[n_eye++] = spec_look(k)->palette[i];
        if (lamp_sprite.glow & (1UL << i))
            lamp_colors[n_lamp++] = lamp_sprite.palette[i];
    }
    for (int k = NORMAL; k <= BOSS; k++)
        for (int i = 1; i < spec_look(k)->palette_size; i++)
            for (uint8_t s = 0; s <= 3; s++)
            {
                uint16_t c = darken(spec_look(k)->palette[i], s);
                if (c)
                    zombie_color[c] = 1;
            }
    decode_gun_runs();
    setvbuf(stdout, NULL, _IOLBF, 0);
    check_spec_numbers();
    check_sprite_math();
    return game_main(); /* never returns: host_sleep() ends the test */
}
