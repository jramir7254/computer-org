#include "map.h"
#include "util.h"

/* The island prison at night, 24 rows (x) by 32 columns (y). The letter picture
   in each comment shows the row: . open ground  # granite sea wall  G planks
   (guardhouse, boathouse)  C concrete (cell wing, sally port)  I rusted bars
   (the cells; windows in the chapel, the infirmary and the sally port)  B old
   brick (mess wing)  L whitewash (rotunda, watch tower, chapel, infirmary,
   lighthouse)  F chain-link fence  T a barred window in the planks  R the
   rifle for sale, on the guardhouse's back wall  S the shotgun for sale, on
   the boathouse's back wall  D the cell wing's locked doors  K the chapel's
   locked doors  P the pack-a-punch machine (the gun in your hands
   upgraded, for sale)  A, H, W, Q and E machines too, each in its own
   colors, selling faster reloads (A, green), a thick skin (H, red: more
   health), running faster (W, yellow), rapid fire (Q, orange) and a spare
   life (E, light blue). Each wall type has its own picture (wall_textures,
   below), but S shows R's in its own colors, K D's, and A, H, W, Q and E
   P's.
   The Watch: a floodlit rotunda in the middle, rows 9-14 by columns 11-20,
   with the watch tower in it, (11, 15) to (12, 16), and four arms off it
   like a cross's. You start in the guardhouse, cell (3, 4), facing its door
   at (5, 4), with the rifle (1, 4) behind you; the T's at (5, 2), (5, 6) and
   (3, 7) are its windows. The door opens onto the parade ground, and across
   that lies the west arm, the cell wing: a corridor between barred cells,
   locked (its doors at (9, 4), (14, 4), (11, 10) and (12, 10) open together,
   for points), with the fast-reload and rapid-fire machines at its far
   end, (11, 1) and (12, 1). The north arm is the chapel, its red doors (7, 15)
   and (7, 16) locked (they open together, for points), the pack-a-punch
   machine at its altar, (1, 15). East of the chapel lie the exercise yard,
   fenced, its gate at (6, 22), and the infirmary, its door (5, 27) across
   from the thick-skin machine, (1, 28). The east arm is the mess wing, long
   tables down the middle, open to the rotunda at (11, 21) and (12, 21), its
   doors at (9, 26) and (14, 26), the spare-life machine at its far end,
   (11, 30). The south arm, the sally port, runs between concrete walls from
   (16, 15) and (16, 16) down to the quay, rows 21 and 22, along the sea
   wall. West of the sally port lie the boat slip and the boathouse (the
   shotgun at (18, 1), its door at (20, 3), a window at (18, 6)); east of it
   the lighthouse point and the lighthouse, its door at (18, 25). The
   fast-reload, rapid-fire and pack-a-punch machines are only seen from
   inside. */
