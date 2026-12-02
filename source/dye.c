#include "dye.h"

#include "block.h"
#include "blocktex.h"
#include "circ.h"
#include "item.h"

/* Minecraft Java's dye colours, in the wool's order. */
static const uint32_t k_rgb[DYE_COUNT] = {
    0xF9FFFE, /* white */
    0xF9801D, /* orange */
    0xC74EBD, /* magenta */
    0x3AB3DA, /* light blue */
    0xFED83D, /* yellow */
    0x80C71F, /* lime */
    0xF38BAA, /* pink */
    0x474F52, /* gray */
    0x9D9D97, /* light gray */
    0x169C9C, /* cyan */
    0x8932B8, /* purple */
    0x3C44AA, /* blue */
    0x835432, /* brown */
    0x5E7C16, /* green */
    0xB02E26, /* red */
    0x1D1D21, /* black */
};

_Static_assert(ITEM_DYE_END - ITEM_DYE_WHITE == DYE_COUNT && BLOCK_WOOL_BLACK - BLOCK_WOOL_WHITE + 1 == DYE_COUNT,
               "a dye for every colour of wool");

bool dye_is(int id)
{
    return id >= ITEM_DYE_WHITE && id < ITEM_DYE_END;
}

int dye_wool(int id)
{
    return dye_is(id) ? BLOCK_WOOL_WHITE + (id - ITEM_DYE_WHITE) : BLOCK_AIR;
}

uint32_t dye_rgb(int id)
{
    return dye_is(id) ? k_rgb[id - ITEM_DYE_WHITE] : 0xFFFFFFu;
}

void dye_tint(int id, float rgb[3])
{
    uint32_t c = dye_rgb(id);

    rgb[0] = (float)((c >> 16) & 0xFF) / 255.0f;
    rgb[1] = (float)((c >> 8) & 0xFF) / 255.0f;
    rgb[2] = (float)(c & 0xFF) / 255.0f;
}

int dye_item_tile(int id)
{
    if (dye_is(id))
        return TILE_DYE;
    switch (id) {
    case ITEM_INK_SAC:      return TILE_INK_SAC;
    case ITEM_COCOA_BEANS:  return TILE_COCOA;
    case ITEM_LAPIS_LAZULI: return TILE_LAPIS;
    default:                return -1;
    }
}

int dye_drop_count(uint32_t seed, int x, int y, int z, int block)
{
    uint32_t h;

    if (block_is_cocoa(block)) /* cocoa-: only a ripe pod gives several */
        return block_cocoa_stage(block) == COCOA_RIPE ? DYE_COCOA_BEANS : 1;
    if (block == BLOCK_RED_ORE) /* circ- */
        return circ_ore_drops(seed, x, y, z);
    if (block != BLOCK_LAPIS_ORE)
        return 1;
    h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
        (uint32_t)z * 0x27D4EB2Fu ^ 0x1A915u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    return DYE_LAPIS_MIN + (int)(h % (DYE_LAPIS_MAX - DYE_LAPIS_MIN + 1));
}
