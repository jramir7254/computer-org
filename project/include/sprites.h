#ifndef SPRITES_H
#define SPRITES_H
#include "stdint.h"
#include "settings.h"

#define GUN_SPRITE_W 25
#define GUN_SPRITE_H 25
#define GUN_SPRITE_COL screenWidth / 3
/* The hand rests on the status bar: the gun is drawn 50 px tall (scale 2) and
   its bottom 12 px, the sleeve, stay hidden behind the bar (the 3D view draws
   it, and stops at VIEW_H). The gun's top is 24 px under the crosshair (30
   before the HUD took 10 rows off the 3D view). */
#define GUN_SPRITE_ROW (VIEW_H - 38)

#define GUNSHOT_SPRITE_W 7
#define GUNSHOT_SPRITE_H 3

#define ZOMBIE_SPRITE_W 27
#define ZOMBIE_SPRITE_H 36

#define GUNSHOT_SPRITE_COL GUN_SPRITE_COL + GUN_SPRITE_W - 9
#define GUNSHOT_SPRITE_ROW (GUN_SPRITE_ROW - 2)

/* Hand / brown ramp, darkest to lightest */
#define COLOR_DEEP_BROWN 0x1169     /* #4A2C10 */
#define COLOR_DARK_BROWN 0x19CD     /* #6A3A18 */
#define COLOR_HAND_SHADOW 0x2AD5    /* #A85A28 */
#define COLOR_HAND 0x43DA           /* #D07840 */
#define COLOR_HAND_LIGHT 0x64DC     /* #E09860 */
#define COLOR_HAND_HIGHLIGHT 0x9DDD /* #E8B898 */

typedef struct
{
    uint8_t width;
    uint8_t height;
    uint8_t palette_size;
    const uint8_t *mask;     // Added 'const' so it stays in Flash/ROM
    const uint16_t *palette; // Added 'const'
    uint32_t glow;           /* bit i set = palette color i glows (never fades in the fog) */
} Sprite;                    /* glow is last: initializers without it get glow = 0 */
#define GLOW(i) (1UL << (i))

extern const Sprite gun_sprite;

extern const uint8_t gun_sprite_mask[GUN_SPRITE_H][GUN_SPRITE_W];

extern const uint16_t gun_sprite_palette[12];
extern const Sprite gunshot_sprite;

extern const uint8_t gunshot_sprite_mask[GUNSHOT_SPRITE_H][GUNSHOT_SPRITE_W];

extern const uint16_t gunshot_sprite_palette[4];

extern const uint8_t zombie_sprite_mask[ZOMBIE_SPRITE_H][ZOMBIE_SPRITE_W];

extern const uint16_t zombie_sprite_palette[21];

extern const Sprite zombie_sprite;
extern const Sprite runner_sprite, brute_sprite, boss_sprite; /* the zombie in the other kinds' colors */

/* Island prison props: one palette shared by the 8x8 world sprites */
#define WORLD_PALETTE_SIZE 8
extern const uint16_t world_palette[WORLD_PALETTE_SIZE + 3]; /* + the power-up's 3 colors */
extern const Sprite lamp_sprite, crate_sprite;
extern const Sprite pickup_sprite; /* a power-up (main.c): the crate in gold, glowing */
#endif