#include "blk.h"

#include <string.h>

#include "blocktex.h"
#include "sfx.h"
#include "tool.h"

/* What each block of the blk- group is like (blk.h). Break times are
 * Minecraft's hardness times 1.5 seconds by hand, as mine.c's. */
typedef struct {
    short side, top, bottom; /* TILE_*: the four sides, the top, the bottom */
    float mine;              /* seconds by hand */
    signed char tool;        /* TOOL_* */
    signed char needs;       /* drops only to that tool */
    signed char sfx;         /* SFX_STONE, SFX_WOOD or SFX_SOFT */
    unsigned char rgb[3];    /* on the map */
} BlkLook;

#define K(b) [(b) - BLOCK_BLK_FIRST]
#define ALL(t) t, t, t
#define PLANKS(t, r, g, b) { ALL(t), 3.0f, TOOL_AXE, 0, SFX_WOOD, { r, g, b } }
#define SAPLING(t, r, g, b) { ALL(t), 0.0f, TOOL_NONE, 0, SFX_SOFT, { r, g, b } }
#define WOOL(i, r, g, b) { ALL(TILE_WOOL_WHITE + (i)), 1.2f, TOOL_NONE, 0, SFX_SOFT, { r, g, b } }
#define ROCK(t, s, r, g, b) { ALL(t), s, TOOL_PICKAXE, 1, SFX_STONE, { r, g, b } }

