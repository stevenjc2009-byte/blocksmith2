#include "more_blk.h"

#include "blocktex.h"
#include "sfx.h"
#include "tool.h"

/* What each of the v0.4.0 blocks is like (more_blk.h). Break times are
 * Minecraft's hardness times 1.5 seconds by hand, as blk.c's. */
typedef struct {
    short side, top, bottom; /* TILE_*: the four sides, the top, the bottom */
    float mine;              /* seconds by hand */
    signed char tool;        /* TOOL_* */
    signed char needs;       /* drops only to that tool, this tier of it (tool.h) or better; 0: to anything */
    signed char sfx;         /* SFX_STONE, SFX_WOOD or SFX_SOFT */
    unsigned char rgb[3];    /* on the map */
    unsigned char flags;     /* MORF_* */
} MoreLook;

enum { MORF_CLEAR = 1, MORF_SOFT = 2 }; /* see-through: not opaque; not solid: a plant (block_is_plant()) or the like */

#define K(b) [(b) - BLOCK_POLISHED_STONE]
#define ALL(t) t, t, t
#define TIER(t, s, tier, r, g, b) { ALL(t), s, TOOL_PICKAXE, tier, SFX_STONE, { r, g, b } }
#define PLANT(t, r, g, b) { ALL(t), 0.0f, TOOL_NONE, 0, SFX_SOFT, { r, g, b }, MORF_SOFT } /* seen from above: its own colour */
#define ROCK(t, s, r, g, b) { ALL(t), s, TOOL_PICKAXE, 1, SFX_STONE, { r, g, b } }

static const MoreLook k_look[BLOCK_MORE_END - BLOCK_POLISHED_STONE] = {
    K(BLOCK_POLISHED_STONE) = ROCK(TILE_POLISHED_STONE, 2.25f, 140, 141, 144),
    K(BLOCK_RED_ROCK) = ROCK(TILE_RED_ROCK, 2.25f, 150, 104, 88),
    K(BLOCK_PALE_ROCK) = ROCK(TILE_PALE_ROCK, 2.25f, 190, 190, 186),
    K(BLOCK_DARK_ROCK) = ROCK(TILE_DARK_ROCK, 2.25f, 88, 90, 96),
    K(BLOCK_CHISELED_STONE) = ROCK(TILE_CHISELED_STONE, 2.25f, 122, 122, 124),
    K(BLOCK_PILLAR) = { TILE_PILLAR_SIDE, TILE_PILLAR_END, TILE_PILLAR_END, 1.2f, TOOL_PICKAXE, 1, SFX_STONE,
                        { 222, 217, 206 } },
    K(BLOCK_IRON_BLOCK) = TIER(TILE_IRON_BLOCK, 7.5f, 2, 214, 214, 212),
    K(BLOCK_GOLD_BLOCK) = TIER(TILE_GOLD_BLOCK, 4.5f, 3, 244, 208, 64),
    K(BLOCK_DIAMOND_BLOCK) = TIER(TILE_DIAMOND_BLOCK, 7.5f, 3, 104, 216, 214),
    K(BLOCK_LAPIS_BLOCK) = TIER(TILE_LAPIS_BLOCK, 4.5f, 2, 38, 70, 160),
    K(BLOCK_EMERALD_BLOCK) = TIER(TILE_EMERALD_BLOCK, 7.5f, 3, 44, 186, 92),
    K(BLOCK_COAL_BLOCK) = ROCK(TILE_COAL_BLOCK, 7.5f, 30, 30, 34),
    K(BLOCK_CANE_BUNDLE) = { TILE_CANE_BUNDLE_SIDE, TILE_CANE_BUNDLE_TOP, TILE_CANE_BUNDLE_TOP, 0.75f, TOOL_NONE, 0,
                             SFX_SOFT, { 214, 190, 112 } },
    K(BLOCK_FRAMED_GLASS) = { ALL(TILE_FRAMED_GLASS), 0.45f, TOOL_NONE, 0, SFX_STONE, { 170, 150, 104 }, MORF_CLEAR },
    K(BLOCK_BONE_BLOCK) = { TILE_BONE_BLOCK_SIDE, TILE_BONE_BLOCK_TOP, TILE_BONE_BLOCK_TOP, 3.0f, TOOL_PICKAXE, 1,
                            SFX_STONE, { 226, 220, 198 } },
    K(BLOCK_PODZOL) = { TILE_PODZOL_SIDE, TILE_PODZOL_TOP, TILE_DIRT, 0.75f, TOOL_SHOVEL, 0, SFX_SOFT,
                        { 104, 74, 44 } },
    K(BLOCK_COARSE_DIRT) = { ALL(TILE_COARSE_DIRT), 0.75f, TOOL_SHOVEL, 0, SFX_SOFT, { 122, 100, 78 } },
    K(BLOCK_MUD) = { ALL(TILE_MUD), 0.75f, TOOL_SHOVEL, 0, SFX_SOFT, { 62, 48, 44 } },
    K(BLOCK_MOSS_BLOCK) = { ALL(TILE_MOSS_BLOCK), 0.3f, TOOL_NONE, 0, SFX_SOFT, { 84, 118, 46 } },
    K(BLOCK_GLOW_CRYSTAL) = ROCK(TILE_GLOW_CRYSTAL, 2.25f, 126, 232, 214),
    K(BLOCK_TULIP) = PLANT(TILE_TULIP, 226, 104, 44),
    K(BLOCK_ALLIUM) = PLANT(TILE_ALLIUM, 170, 96, 196),
    K(BLOCK_CORNFLOWER) = PLANT(TILE_CORNFLOWER, 72, 108, 204),
    K(BLOCK_SUNFLOWER) = PLANT(TILE_SUNFLOWER, 238, 198, 40),
    K(BLOCK_TALL_GRASS) = PLANT(TILE_TALL_GRASS, 84, 150, 48),
    K(BLOCK_LARGE_FERN) = PLANT(TILE_LARGE_FERN, 60, 118, 50),
    K(BLOCK_LILY_PAD) = { ALL(TILE_LILY_PAD), 0.0f, TOOL_NONE, 0, SFX_SOFT, { 40, 112, 44 }, MORF_SOFT | MORF_CLEAR },
    K(BLOCK_VINE) = { ALL(TILE_VINE), 0.3f, TOOL_NONE, 0, SFX_SOFT, { 52, 104, 38 }, MORF_SOFT | MORF_CLEAR },
    K(BLOCK_CARROTS) = PLANT(TILE_CARROTS_0, 96, 160, 52), /* PLAY-7 */
    K(BLOCK_CARROTS + 1) = PLANT(TILE_CARROTS_0 + 1, 96, 160, 52),
    K(BLOCK_CARROTS_RIPE) = PLANT(TILE_CARROTS_0 + 2, 214, 128, 40),
    K(BLOCK_POTATOES) = PLANT(TILE_POTATOES_0, 60, 120, 40),
    K(BLOCK_POTATOES + 1) = PLANT(TILE_POTATOES_0 + 1, 60, 120, 40),
    K(BLOCK_POTATOES_RIPE) = PLANT(TILE_POTATOES_0 + 2, 190, 156, 92),
    K(BLOCK_ANVIL) = { TILE_ANVIL_SIDE, TILE_ANVIL_TOP, TILE_ANVIL_SIDE, 7.5f, TOOL_PICKAXE, 1, SFX_STONE, { 70, 70, 74 } },
    K(BLOCK_BREWING_STAND) = { TILE_BREW_SIDE, TILE_BREW_TOP, TILE_BREW_BOTTOM, 2.5f, TOOL_PICKAXE, 1, SFX_STONE, { 120, 110, 96 } }, /* PLAY-8 */
};