const uint8_t world_map[MAP_WIDTH][MAP_HEIGTH] = {
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},     /*  0 ################################ */
    {1, 2, 2, 2, 9, 2, 2, 2, 0, 0, 0, 0, 6, 6, 6, 15, 6, 6, 6, 6, 0, 0, 0, 0, 0, 6, 6, 6, 14, 6, 6, 1},   /*  1 #GGGRGGG....LLLPLLLL.....LLLHLL# */
    {1, 2, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 6, 1},     /*  2 #G.....G....L......L.....L....L# */
    {1, 2, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 6, 1},     /*  3 #G.....T....I......I.....I....L# */
    {1, 2, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 6, 1},     /*  4 #G.....G....L......L.....L....L# */
    {1, 2, 8, 2, 0, 2, 8, 2, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 6, 6, 0, 6, 6, 6, 1},     /*  5 #GTG.GTG....I......I.....LL.LLL# */
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 6, 7, 7, 0, 7, 7, 0, 0, 0, 0, 0, 0, 1},     /*  6 #...........L......LFF.FF......# */
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 6, 6, 12, 12, 6, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},   /*  7 #...........LLLKKLLL...........# */
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},     /*  8 #..............................# */
    {1, 3, 3, 3, 11, 3, 3, 3, 3, 3, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 5, 5, 5, 5, 0, 5, 5, 5, 5, 1},    /*  9 #CCCDCCCCCL..........LBBBB.BBBB# */
    {1, 3, 4, 4, 0, 4, 4, 3, 4, 4, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 5, 1},     /* 10 #CII.IICIIL..........L........B# */
    {1, 13, 0, 0, 0, 0, 0, 0, 0, 0, 11, 0, 0, 0, 0, 16, 6, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 5, 0, 0, 18, 1}, /* 11 #A........D....WL.......B..B..E# */
    {1, 17, 0, 0, 0, 0, 0, 0, 0, 0, 11, 0, 0, 0, 0, 6, 6, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 5, 0, 0, 5, 1},   /* 12 #Q........D....LL.......B..B..B# */
    {1, 3, 4, 4, 0, 4, 4, 3, 4, 4, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 5, 1},     /* 13 #CII.IICIIL..........L........B# */
    {1, 3, 3, 3, 11, 3, 3, 3, 3, 3, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 5, 5, 5, 5, 0, 5, 5, 5, 5, 1},    /* 14 #CCCDCCCCCL..........LBBBB.BBBB# */
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},     /* 15 #..............................# */
    {1, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0, 6, 6, 6, 0, 0, 6, 6, 6, 0, 0, 0, 0, 0, 0, 6, 6, 6, 0, 0, 1},     /* 16 #GGGGGG.....LLL..LLL......LLL..# */
    {1, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 6, 0, 0, 0, 6, 0, 1},     /* 17 #G....G.....C......C.....L...L.# */
    {1, 10, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 1},    /* 18 #S....T.....C......C.........L.# */
    {1, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 6, 0, 0, 0, 6, 0, 1},     /* 19 #G....G.....C......C.....L...L.# */
    {1, 2, 2, 0, 2, 2, 2, 0, 0, 0, 0, 0, 3, 3, 4, 0, 0, 4, 3, 3, 0, 0, 0, 0, 0, 0, 6, 6, 6, 0, 0, 1},     /* 20 #GG.GGG.....CCI..ICC......LLL..# */
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},     /* 21 #..............................# */
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},     /* 22 #..............................# */
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},     /* 23 ################################ */
};

/* Every wall picture: TEX_H rows of TEX_W texels, the top row first, the left
   texel first (as you face the wall). Each texel is a number 1..TEX_COLORS,
   which of the wall type's colors it shows (wall_palettes, below): the numbers
   make the picture, and each picture's comment says what they stand for.
   Wall type t shows picture wall_texture[t - 1]. TEXROW() packs a row's 8
   texels into 2 bytes, 2 bits a texel: texel u (0..7, from the left) is bit u
   of both, the low bit of its number - 1 in the first byte, the high bit in
   the second (map.h). */
#define TEXBIT(v, u, b) (((((v) - 1) >> (b)) & 1) << (u))
#define TEXROW(t0, t1, t2, t3, t4, t5, t6, t7)                                                         \
    {                                                                                                  \
        TEXBIT(t0, 0, 0) | TEXBIT(t1, 1, 0) | TEXBIT(t2, 2, 0) | TEXBIT(t3, 3, 0) | TEXBIT(t4, 4, 0) | \
            TEXBIT(t5, 5, 0) | TEXBIT(t6, 6, 0) | TEXBIT(t7, 7, 0),                                    \
        TEXBIT(t0, 0, 1) | TEXBIT(t1, 1, 1) | TEXBIT(t2, 2, 1) | TEXBIT(t3, 3, 1) | TEXBIT(t4, 4, 1) | \
            TEXBIT(t5, 5, 1) | TEXBIT(t6, 6, 1) | TEXBIT(t7, 7, 1)}