static const BlkLook k_look[BLOCK_BLK_LAST - BLOCK_BLK_FIRST + 1] = {
    K(BLOCK_BIRCH_PLANKS) = PLANKS(TILE_BIRCH_PLANKS, 196, 178, 123),
    K(BLOCK_SPRUCE_PLANKS) = PLANKS(TILE_SPRUCE_PLANKS, 114, 84, 52),
    K(BLOCK_DARK_OAK_PLANKS) = PLANKS(TILE_DARK_OAK_PLANKS, 66, 43, 20),
    K(BLOCK_JUNGLE_PLANKS) = PLANKS(TILE_JUNGLE_PLANKS, 160, 115, 80),
    K(BLOCK_ACACIA_PLANKS) = PLANKS(TILE_ACACIA_PLANKS, 168, 90, 50),
    K(BLOCK_OAK_SAPLING) = SAPLING(TILE_OAK_SAPLING, 70, 130, 40),
    K(BLOCK_BIRCH_SAPLING) = SAPLING(TILE_BIRCH_SAPLING, 110, 150, 70),
    K(BLOCK_SPRUCE_SAPLING) = SAPLING(TILE_SPRUCE_SAPLING, 50, 90, 50),
    K(BLOCK_DARK_OAK_SAPLING) = SAPLING(TILE_DARK_OAK_SAPLING, 40, 100, 30),
    K(BLOCK_JUNGLE_SAPLING) = SAPLING(TILE_JUNGLE_SAPLING, 50, 140, 30),
    K(BLOCK_ACACIA_SAPLING) = SAPLING(TILE_ACACIA_SAPLING, 110, 140, 40),
    K(BLOCK_BOOKSHELF) = { TILE_BOOKSHELF, TILE_PLANKS, TILE_PLANKS, 2.25f, TOOL_AXE, 0, SFX_WOOD, { 120, 85, 50 } },
    K(BLOCK_WOOL_WHITE) = WOOL(0, 234, 236, 236),
    K(BLOCK_WOOL_ORANGE) = WOOL(1, 240, 118, 19),
    K(BLOCK_WOOL_MAGENTA) = WOOL(2, 189, 68, 179),
    K(BLOCK_WOOL_LIGHT_BLUE) = WOOL(3, 58, 175, 217),
    K(BLOCK_WOOL_YELLOW) = WOOL(4, 248, 197, 39),
    K(BLOCK_WOOL_LIME) = WOOL(5, 112, 185, 25),
    K(BLOCK_WOOL_PINK) = WOOL(6, 237, 141, 172),
    K(BLOCK_WOOL_GRAY) = WOOL(7, 62, 68, 71),
    K(BLOCK_WOOL_LIGHT_GRAY) = WOOL(8, 142, 142, 134),
    K(BLOCK_WOOL_CYAN) = WOOL(9, 21, 137, 145),
    K(BLOCK_WOOL_PURPLE) = WOOL(10, 121, 42, 172),
    K(BLOCK_WOOL_BLUE) = WOOL(11, 53, 57, 157),
    K(BLOCK_WOOL_BROWN) = WOOL(12, 114, 71, 40),
    K(BLOCK_WOOL_GREEN) = WOOL(13, 84, 109, 27),
    K(BLOCK_WOOL_RED) = WOOL(14, 160, 39, 34),
    K(BLOCK_WOOL_BLACK) = WOOL(15, 20, 21, 25),
    K(BLOCK_BRICKS) = ROCK(TILE_BRICKS, 3.0f, 150, 70, 55),
    K(BLOCK_STONE_BRICKS) = ROCK(TILE_STONE_BRICKS, 2.25f, 120, 120, 120),
    K(BLOCK_MOSSY_STONE_BRICKS) = ROCK(TILE_MOSSY_STONE_BRICKS, 2.25f, 105, 120, 90),
    K(BLOCK_CRACKED_STONE_BRICKS) = ROCK(TILE_CRACKED_STONE_BRICKS, 2.25f, 112, 112, 112),
    K(BLOCK_SMOOTH_STONE) = ROCK(TILE_SMOOTH_STONE, 3.0f, 160, 160, 160),
    K(BLOCK_CUT_SANDSTONE) = { TILE_CUT_SANDSTONE, TILE_SANDSTONE_TOP, TILE_SANDSTONE_TOP, 1.2f, TOOL_PICKAXE, 1, SFX_STONE, { 214, 198, 148 } },
    K(BLOCK_CHISELED_SANDSTONE) = { TILE_CHISELED_SANDSTONE, TILE_SANDSTONE_TOP, TILE_SANDSTONE_TOP, 1.2f, TOOL_PICKAXE, 1, SFX_STONE, { 206, 188, 136 } },
    K(BLOCK_HAY_BALE) = { TILE_HAY_SIDE, TILE_HAY_TOP, TILE_HAY_TOP, 0.75f, TOOL_NONE, /* no block wants a hoe (test_farm.c) */ 0, SFX_SOFT, { 200, 170, 40 } },
    K(BLOCK_PUMPKIN) = { TILE_PUMPKIN_SIDE, TILE_PUMPKIN_TOP, TILE_PUMPKIN_TOP, 1.5f, TOOL_AXE, 0, SFX_WOOD, { 210, 120, 25 } },
    K(BLOCK_CARVED_PUMPKIN) = { TILE_PUMPKIN_FACE, TILE_PUMPKIN_TOP, TILE_PUMPKIN_TOP, 1.5f, TOOL_AXE, 0, SFX_WOOD, { 200, 112, 22 } },
    K(BLOCK_MELON) = { TILE_MELON_SIDE, TILE_MELON_TOP, TILE_MELON_TOP, 1.5f, TOOL_AXE, 0, SFX_WOOD, { 110, 150, 40 } },
    K(BLOCK_CLAY) = { ALL(TILE_CLAY), 0.9f, TOOL_SHOVEL, 0, SFX_SOFT, { 160, 166, 178 } },
    K(BLOCK_PACKED_ICE) = { ALL(TILE_PACKED_ICE), 0.75f, TOOL_PICKAXE, 0, SFX_STONE, { 140, 180, 230 } },
    K(BLOCK_OBSIDIAN) = ROCK(TILE_OBSIDIAN, 75.0f, 20, 16, 32),
    K(BLOCK_JACK_O_LANTERN) = { TILE_JACK_FACE, TILE_PUMPKIN_TOP, TILE_PUMPKIN_TOP, 1.5f, TOOL_AXE, 0, SFX_WOOD, { 220, 140, 30 } },
    K(BLOCK_LANTERN) = ROCK(TILE_LANTERN, 5.25f, 70, 70, 80),
};

#undef K
#undef ALL
#undef PLANKS
#undef SAPLING
#undef WOOL
#undef ROCK

static const BlkLook *look(int block)
{
    return &k_look[block - BLOCK_BLK_FIRST];
}

int blk_planks_of(int log)
{
    if (log == BLOCK_LOG)
        return BLOCK_PLANKS;
    if (log >= BLOCK_BIRCH_LOG && log <= BLOCK_ACACIA_LOG)
        return BLOCK_BIRCH_PLANKS + (log - BLOCK_BIRCH_LOG);
    return BLOCK_AIR;
}

