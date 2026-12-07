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
#define HEAD(front) { ALL(front), 2.25f, TOOL_PICKAXE, 0, SFX_WOOD, { 160, 130, 84 }, BLDF_CLEAR }

static const BuildLook k_look[BLOCK_BUILD_END - BLOCK_PISTON] = {
    K(BLOCK_PISTON) = PISTON(TILE_PISTON_FRONT),
    K(BLOCK_STICKY_PISTON) = PISTON(TILE_STICKY_FRONT),
    K(BLOCK_PISTON_HEAD) = HEAD(TILE_PISTON_FRONT),
    K(BLOCK_STICKY_HEAD) = HEAD(TILE_STICKY_FRONT),
};

#undef K
#undef ALL
#undef PISTON
#undef HEAD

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
