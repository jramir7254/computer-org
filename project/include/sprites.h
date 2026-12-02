#ifndef SPRITES_H
#define SPRITES_H
#include "stdint.h"
#include "settings.h"

#define GUN_SPRITE_W 25
#define GUN_SPRITE_H 25
#define GUN_SPRITE_COL screenWidth / 3
#define GUN_SPRITE_ROW screenHeight - 50

#define GUNSHOT_SPRITE_W 7
#define GUNSHOT_SPRITE_H 3

#define ZOMBIE_SPRITE_W 27
#define ZOMBIE_SPRITE_H 36

#define GUNSHOT_SPRITE_COL GUN_SPRITE_COL + GUN_SPRITE_W - 9
#define GUNSHOT_SPRITE_ROW screenHeight - 50 - 2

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
} Sprite;

extern const Sprite gun_sprite;

extern const uint8_t gun_sprite_mask[GUN_SPRITE_H][GUN_SPRITE_W];

extern const uint16_t gun_sprite_palette[12];
extern const Sprite gunshot_sprite;

extern const uint8_t gunshot_sprite_mask[GUNSHOT_SPRITE_H][GUNSHOT_SPRITE_W];

extern const uint16_t gunshot_sprite_palette[4];

extern const uint8_t zombie_sprite_mask[ZOMBIE_SPRITE_H][ZOMBIE_SPRITE_W];

extern const uint16_t zombie_sprite_palette[21];

extern const Sprite zombie_sprite;
#endif