int blk_sapling_of(int leaves)
{
    if (leaves >= BLOCK_OAK_LEAVES && leaves <= BLOCK_ACACIA_LEAVES)
        return BLOCK_OAK_SAPLING + (leaves - BLOCK_OAK_LEAVES);
    return BLOCK_AIR;
}

int blk_face_tile(int block, int face)
{
    if (!blk_is(block) || face < 0 || face >= FACE_COUNT)
        return -1;
    if (face == FACE_POS_Y)
        return look(block)->top;
    return face == FACE_NEG_Y ? look(block)->bottom : look(block)->side;
}

bool blk_solid(int block)
{
    return blk_is(block) && !block_is_sapling(block) && block != BLOCK_LANTERN;
}

float blk_mine_time(int block)
{
    return blk_is(block) ? look(block)->mine : -1.0f;
}

int blk_tool(int block)
{
    return blk_is(block) ? look(block)->tool : TOOL_NONE;
}

bool blk_tool_needed(int block)
{
    return blk_is(block) && look(block)->needs;
}

int blk_sfx(int block)
{
    return blk_is(block) ? look(block)->sfx : SFX_SOFT;
}

void blk_map_rgb(int block, int rgb[3])
{
    int i;

    for (i = 0; i < 3; i++)
        rgb[i] = blk_is(block) ? look(block)->rgb[i] : 150;
}

const uint8_t *blk_find_light(const uint8_t *p, const uint8_t *end)
{
    /* Seven memchr()s (circ-: lit lamps; und-: the rift the sixth), each only up to the one before's find: on the PC
     * build 3x faster than one word-at-a-time scan for all of them (blk-,
     * measured 11-30 with three; the cav- group's lava is the fourth). */
    const uint8_t *t = memchr(p, BLOCK_TORCH, (size_t)(end - p)), *v, *j, *l, *m, *r, *g;

    if (t != NULL)
        end = t;
    v = memchr(p, BLOCK_LAVA, (size_t)(end - p));
    if (v != NULL)
        end = v;
    j = memchr(p, BLOCK_JACK_O_LANTERN, (size_t)(end - p));
    if (j != NULL)
        end = j;
    l = memchr(p, BLOCK_LANTERN, (size_t)(end - p));
    if (l != NULL)
        end = l;
    m = memchr(p, BLOCK_LAMP_LIT, (size_t)(end - p)); /* circ- */
    if (m != NULL)
        end = m;
    r = memchr(p, BLOCK_RIFT, (size_t)(end - p)); /* und-: a rift */
    if (r != NULL)
        end = r;
    g = memchr(p, BLOCK_GLOW_CRYSTAL, (size_t)(end - p)); /* BLK-24 */
    return g != NULL ? g : r != NULL ? r : m != NULL ? m : l != NULL ? l : j != NULL ? j : v != NULL ? v : t;
}

static const uint8_t k_lights[BLK_LIGHT_KINDS] = { BLOCK_TORCH, BLOCK_LAVA, BLOCK_JACK_O_LANTERN, BLOCK_LANTERN,
                                                   BLOCK_LAMP_LIT, BLOCK_RIFT, BLOCK_GLOW_CRYSTAL }; /* circ-, und-, BLK-24 */

/* Kind k's first find from p, or s->end. */
static const uint8_t *light_from(const BlkLightScan *s, int k, const uint8_t *p)
{
    const uint8_t *f = p < s->end ? memchr(p, k_lights[k], (size_t)(s->end - p)) : NULL;

    return f != NULL ? f : s->end;
}

void blk_light_scan_start(BlkLightScan *s, const uint8_t *p, const uint8_t *end)
{
    int k;

    s->end = end;
    for (k = 0; k < BLK_LIGHT_KINDS; k++)
        s->next[k] = light_from(s, k, p);
}

const uint8_t *blk_light_scan_next(BlkLightScan *s)
{
    const uint8_t *f;
    int k, first = 0;

    for (k = 1; k < BLK_LIGHT_KINDS; k++)
        if (s->next[k] < s->next[first])
            first = k;
    f = s->next[first];
    if (f == s->end)
        return NULL;
    s->next[first] = light_from(s, first, f + 1);
    return f;
}
