#include <stdbool.h>

#include "blocktex_internal.h"

/* The items' icons from row 5-06 on (item.h), drawn in code like the
 * tiles: never on a block, see-through round them (alpha 0) like the apple
 * and the plants. Kept apart from blocktex.c and blocktex_trees.c only for
 * their length. Charcoal (row 5-09) too. */

#define CLEAR 0x00000000u /* a cut-out texel: alpha 0 */

/* A stick: a thin brown rod from the bottom left to the top right, lit on
 * its upper side, its grain a little uneven. */
static uint32_t stick(int x, int y)
{
    int across = x + y - 15; /* -1: the lit side, 0: the middle, 1: the shade */
    int along = x - y;       /* -9 at the bottom-left end, 9 at the top-right */
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 91), 6);

    if (across < -1 || across > 1 || along < -9 || along > 9)
        return CLEAR;
    if (across < 0)
        return rgb(150 + d, 116 + d, 62 + d / 2);
    if (across == 0)
        return rgb(112 + d, 84 + d, 44 + d / 2);
    return rgb(76 + d, 56 + d, 26 + d / 2);
}

/* The tools (row 5-08): which part of a tool's picture texel (x, y) is. */
enum { PART_NONE, PART_HANDLE, PART_HEAD };
enum { PICKAXE, AXE, SHOVEL, HOE, SWORD };

static int part(int kind, int x, int y)
{
    /* u runs up the handle to the top right, v across it to the bottom
     * right, both in texels from the tile's middle. */
    float px = (float)x + 0.5f, py = (float)y + 0.5f;
    float u = (px - py) * 0.7071f, v = (px + py - 16.0f) * 0.7071f;
    float av = v < 0.0f ? -v : v, d;
    int across = x + y - 15, along = x - y, top;

    if (x < 0 || y < 0 || x >= BLOCKTEX_TILE || y >= BLOCKTEX_TILE)
        return PART_NONE;
    switch (kind) {
    case PICKAXE: /* a curved head across the handle's top, its points bent back */
        d = u - (4.4f - 0.085f * v * v);
        if (av <= 7.2f && d >= -(1.0f - 0.05f * av) && d <= 1.0f - 0.05f * av)
            return PART_HEAD;
        top = 6;
        break;
    case AXE: /* a blade flaring out on the upper-left side, a stub on the other */
        if (v <= -0.4f && v >= -5.2f && u >= 2.6f + 0.35f * v && u <= 5.4f - 0.2f * v)
            return PART_HEAD;
        if (v >= 0.6f && v <= 1.8f && u >= 3.2f && u <= 4.8f)
            return PART_HEAD;
        top = 8;
        break;
    case SWORD: /* swd-: a short grip, a cross guard, a long blade to a point */
        if (along >= -5 && along <= -4 && across >= -3 && across <= 3)
            return PART_HANDLE; /* the guard, wood as the grip */
        if (along >= -3 && along <= 10 && across >= -1 && across <= 1)
            return PART_HEAD;
        if (along == 11 && across == 0)
            return PART_HEAD;
        top = -6;
        break;
    case HOE: /* row 6-03: a flat blade at the handle's end, out to the upper left only */
        if (u >= 4.0f && u <= 5.5f && v >= -4.8f && v <= 0.6f)
            return PART_HEAD;
        top = 6;
        break;
    default: /* a rounded blade on the handle's end */
        d = (u - 4.7f) / 2.5f;
        if (d * d + (v / 2.1f) * (v / 2.1f) <= 1.0f)
            return PART_HEAD;
        top = 4;
        break;
    }
    return across >= 0 && across <= 1 && along >= -10 && along <= top ? PART_HANDLE : PART_NONE;
}

