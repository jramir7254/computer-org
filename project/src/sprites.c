#include "sprites.h"
#include "util.h"

const uint8_t gun_sprite_mask[GUN_SPRITE_W][GUN_SPRITE_H] = {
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

const uint16_t gun_sprite_palette[12] = {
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

const Sprite gun_sprite = {GUN_SPRITE_W, GUN_SPRITE_H, 12, &gun_sprite_mask[0][0], gun_sprite_palette};

const uint8_t gunshot_sprite_mask[GUNSHOT_SPRITE_H][GUNSHOT_SPRITE_W] = {
    {3, 0, 2, 1, 2, 0, 3}, // corner sparks + top flame
    {0, 2, 1, 1, 1, 2, 0}, // hot core, centered on [1][3]
    {3, 0, 2, 1, 2, 0, 3}  // corner sparks + bottom flame
};

const uint16_t gunshot_sprite_palette[4] = {
    WHITE,        // 0: transparent
    COLOR_YELLOW, // 1: hot core
    COLOR_ORANGE, // 2: flame
    COLOR_RED     // 3: sparks / outer edge
};

const Sprite gunshot_sprite = {
    GUNSHOT_SPRITE_W,
    GUNSHOT_SPRITE_H,
    4,
    &gunshot_sprite_mask[0][0],
    gunshot_sprite_palette};

#define Z2_SKIN_EDGE 0x3165      // ~#2E2E36
#define Z2_SKIN_SHADOW 0x62ab    // ~#585660
#define Z2_SKIN 0x83f0           // ~#807C82
#define Z2_SKIN_LIGHT 0x9cd4     // ~#A09A9C
#define Z2_SKIN_HIGHLIGHT 0xb5b7 // ~#BCB6B2
#define Z2_EYE_CORE 0x3ebf       // ~#FFD63C
#define Z2_EYE_GLOW 0x1bdd       // ~#E87818
#define Z2_HAIR 0x1905           // ~#2A221E
#define Z2_BONE 0xb67a           // ~#D6CCB2
#define Z2_BLOOD_DARK 0x086b     // ~#5C0E0E
#define Z2_BLOOD 0x18d3          // ~#9C1A18
#define Z2_SHIRT_EDGE 0x3123     // ~#1E2634
#define Z2_SHIRT_SHADOW 0x51e6   // ~#303C50
#define Z2_SHIRT 0x6aa8          // ~#46566C
#define Z2_SHIRT_LIGHT 0x8b8c    // ~#607288
#define Z2_PANTS_EDGE 0x2187     // ~#3A3022
#define Z2_PANTS_SHADOW 0x324b   // ~#584A34
#define Z2_PANTS 0x4b2e          // ~#766448
#define Z2_PANTS_LIGHT 0x5bf2    // ~#927E5C

const uint8_t zombie_sprite_mask[ZOMBIE_SPRITE_H][ZOMBIE_SPRITE_W] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 9, 9, 9, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // messy hair
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 9, 9, 1, 9, 1, 9, 9, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 3, 4, 5, 6, 5, 4, 3, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 3, 0, 3, 0, 0, 0, 0, 0, 2, 3, 3, 4, 5, 4, 3, 3, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // raised claw (screen-left)
    {2, 4, 2, 4, 2, 0, 0, 0, 0, 2, 8, 7, 3, 4, 3, 7, 8, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // glowing eyes
    {2, 4, 5, 4, 2, 0, 0, 0, 0, 2, 3, 4, 3, 5, 3, 4, 3, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {2, 4, 12, 4, 2, 0, 0, 0, 0, 2, 3, 4, 1, 4, 1, 4, 3, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // nose holes
    {0, 2, 4, 3, 2, 0, 0, 0, 0, 2, 4, 1, 10, 1, 10, 1, 4, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // teeth
    {0, 0, 2, 4, 3, 2, 0, 0, 0, 0, 2, 12, 1, 1, 1, 12, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // bloody open mouth
    {0, 0, 0, 13, 15, 14, 13, 0, 0, 0, 0, 2, 12, 11, 12, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 13, 15, 15, 14, 14, 14, 14, 13, 3, 12, 3, 13, 14, 14, 14, 14, 14, 13, 0, 0, 0, 0, 0}, // hunched shoulders, bloody neck
    {0, 0, 0, 0, 0, 13, 15, 15, 15, 16, 16, 16, 3, 4, 3, 16, 16, 16, 15, 15, 15, 14, 13, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 13, 13, 14, 15, 16, 16, 2, 4, 2, 16, 16, 15, 14, 13, 15, 14, 13, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 13, 14, 15, 13, 10, 10, 11, 10, 10, 13, 15, 14, 13, 15, 14, 13, 0, 0, 0, 0}, // torn shirt, exposed ribs
    {0, 0, 0, 0, 0, 0, 0, 13, 14, 15, 12, 11, 11, 11, 11, 11, 12, 15, 14, 13, 4, 3, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 13, 14, 15, 13, 10, 10, 11, 10, 10, 13, 15, 14, 13, 4, 3, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 13, 14, 14, 12, 12, 11, 11, 11, 12, 12, 14, 14, 13, 4, 3, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 13, 14, 14, 15, 15, 12, 15, 12, 15, 15, 14, 14, 13, 4, 3, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 13, 14, 13, 15, 15, 15, 15, 15, 15, 15, 13, 14, 13, 12, 3, 2, 0, 0, 0, 0}, // dangling arm (screen-right)
    {0, 0, 0, 0, 0, 0, 0, 13, 13, 4, 13, 15, 15, 15, 15, 15, 13, 4, 13, 13, 4, 4, 3, 2, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 9, 9, 9, 9, 9, 10, 9, 9, 9, 9, 9, 17, 12, 4, 12, 2, 0, 0, 0}, // belt / bloody hand
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 20, 19, 20, 20, 20, 19, 20, 20, 19, 17, 3, 2, 3, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 19, 18, 17, 18, 19, 19, 20, 19, 17, 2, 0, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 18, 17, 0, 17, 18, 19, 20, 19, 17, 0, 0, 0, 0, 0, 0, 0}, // legs split
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 18, 17, 0, 17, 18, 19, 20, 19, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 20, 19, 18, 19, 17, 0, 17, 19, 20, 19, 18, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 18, 19, 19, 17, 0, 17, 19, 19, 18, 19, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 18, 17, 0, 17, 19, 12, 19, 18, 17, 0, 0, 0, 0, 0, 0, 0}, // blood-stained pants
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 2, 4, 19, 17, 0, 17, 20, 19, 19, 18, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 18, 17, 0, 17, 19, 20, 11, 18, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 18, 19, 20, 17, 0, 17, 19, 18, 19, 20, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 18, 17, 0, 17, 18, 19, 17, 18, 17, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 17, 19, 20, 19, 18, 17, 0, 1, 9, 9, 9, 9, 9, 1, 0, 0, 0, 0, 0, 0}, // screen-right foot RAISED (2px)
    {0, 0, 0, 0, 0, 0, 0, 17, 18, 19, 17, 18, 17, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // screen-left foot PLANTED
    {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};

const uint16_t zombie_sprite_palette[21] = {
    WHITE,             //  0: transparent
    BLACK,             //  1: black (mouth, shoes)
    Z2_SKIN_EDGE,      //  2: skin edge
    Z2_SKIN_SHADOW,    //  3: skin shadow
    Z2_SKIN,           //  4: skin
    Z2_SKIN_LIGHT,     //  5: skin light
    Z2_SKIN_HIGHLIGHT, //  6: skin highlight
    Z2_EYE_CORE,       //  7: eye glow core
    Z2_EYE_GLOW,       //  8: eye glow
    Z2_HAIR,           //  9: hair / shoes / belt
    Z2_BONE,           // 10: bone / teeth
    Z2_BLOOD_DARK,     // 11: dark blood
    Z2_BLOOD,          // 12: blood
    Z2_SHIRT_EDGE,     // 13: shirt edge
    Z2_SHIRT_SHADOW,   // 14: shirt shadow
    Z2_SHIRT,          // 15: shirt
    Z2_SHIRT_LIGHT,    // 16: shirt light
    Z2_PANTS_EDGE,     // 17: pants edge
    Z2_PANTS_SHADOW,   // 18: pants shadow
    Z2_PANTS,          // 19: pants
    Z2_PANTS_LIGHT     // 20: pants light
};

const Sprite zombie_sprite = {
    ZOMBIE_SPRITE_W,
    ZOMBIE_SPRITE_H,
    21,
    &zombie_sprite_mask[0][0],
    zombie_sprite_palette};
