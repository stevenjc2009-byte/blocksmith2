#include "under_blk.h"

#include "blocktex.h"
#include "sfx.h"
#include "tool.h"

/* What each block of the und- group is like (under_blk.h). */
typedef struct {
    short tile;           /* TILE_*: every face */
    float mine;           /* seconds by hand; -1 never */
    signed char tool;     /* TOOL_* */
    signed char needs;    /* drops only to that tool */
    signed char sfx;      /* SFX_* */
    unsigned char rgb[3]; /* on the map */
} UndLook;

static const UndLook k_look[BLOCK_EMBERGLOW - BLOCK_RIFT + 1] = {
    [BLOCK_RIFT - BLOCK_RIFT] = { TILE_RIFT, -1.0f, TOOL_NONE, 0, SFX_SOFT, { 200, 60, 150 } },
    [BLOCK_CINDERROCK - BLOCK_RIFT] = { TILE_CINDERROCK, 1.2f, TOOL_PICKAXE, 1, SFX_STONE, { 96, 34, 30 } },
    [BLOCK_ASHSAND - BLOCK_RIFT] = { TILE_ASHSAND, 0.75f, TOOL_SHOVEL, 0, SFX_SOFT, { 110, 100, 96 } },
    [BLOCK_EMBERGLOW - BLOCK_RIFT] = { TILE_EMBERGLOW, 0.45f, TOOL_NONE, 0, SFX_STONE, { 250, 170, 60 } },
};

static const UndLook *look(int block)
{
    return &k_look[block - BLOCK_RIFT];
}

int und_face_tile(int block, int face)
{
    if (!und_is(block) || face < 0 || face >= 6)
        return -1;
    return look(block)->tile;
}

bool und_solid(int block)
{
    return und_is(block) && block != BLOCK_RIFT;
}

float und_mine_time(int block)
{
    return und_is(block) ? look(block)->mine : -1.0f;
}

int und_tool(int block)
{
    return und_is(block) ? look(block)->tool : TOOL_NONE;
}

bool und_tool_needed(int block)
{
    return und_is(block) && look(block)->needs;
}

int und_sfx(int block)
{
    return und_is(block) ? look(block)->sfx : SFX_STONE;
}

void und_map_rgb(int block, int rgb[3])
{
    int i;

    for (i = 0; i < 3; i++)
        rgb[i] = und_is(block) ? look(block)->rgb[i] : 150;
}
