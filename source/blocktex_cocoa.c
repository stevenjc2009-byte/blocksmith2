#include "blocktex_internal.h"

/* cocoa-: the small and the medium cocoa pod (TILE_COCOA_SMALL,
 * TILE_COCOA_MID, spare tiles), drawn in code as the ripe one is
 * (blocktex_dye.c), my own pixel art. The pod fills the part of the tile its
 * box shows (mesh_cocoa()): the small one x 6..9, y 3..7, the medium one
 * x 5..10, y 3..9. o its edge, G/Y its body, g/r a ridge, s the stem. Every
 * texel is solid or clear. */

static const char k_small[16][17] = {
    "................",
    "................",
    ".......s........",
    "......oooo......",
    "......oGgo......",
    "......oGgo......",
    "......ogGo......",
    "......oooo......",
    "................", "................", "................", "................",
    "................", "................", "................", "................",
};

static const char k_mid[16][17] = {
    "................",
    "................",
    "......ss........",
    ".....oooooo.....",
    ".....oYrYYo.....",
    ".....oYrYYo.....",
    ".....orYrro.....",
    ".....oYrYYo.....",
    ".....oYrYYo.....",
    ".....oooooo.....",
    "................", "................", "................", "................",
    "................", "................",
};

uint32_t blocktex_cocoa_texel(int tile, int x, int y)
{
    int small = tile == TILE_COCOA_SMALL;

    if ((!small && tile != TILE_COCOA_MID) || x < 0 || x > 15 || y < 0 || y > 15)
        return 0x00000000u;
    switch ((small ? k_small : k_mid)[y][x]) {
    case 'o': return small ? rgb(50, 84, 28) : rgb(112, 84, 30);
    case 'G': return rgb(104, 160, 58);
    case 'g': return rgb(78, 128, 42);
    case 'Y': return rgb(196, 160, 58);
    case 'r': return rgb(150, 110, 40);
    case 's': return rgb(96, 120, 48);
    default:  return 0x00000000u;
    }
}