static uint32_t tool(int kind, int stone, int x, int y) /* stone: 0 wood, 1 stone, 2 iron (cav- group), 3 gold, 4 diamond (row 9-08) */
{
    int p = part(kind, x, y);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, stone ? 93 : 92), 6);
    int lit = (int)((15.0f - (float)(x + y)) * 2.0f); /* the light from the top left */

    if (p == PART_NONE) {
        if (part(kind, x - 1, y) || part(kind, x + 1, y) || part(kind, x, y - 1) ||
            part(kind, x, y + 1))
            return rgb(38, 30, 22); /* the outline */
        return CLEAR;
    }
    if (p == PART_HANDLE)
        return x + y == 15 ? rgb(150 + d, 116 + d, 62 + d / 2) : rgb(104 + d, 78 + d, 40 + d / 2);
    if (stone == 2) { /* cav- group: iron, pale and bright */
        int g = 176 + lit + d;

        return rgb(g, g, g + 6);
    }
    if (stone == 3) { /* row 9-08: gold, a warm yellow */
        int g = 200 + lit + d;

        return rgb(g > 255 ? 255 : g, g - 44 > 255 ? 255 : g - 44, 40 + (lit + d) / 3);
    }
    if (stone == 4) { /* diamond, a pale cyan */
        int g = 190 + lit + d;

        return rgb(70 + (lit + d) / 2, g > 255 ? 255 : g, g + 16 > 255 ? 255 : g + 16);
    }
    if (stone) {
        int g = 136 + lit + d - ((hash3((uint32_t)x, (uint32_t)y, 94) >> 9) % 5 == 0 ? 22 : 0);

        return rgb(g, g, g + 3);
    }
    return rgb(178 + lit + d, 140 + lit + d, 86 + (lit + d) * 6 / 10);
}

/* Charcoal (row 5-09): a dark lump, rounded but uneven at its edge, its
 * upper left catching the light, a few glints, outlined like the tools. */
static bool lump(int x, int y)
{
    float dx = ((float)x + 0.5f - 8.0f) / 6.2f, dy = ((float)y + 0.5f - 8.5f) / 5.0f;
    float edge = 1.0f - (float)((hash3((uint32_t)x, (uint32_t)y, 95) >> 8) % 3) * 0.08f;

    return x >= 0 && y >= 0 && x < BLOCKTEX_TILE && y < BLOCKTEX_TILE && dx * dx + dy * dy <= edge;
}

static uint32_t charcoal(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 96), 6);
    int lit = (int)((16.0f - (float)(x + y)) * 1.5f);

    if (!lump(x, y))
        return lump(x - 1, y) || lump(x + 1, y) || lump(x, y - 1) || lump(x, y + 1) ? rgb(14, 12, 12)
                                                                                       : CLEAR;
    if ((hash3((uint32_t)x, (uint32_t)y, 97) >> 10) % 9 == 0)
        return rgb(96 + d, 90 + d, 86 + d); /* a glint */
    return rgb(44 + lit + d, 38 + lit + d, 34 + lit + d);
}

/* ITM-13: the axes (0), shovels (1) and hoes (2) in iron (metal 2), gold (3) and diamond (4), as the tools above. */
uint32_t blocktex_tool_texel(int kind, int metal, int x, int y)
{
    return tool(kind == 0 ? AXE : kind == 1 ? SHOVEL : HOE, metal, x, y);
}

uint32_t blocktex_item_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_STICK:         return stick(x, y);
    case TILE_WOOD_PICKAXE:  return tool(PICKAXE, false, x, y);
    case TILE_WOOD_AXE:      return tool(AXE, false, x, y);
    case TILE_WOOD_SHOVEL:   return tool(SHOVEL, false, x, y);
    case TILE_STONE_PICKAXE: return tool(PICKAXE, true, x, y);
    case TILE_STONE_AXE:     return tool(AXE, true, x, y);
    case TILE_STONE_SHOVEL:  return tool(SHOVEL, true, x, y);
    case TILE_CHARCOAL:      return charcoal(x, y);
    case TILE_WOOD_HOE:      return tool(HOE, false, x, y); /* row 6-03 */
    case TILE_STONE_HOE:     return tool(HOE, true, x, y);
    case TILE_IRON_PICKAXE:  return tool(PICKAXE, 2, x, y); /* cav- group */
    case TILE_WOOD_SWORD:    return tool(SWORD, false, x, y); /* swd- */
    case TILE_STONE_SWORD:   return tool(SWORD, true, x, y);
    case TILE_IRON_SWORD:    return tool(SWORD, 2, x, y); /* row 9-08 */
    case TILE_GOLD_SWORD:    return tool(SWORD, 3, x, y);
    case TILE_DIAMOND_SWORD: return tool(SWORD, 4, x, y);
    default:                 return rgb(255, 0, 255);
    }
}
