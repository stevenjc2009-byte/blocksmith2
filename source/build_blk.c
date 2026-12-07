#include "build_blk.h"

#include "blocktex.h"
#include "sfx.h"
#include "tool.h"

/* What each of the build picks' blocks is like (build_blk.h). Break times
 * are Minecraft's hardness times 1.5 seconds by hand, as more_blk.c's. */
typedef struct {
    short side, top, bottom; /* TILE_*: the four sides, the top, the bottom */
    float mine;              /* seconds by hand */
    signed char tool;        /* TOOL_* */
    signed char needs;       /* drops only to that tool, this tier of it (tool.h) or better; 0: to anything */
    signed char sfx;         /* SFX_STONE, SFX_WOOD or SFX_SOFT */
    unsigned char rgb[3];    /* on the map */
    unsigned char flags;     /* BLDF_* */
} BuildLook;

enum { BLDF_CLEAR = 1, BLDF_SOFT = 2 }; /* see-through: not opaque; not solid */

#define K(b) [(b) - BLOCK_PISTON]
#define ALL(t) t, t, t
#define PISTON(front) { TILE_PISTON_SIDE, front, TILE_PISTON_BACK, 2.25f, TOOL_PICKAXE, 0, SFX_STONE, { 128, 116, 96 } }
#define GEAR(side, top, s, r, g, b) { side, top, TILE_COBBLE, s, TOOL_PICKAXE, 1, SFX_STONE, { r, g, b } }
#define HEAD(front) { ALL(front), 2.25f, TOOL_PICKAXE, 0, SFX_WOOD, { 160, 130, 84 }, BLDF_CLEAR }

static const BuildLook k_look[BLOCK_BUILD_END - BLOCK_PISTON] = {
    K(BLOCK_PISTON) = PISTON(TILE_PISTON_FRONT),
    K(BLOCK_STICKY_PISTON) = PISTON(TILE_STICKY_FRONT),
    K(BLOCK_PISTON_HEAD) = HEAD(TILE_PISTON_FRONT),
    K(BLOCK_STICKY_HEAD) = HEAD(TILE_STICKY_FRONT),
    K(BLOCK_HOPPER) = { TILE_HOPPER_SIDE, TILE_HOPPER_TOP, TILE_HOPPER_SIDE, 4.5f, TOOL_PICKAXE, 1, SFX_STONE, { 74, 74, 78 } },
    K(BLOCK_DROPPER) = GEAR(TILE_COBBLE, TILE_DROPPER_FRONT, 5.25f, 118, 118, 118), /* held: its front up */
    K(BLOCK_NOTE_BLOCK) = { TILE_NOTE_SIDE, TILE_NOTE_SIDE, TILE_NOTE_SIDE, 1.2f, TOOL_AXE, 0, SFX_WOOD, { 110, 72, 50 } },
    K(BLOCK_BANNER) = { ALL(TILE_BANNER), 1.5f, TOOL_AXE, 0, SFX_SOFT, { 220, 220, 220 }, BLDF_CLEAR }, /* BUILD-4 */
    K(BLOCK_ITEM_FRAME) = { ALL(TILE_ITEM_FRAME), 0.75f, TOOL_NONE, 0, SFX_WOOD, { 140, 100, 60 }, BLDF_CLEAR },
    K(BLOCK_SNOW_LAYER) = { ALL(TILE_SNOW), 0.15f, TOOL_SHOVEL, 0, SFX_SOFT, { 240, 244, 250 }, BLDF_CLEAR }, /* WORLD-3: mined as snow (shape.h) */
};

#undef K
#undef ALL
#undef PISTON
#undef HEAD
#undef GEAR

static const BuildLook *look(int block)
{
    return &k_look[block - BLOCK_PISTON];
}

int bld_face_tile(int block, int face)
{
    if (!bld_is(block) || face < 0 || face >= FACE_COUNT)
        return -1;
    if (face == FACE_POS_Y)
        return look(block)->top;
    return face == FACE_NEG_Y ? look(block)->bottom : look(block)->side;
}

bool bld_solid(int block)
{
    return bld_is(block) && (look(block)->flags & BLDF_SOFT) == 0;
}

bool bld_clear(int block)
{
    return bld_is(block) && (look(block)->flags & BLDF_CLEAR) != 0;
}

float bld_mine_time(int block)
{
    return bld_is(block) ? look(block)->mine : -1.0f;
}

int bld_tool(int block)
{
    return bld_is(block) ? look(block)->tool : TOOL_NONE;
}

int bld_tool_tier(int block)
{
    return bld_is(block) ? look(block)->needs : 0;
}

int bld_sfx(int block)
{
    return bld_is(block) ? look(block)->sfx : SFX_STONE;
}

void bld_map_rgb(int block, int rgb[3])
{
    int i;

    for (i = 0; i < 3; i++)
        rgb[i] = bld_is(block) ? look(block)->rgb[i] : 150;
}
