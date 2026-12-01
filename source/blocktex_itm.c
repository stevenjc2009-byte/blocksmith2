#include "blocktex_internal.h"

/* itm- group: sugar cane, the cobweb, leather, paper, the book and the
 * iron nugget (TILE_ITM_FIRST .. TILE_ITM_END - 1), drawn in code as the
 * other tiles, my own pixel art. Cut out: every texel is solid or clear. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */
#define ART (TILE_IRON_NUGGET + 1 - TILE_ITM_FIRST) /* swd-: the swords after are drawn as tools */

/* Row 0 at the top; '.' is clear. Cane: g stalk, G its lit side, j a
 * joint, l a leaf. Cobweb: w thread, W a knot. Leather: o outline, b
 * hide, B its light patches. Paper: o edge, p sheet, s a line of writing.
 * Book: o outline, c cover, C its light edge, p pages, s the spine's
 * band. Nugget: o outline, n iron, N its shine. */
static const char k_art[ART][16][17] = {
    { /* TILE_SUGAR_CANE: three jointed stalks with leaves */
      "..gG......gG....",
      "..gG..l...gG....",
      "..jj.l....jj..l.",
      "..gG....gG.gGll.",
      ".lgG....gG.gG...",
      "l.gG....jj.gG...",
      "..gG....gG.jj...",
      "..jj...lgG.gG...",
      "..gG..l.gG.gG...",
      "..gGl...gG.gG.l.",
      "..gG....jj.gGl..",
      ".ljj....gG.jj...",
      "l.gG....gG.gG...",
      "..gG...lgG.gG...",
      "..gG..l.jj.gG...",
      "..jj....gG.jj...",
    },
    { /* TILE_COBWEB: threads out from the middle, rings across them */
      "w......w......w.",
      ".w.....w.....w..",
      "..w..wwwww..w...",
      "...ww..w..ww....",
      "...wwwwwwwww....",
      "..w..w.w.w..w...",
      ".w...w.w.w...w..",
      "wwwwwwwWwwwwwwww",
      ".w...w.w.w...w..",
      "..w..w.w.w..w...",
      "...wwwwwwwww....",
      "...ww..w..ww....",
      "..w..wwwww..w...",
      ".w.....w.....w..",
      "w......w......w.",
      "................",
    },
    { /* TILE_LEATHER: a hide, stretched */
      "................",
      "................",
      "...oo......oo...",
      "..obboooooobbo..",
      "..obbbbbbbbbbo..",
      "...obBbbbbBbo...",
      "...obbbbbbbbo...",
      "...obbBbbbbbo...",
      "...obbbbbBbbo...",
      "...obbbbbbbbo...",
      "...obBbbbbbbo...",
      "..obbbbbbbBbbo..",
      "..obbooooobbbo..",
      "...oo.....ooo...",
      "................",
      "................",
    },
    { /* TILE_PAPER: a sheet with lines of writing */
      "................",
      "................",
      "...oooooooooo...",
      "...oppppppppo...",
      "...opsssssppo...",
      "...oppppppppo...",
      "...opssssssso...",
      "...oppppppppo...",
      "...opsssssppo...",
      "...oppppppppo...",
      "...opssssssso...",
      "...oppppppppo...",
      "...opsssppppo...",
      "...oppppppppo...",
      "...oooooooooo...",
      "................",
    },
    { /* TILE_BOOK: a brown cover, its pages showing along the edge */
      "................",
      "................",
      "..oooooooooooo..",
      "..oCccccccccco..",
      "..oCccccccccco..",
      "..osssssssssso..",
      "..oCccccccccco..",
      "..oCccccccccco..",
      "..oCccccccccco..",
      "..osssssssssso..",
      "..oCccccccccco..",
      "..oCccccccccco..",
      "..oppppppppppo..",
      "..oooooooooooo..",
      "................",
      "................",
    },
    { /* TILE_IRON_NUGGET: a small lump */
      "................",
      "................",
      "................",
      "................",
      "................",
      "......ooo.......",
      ".....oNnno......",
      "....oNnnnnoo....",
      "....onnnnnnno...",
      "....onnnnnnno...",
      ".....onnnnno....",
      "......ooooo.....",
      "................",
      "................",
      "................",
      "................",
    },
};

uint32_t blocktex_itm_texel(int tile, int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, (uint32_t)tile * 31u + 0x17u);
    int d = wobble(h, 8);

    if (tile < TILE_ITM_FIRST || tile >= TILE_ITM_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (tile == TILE_WOOD_SWORD || tile == TILE_STONE_SWORD) /* swd- */
        return blocktex_item_texel(tile, x, y);
    switch (k_art[tile - TILE_ITM_FIRST][y][x]) {
    case 'g': return rgb(112 + d, 168 + d, 64 + d / 2);
    case 'G': return rgb(150 + d, 206 + d, 96 + d / 2);
    case 'j': return rgb(176 + d, 214 + d, 120);
    case 'l': return rgb(88 + d, 146 + d, 52);
    case 'w': return rgb(226 + d / 2, 226 + d / 2, 232);
    case 'W': return rgb(250, 250, 252);
    case 'o': return tile == TILE_PAPER ? rgb(170, 160, 140) : tile == TILE_IRON_NUGGET ? rgb(70, 70, 78)
                                                                                        : rgb(60, 34, 18);
    case 'b': return rgb(150 + d, 84 + d / 2, 44);
    case 'B': return rgb(178 + d, 106 + d / 2, 58);
    case 'p': return rgb(240 + d / 2, 236 + d / 2, 222);
    case 's': return tile == TILE_BOOK ? rgb(196, 160, 60) : rgb(120, 120, 130);
    case 'c': return rgb(128 + d, 62 + d / 2, 30);
    case 'C': return rgb(164 + d, 88 + d / 2, 44);
    case 'n': return rgb(184 + d, 184 + d, 192 + d);
    case 'N': return rgb(240, 240, 246);
    default:  return CLEAR;
    }
}