#undef K
#undef ALL
#undef PLANT
#undef ROCK
#undef TIER

static const MoreLook *look(int block)
{
    return &k_look[block - BLOCK_POLISHED_STONE];
}

int mor_face_tile(int block, int face)
{
    if (!mor_is(block) || face < 0 || face >= FACE_COUNT)
        return -1;
    if (face == FACE_POS_Y)
        return look(block)->top;
    return face == FACE_NEG_Y ? look(block)->bottom : look(block)->side;
}

bool mor_solid(int block)
{
    return mor_is(block) && (look(block)->flags & MORF_SOFT) == 0;
}

bool mor_clear(int block)
{
    return mor_is(block) && (look(block)->flags & MORF_CLEAR) != 0;
}

float mor_mine_time(int block)
{
    return mor_is(block) ? look(block)->mine : -1.0f;
}

int mor_tool(int block)
{
    return mor_is(block) ? look(block)->tool : TOOL_NONE;
}

int mor_tool_tier(int block)
{
    return mor_is(block) ? look(block)->needs : 0;
}

int mor_sfx(int block)
{
    return mor_is(block) ? look(block)->sfx : SFX_STONE;
}

int mor_pillar_state(int face)
{
    if (face == FACE_POS_X || face == FACE_NEG_X)
        return MOR_ALONG_X;
    return face == FACE_POS_Z || face == FACE_NEG_Z ? MOR_ALONG_Z : MOR_UPRIGHT;
}

int mor_pillar_tile(int state, int face)
{
    return mor_pillar_state(face) == state ? TILE_PILLAR_END : TILE_PILLAR_SIDE;
}

bool mor_pillar_turned(int state, int face)
{
    if (mor_pillar_state(face) == state)
        return false; /* an end */
    /* A side tile's up is +y on the four sides and -z on the top and the
     * bottom: along the pillar there, or across it. */
    return state == MOR_ALONG_X || (state == MOR_ALONG_Z && (face == FACE_POS_X || face == FACE_NEG_X));
}

void mor_map_rgb(int block, int rgb[3])
{
    int i;

    for (i = 0; i < 3; i++)
        rgb[i] = mor_is(block) ? look(block)->rgb[i] : 150;
}
