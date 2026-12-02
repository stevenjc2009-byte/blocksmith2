#include "blocktex_internal.h"

/* dye- group: the grey dye (tinted per dye where it is drawn, dye_rgb()),
 * the ink sac, the cocoa pod, lapis lazuli, lily of the valley and lapis
 * ore (TILE_DYE_FIRST .. TILE_DYE_END - 1), drawn in code as the other
 * tiles, my own pixel art. All but the ore are cut out: every texel is
 * solid or clear. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */
#define ART (TILE_LILY_OF_THE_VALLEY + 1 - TILE_DYE_FIRST) /* the ore after is drawn as the ores are */

_Static_assert(TILE_DYE_END <= 13 * BLOCKTEX_PER_ROW + 14, "dye-: the tiles must end before the sun's lower half");

/* Row 0 at the top; '.' is clear. Dye: o outline, L lit, d powder, s its
 * shade (all grey, for the tint). Ink sac: o outline, b sac, H its shine,
 * i spilt ink. Cocoa: o the pod's edge, O its body, r a ridge, s the stem;
 * the pod fills x 4..11, y 3..11, the part its box shows (mesh_cocoa()).
 * Lapis: o outline, L lit, b stone, d shade. Lily: w a bell, W its lit
 * side, s a stem, l a leaf. */
static const char k_art[ART][16][17] = {
    { /* TILE_DYE: a heap of powder */
      "................",
      "................",
      "................",
      "................",
      "................",
      ".......oo.......",
      ".....ooLLoo.....",
      "....oLLLddoo....",
      "...oLLddddddo...",
      "...oLddddddso...",
      "..oddddddddsso..",
      "..odddddddssso..",
      ".oddddddsssssso.",
      ".osssssssssssso.",
      "..oooooooooooo..",
      "................",
    },
    { /* TILE_INK_SAC: a dark sac, ink spilling from its neck */
      "................",
      "................",
      ".......oo.......",
      "......obbo......",
      "......obbo......",
      ".....obbbbo.....",
      "....obHbbbbo....",
      "...obHbbbbbbo...",
      "...obbbbbbbbo...",
      "...obbbbbbbbo...",
      "...obbbbbbbbo...",
      "....obbbbbbo....",
      ".....oobboo.....",
      ".......oo.i.....",
      "..........ii....",
      "...........i....",
    },
    { /* TILE_COCOA: a ripe pod on its stem */
      "................",
      ".......ss.......",
      "........s.......",
      "....oooooooo....",
      "....oOrOOrOo....",
      "....oOrOOrOo....",
      "....orOrrOro....",
      "....oOrOOrOo....",
      "....oOrOOrOo....",
      "....orOrrOro....",
      "....oOrOOrOo....",
      "....oooooooo....",
      "................",
      "................",
      "................",
      "................",
    },
    { /* TILE_LAPIS: a blue chunk */
      "................",
      "................",
      "................",
      "......oooo......",
      ".....oLLbbo.....",
      "....oLLbbbbo....",
      "...oLbbbbbbbo...",
      "...oLbbbbbbdo...",
      "...obbbbbbbdo...",
      "...obbbbbbddo...",
      "....obbbbbddo...",
      ".....obbdddo....",
      "......oooo......",
      "................",
      "................",
      "................",
    },
    { /* TILE_LILY_OF_THE_VALLEY: white bells on arched stems, broad leaves */
      "................",
      "................",
      "....w...........",
      "...wWs.....w....",
      "....s.w...wWs...",
      ".....sWw...s.w..",
      ".....s.....sWw..",
      "..l..s..l..s....",
      "..ll.s.ll..s.l..",
      "...llsll...sll..",
      "...lls.l..lsl...",
      "....lsl...lsl...",
      "....lls..lls....",
      ".....ls..ls.....",
      ".....ls..ls.....",
      ".....ls..ls.....",
    },
};

/* Stone, as blocktex.c draws it (the same hashes as blocktex_ores.c's, so
 * the ore's stone is stone's own). */
static uint32_t stone(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 3);
    uint32_t patch = hash3((uint32_t)(x / 4), (uint32_t)(y / 3), 4);
    int v = 124 + wobble(h, 12);

    if (patch % 4 == 0)
        v -= 22;
    return rgb(v, v, v + 2);
}

/* Lapis ore: stone with six small blue clumps, lit on their upper left. */
static uint32_t lapis_ore(int x, int y)
{
    int k, d = wobble(hash3((uint32_t)x, (uint32_t)y, 83), 10);

    for (k = 0; k < 6; k++) {
        uint32_t h = hash3((uint32_t)k, 81, 61);
        int dx = x - (2 + (int)(h % 12)), dy = y - (2 + (int)((h >> 8) % 12));

        if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 && (dx == 0 || dy == 0 || (h >> 16) % 3 == 0))
            return dx + dy < 0 ? rgb(70 + d, 112 + d, 220 + d) : rgb(30 + d, 58 + d, 160 + d);
    }
    return stone(x, y);
}

/* The stone every ore tile is drawn on (the emerald ore's, blocktex_vill.c). */
uint32_t blocktex_ore_stone(int x, int y)
{
    return stone(x, y);
}

uint32_t blocktex_dye_texel(int tile, int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, (uint32_t)tile * 31u + 0x29u), 8);

    if (tile < TILE_DYE_FIRST || tile >= TILE_DYE_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (tile == TILE_LAPIS_ORE)
        return lapis_ore(x, y);
    switch (k_art[tile - TILE_DYE_FIRST][y][x]) {
    case 'o':
        return tile == TILE_DYE     ? rgb(118, 118, 118)
               : tile == TILE_COCOA ? rgb(100, 54, 24)
               : tile == TILE_LAPIS ? rgb(20, 36, 110)
                                    : rgb(20, 20, 26);
    case 'L': return tile == TILE_DYE ? rgb(255, 255, 255) : rgb(110 + d, 150 + d, 240);
    case 'd': return tile == TILE_DYE ? rgb(214 + d, 214 + d, 214 + d) : rgb(26 + d, 56 + d, 140 + d);
    case 's': return tile == TILE_DYE ? rgb(168 + d, 168 + d, 168 + d) : tile == TILE_COCOA ? rgb(96, 120, 48)
                                                                                           : rgb(80 + d, 130 + d, 50);
    case 'b': return tile == TILE_LAPIS ? rgb(38 + d, 82 + d, 190 + d) : rgb(52 + d, 48 + d, 62 + d);
    case 'H': return rgb(96, 92, 110);
    case 'i': return rgb(30, 30, 40);
    case 'O': return rgb(176 + d, 104 + d, 44 + d / 2);
    case 'r': return rgb(132 + d, 72 + d / 2, 30);
    case 'w': return rgb(236 + d / 2, 238 + d / 2, 228);
    case 'W': return rgb(255, 255, 250);
    case 'l': return rgb(60 + d, 140 + d, 56 + d / 2);
    default:  return CLEAR;
    }
}