const uint8_t wall_textures[NUM_TEXTURES][TEX_H][2] = {
    /* 1 #  granite sea wall: big dressed blocks in dark mortar.
       1 mortar, 2 stone, 3 lit edge, 4 shadow */
    {
        TEXROW(1, 3, 3, 3, 3, 3, 3, 3), /* a block: its top edge catches the light */
        TEXROW(1, 3, 2, 2, 2, 2, 2, 4),
        TEXROW(1, 3, 2, 2, 4, 2, 2, 4), /* flecks in the stone */
        TEXROW(1, 3, 2, 2, 2, 2, 2, 4),
        TEXROW(1, 3, 2, 4, 2, 2, 2, 4),
        TEXROW(1, 3, 2, 2, 2, 2, 2, 4),
        TEXROW(1, 4, 4, 4, 4, 4, 4, 4), /* its bottom edge in shadow */
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* mortar */
        TEXROW(3, 3, 3, 3, 1, 3, 3, 3), /* the next course, its joints half a block over */
        TEXROW(2, 2, 2, 4, 1, 3, 2, 2),
        TEXROW(2, 4, 2, 4, 1, 3, 2, 2),
        TEXROW(2, 2, 2, 4, 1, 3, 2, 2),
        TEXROW(2, 2, 2, 4, 1, 3, 2, 4),
        TEXROW(2, 2, 2, 4, 1, 3, 2, 2),
        TEXROW(4, 4, 4, 4, 1, 4, 4, 4),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
    },
    /* 2 G  planks (guardhouse, boathouse): weathered boards, nailed.
       1 gap, 2 wood, 3 light wood, 4 nail */
    {
        TEXROW(2, 2, 2, 2, 2, 3, 3, 2), /* a board, with grain (the window's top and bottom boards too) */
        TEXROW(2, 3, 3, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 3, 3, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* the gap to the next board */
        TEXROW(2, 2, 1, 3, 3, 2, 2, 2), /* two boards' ends, nailed down */
        TEXROW(2, 4, 1, 4, 2, 2, 3, 3),
        TEXROW(3, 2, 1, 2, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 3, 3, 2, 2, 2, 1, 2),
        TEXROW(2, 2, 2, 2, 2, 4, 1, 4),
        TEXROW(2, 2, 2, 3, 3, 2, 1, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 3, 3, 2, 2, 2),
        TEXROW(3, 3, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 3, 3, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* a gap, down at the floor */
    },
    /* 3 C  concrete (cell wing, sally port): cast in panels, cracked and grimy.
       1 concrete, 2 seam, 3 stain, 4 crack */
    {
        TEXROW(2, 1, 1, 1, 1, 1, 1, 1), /* a seam down the left edge, between two panels */
        TEXROW(2, 1, 1, 1, 1, 1, 4, 1), /* a crack */
        TEXROW(2, 1, 1, 1, 1, 1, 4, 1),
        TEXROW(2, 1, 1, 1, 1, 4, 1, 1),
        TEXROW(2, 1, 1, 1, 1, 4, 1, 1),
        TEXROW(2, 1, 1, 1, 4, 1, 1, 1),
        TEXROW(2, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2), /* the seam between two pours */
        TEXROW(2, 1, 3, 1, 1, 1, 3, 1), /* water stains running down from it */
        TEXROW(2, 1, 3, 1, 1, 1, 3, 1),
        TEXROW(2, 1, 3, 1, 1, 1, 1, 1),
        TEXROW(2, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 3, 3, 3, 3, 3, 3, 3), /* grime along the floor */
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
    },
    /* 4 I  cell bars: rusted iron, the dark cell behind.
       1 dark cell, 2 rust, 3 lit iron, 4 dark rust */
    {
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3), /* the top rail */
        TEXROW(4, 4, 4, 4, 4, 4, 4, 4),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1), /* two bars, lit from the left */
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(1, 3, 2, 1, 1, 3, 4, 1),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3), /* a cross bar */
        TEXROW(4, 4, 4, 4, 4, 4, 4, 4),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(1, 3, 4, 1, 1, 3, 2, 1),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(1, 3, 2, 1, 1, 3, 2, 1),
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3), /* the bottom rail */
        TEXROW(4, 4, 4, 4, 4, 4, 4, 4),
    },
    /* 5 B  old brick (mess wing): long bricks, worn.
       1 mortar, 2 brick, 3 light brick, 4 dark brick */
    {
        TEXROW(1, 2, 2, 3, 2, 2, 2, 2), /* a course of bricks */
        TEXROW(1, 2, 2, 2, 2, 2, 4, 2),
        TEXROW(1, 4, 2, 2, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* mortar */
        TEXROW(2, 2, 2, 2, 1, 2, 3, 2), /* the next course, its joints half a brick over */
        TEXROW(2, 4, 2, 2, 1, 2, 2, 2),
        TEXROW(2, 2, 2, 4, 1, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 2, 3, 2, 2, 2, 2, 4),
        TEXROW(1, 2, 2, 2, 4, 2, 2, 2),
        TEXROW(1, 2, 2, 2, 2, 2, 3, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(3, 2, 2, 2, 1, 2, 2, 2),
        TEXROW(2, 2, 4, 2, 1, 2, 4, 2),
        TEXROW(2, 2, 2, 2, 1, 3, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
    },
    /* 6 L  whitewash (rotunda, watch tower, chapel, infirmary, lighthouse):
       lapped boards, floodlit.
       1 whitewash, 2 shadow, 3 weathered */
    {
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* a board */
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2), /* the shadow under the next board's edge */
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 1, 1, 1, 1, 3, 3, 1), /* weathered */
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 3, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 1, 1, 3, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
    },
    /* 7 F  chain-link fence: wire diamonds over the dark, a post per cell.
       1 night, 2 wire, 3 pipe, 4 shadow */
    {
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3), /* the top rail */
        TEXROW(3, 4, 4, 4, 4, 4, 4, 4), /* its shadow; a post down the left edge */
        TEXROW(3, 1, 2, 1, 1, 1, 2, 1), /* the mesh: big wire diamonds, crossing at the posts */
        TEXROW(3, 1, 1, 2, 1, 2, 1, 1),
        TEXROW(3, 1, 1, 1, 2, 1, 1, 1),
        TEXROW(3, 1, 1, 2, 1, 2, 1, 1),
        TEXROW(3, 1, 2, 1, 1, 1, 2, 1),
        TEXROW(3, 2, 1, 1, 1, 1, 1, 2),
        TEXROW(3, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(3, 2, 1, 1, 1, 1, 1, 2),
        TEXROW(3, 1, 2, 1, 1, 1, 2, 1),
        TEXROW(3, 1, 1, 2, 1, 2, 1, 1),
        TEXROW(3, 1, 1, 1, 2, 1, 1, 1),
        TEXROW(3, 1, 1, 2, 1, 2, 1, 1),
        TEXROW(3, 1, 2, 1, 1, 1, 2, 1),
        TEXROW(3, 2, 1, 1, 1, 1, 1, 2),
    },
    /* 8 T  a barred window in the planks (guardhouse, boathouse).
       1 night, 2 wood, 3 light wood, 4 iron */
    {
        TEXROW(2, 2, 2, 2, 2, 3, 3, 2), /* a board, with grain */
        TEXROW(2, 3, 3, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 3, 3, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* the gap to the next board */
        TEXROW(2, 3, 3, 3, 3, 3, 3, 2), /* the window frame */
        TEXROW(2, 1, 4, 1, 1, 4, 1, 2), /* the window: two iron bars over the night */
        TEXROW(2, 1, 4, 1, 1, 4, 1, 2),
        TEXROW(2, 1, 4, 1, 1, 4, 1, 2),
        TEXROW(2, 1, 4, 1, 1, 4, 1, 2),
        TEXROW(2, 1, 4, 1, 1, 4, 1, 2),
        TEXROW(2, 3, 3, 3, 3, 3, 3, 2), /* the sill */
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* a gap */
        TEXROW(2, 2, 2, 3, 3, 2, 2, 2), /* a board */
        TEXROW(3, 3, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 3, 3, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* a gap, down at the floor */
    },
    /* 9 R  the rifle for sale: an olive rifle lying across a guardhouse board
       at eye height, stock to the left, muzzle to the right.
       1 gap and shadow, 2 wood, 3 worn olive, 4 olive drab */
    {
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2), /* the board */
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* the gap to the next board */
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(3, 3, 3, 3, 3, 3, 3, 2), /* the rifle's top edge, worn bright: stock, receiver, barrel */
        TEXROW(4, 4, 4, 4, 1, 1, 1, 2), /* the stock and the receiver; the barrel's shadow */
        TEXROW(4, 1, 2, 4, 2, 2, 2, 2), /* the butt; the magazine */
        TEXROW(1, 2, 2, 4, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(2, 2, 2, 2, 2, 2, 2, 2),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* a gap, down at the floor */
    },
    /* 10 D  a locked door (the cell wing's; K, the chapel's, in its own
       colors): planks in iron bands, riveted, with a lock, in a dark frame.
       1 frame, 2 door, 3 band, 4 rivet and lock */
    {
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* the lintel's shadow */
        TEXROW(1, 4, 3, 3, 3, 3, 4, 1), /* a band, riveted at both ends */
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 4, 3, 3, 3, 3, 4, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 2, 2, 2, 2, 4, 2, 1), /* the lock */
        TEXROW(1, 2, 2, 2, 2, 4, 2, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 4, 3, 3, 3, 3, 4, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 2, 2, 2, 2, 2, 2, 1),
        TEXROW(1, 4, 3, 3, 3, 3, 4, 1),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1), /* the threshold */
    },
    /* 11 P  the pack-a-punch machine against the chapel's whitewash: a
       steel cabinet down to the floor, a lightning bolt glowing on its
       front, and the glowing slot the gun goes into (A, H, W, Q and E are
       machines like it, in their own colors).
       1 the wall around it, 2 steel, 3 dark edge, 4 glow */
    {
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(1, 1, 1, 1, 1, 1, 1, 1),
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3), /* the machine's top */
        TEXROW(3, 2, 2, 2, 2, 4, 2, 3), /* the bolt, from its top right... */
        TEXROW(3, 2, 2, 2, 4, 4, 2, 3),
        TEXROW(3, 2, 2, 4, 4, 2, 2, 3),
        TEXROW(3, 2, 4, 4, 4, 4, 2, 3),
        TEXROW(3, 2, 2, 4, 4, 2, 2, 3),
        TEXROW(3, 2, 4, 4, 2, 2, 2, 3),
        TEXROW(3, 2, 4, 2, 2, 2, 2, 3), /* ...down to its tip on the left */
        TEXROW(3, 2, 2, 2, 2, 2, 2, 3),
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3),
        TEXROW(3, 4, 4, 4, 4, 4, 4, 3), /* the slot */
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3),
        TEXROW(3, 2, 2, 2, 2, 2, 2, 3),
        TEXROW(3, 3, 3, 3, 3, 3, 3, 3), /* its foot */
    },
};

/* The picture each wall type shows: S the rifle board's (R), K the door's (D),
   A, H, W, Q and E the pack-a-punch machine's (P) */
const uint8_t wall_texture[NUM_WALL_TYPES] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 8, 9, 9, 10, 10, 10, 10, 10, 10};

/* Each wall type's colors: wall_palettes[t - 1][v - 1] is the color of a texel
   v (1..TEX_COLORS) in wall type t's picture. The second color is the one the
   map shows the type in (main.c). The whitewash (6) is floodlit: main.c never
   darkens it. BGR() is in util.h. */
const uint16_t wall_palettes[NUM_WALL_TYPES][TEX_COLORS] = {
    {BGR(40, 44, 52), BGR(96, 104, 116), BGR(120, 128, 140), BGR(72, 78, 88)},     /* 1 #  mortar, stone, lit edge, shadow */
    {BGR(16, 20, 36), BGR(116, 88, 62), BGR(160, 124, 84), BGR(76, 80, 90)},       /* 2 G  gap, wood, light wood, nail */
    {BGR(168, 174, 162), BGR(112, 118, 110), BGR(140, 146, 136), BGR(90, 94, 88)}, /* 3 C  concrete, seam, stain, crack */
    {BGR(24, 20, 24), BGR(132, 74, 50), BGR(172, 104, 70), BGR(92, 50, 36)},       /* 4 I  dark cell, rust, lit iron, dark rust */
    {BGR(88, 80, 72), BGR(132, 58, 50), BGR(156, 74, 60), BGR(104, 44, 38)},       /* 5 B  mortar, brick, light brick, dark brick */
    {BGR(230, 228, 212), BGR(176, 172, 158), BGR(206, 202, 186), 0},               /* 6 L  whitewash, shadow, weathered */
    {BGR(20, 24, 32), BGR(104, 120, 108), BGR(140, 156, 144), BGR(80, 92, 84)},    /* 7 F  night, wire, pipe, shadow */
    {BGR(16, 20, 36), BGR(116, 88, 62), BGR(160, 124, 84), BGR(76, 80, 90)},       /* 8 T  night, wood, light wood, iron */
    {BGR(16, 20, 36), BGR(116, 88, 62), BGR(150, 166, 96), BGR(92, 112, 58)},      /* 9 R  gap, wood, worn olive, olive drab */
    {BGR(16, 20, 36), BGR(116, 88, 62), BGR(176, 180, 188), BGR(84, 40, 22)},      /* 10 S  9's picture: gap, wood, steel, walnut */
    {BGR(20, 22, 28), BGR(78, 92, 88), BGR(120, 132, 128), BGR(196, 168, 92)},     /* 11 D  frame, steel door, lit band, brass */
    {BGR(24, 18, 18), BGR(150, 36, 30), BGR(56, 52, 52), BGR(200, 170, 90)},       /* 12 K  D's picture: frame, red door, iron, brass */
    {BGR(168, 174, 162), BGR(30, 110, 60), BGR(8, 32, 16), BGR(140, 255, 150)},    /* 13 A  P's picture: concrete, green steel, edge, green */
    {BGR(230, 228, 212), BGR(150, 22, 20), BGR(40, 8, 6), BGR(255, 70, 60)},       /* 14 H  P's picture: whitewash, red steel, edge, red */
    {BGR(230, 228, 212), BGR(64, 40, 100), BGR(22, 14, 34), BGR(200, 132, 255)},   /* 15 P  whitewash, violet steel, edge, glow */
    {BGR(230, 228, 212), BGR(176, 132, 8), BGR(48, 34, 2), BGR(255, 236, 64)},     /* 16 W  P's picture: whitewash, gold steel, edge, yellow */
    {BGR(168, 174, 162), BGR(160, 70, 10), BGR(48, 20, 4), BGR(255, 150, 40)},     /* 17 Q  P's picture: concrete, orange steel, edge, orange */
    {BGR(132, 58, 50), BGR(40, 100, 170), BGR(10, 24, 48), BGR(140, 230, 255)},    /* 18 E  P's picture: brick, blue steel, edge, light blue */
};

/* noinline: inlined into is_wall(), it would be there twice */
__attribute__((noinline)) uint8_t map_cell(uint8_t x, uint8_t y)
{
    uint8_t t = world_map[x][y];
    if ((uint8_t)(t - DOOR_WALL) < NUM_DOORS && (owned & (t - DOOR_WALL + 1))) /* (bits 0 and 1: 1, 2) */
        t = 0;
    return t;
}

uint8_t is_wall(int16_t x, int16_t y)
{
#ifdef __MSP430__
    /* swpb (swap bytes) brings the high byte down: x256 back to a cell number,
       as x >> 8 does, but without GCC's shift helper, a call that loops 8 times */
    __asm__("swpb %0" : "+r"(x));
    __asm__("swpb %0" : "+r"(y));
    return map_cell(x, y); /* (the low byte) */
#else
    return map_cell(x >> 8, y >> 8); /* >> 8 turns x256 back into a cell number */
#endif
}
