#ifndef BUILD_BLK_H
#define BUILD_BLK_H

#include <stdbool.h>

#include "block.h"

/* The build picks' blocks (block_build_ids.h): BLOCK_PISTON up to
 * BLOCK_BUILD_LAST. What each is like lives in one table (build_blk.c),
 * which the block, mining, tool, sound and map code ask through these, as
 * the v0.4.0 blocks' (more_blk.h). Pure C, no 3DS calls. */

static inline bool bld_is(int block)
{
    return block >= BLOCK_PISTON && block <= BLOCK_BUILD_LAST;
}

/* For a block of the group only: the TILE_* of a face (as held, or put
 * down with no state: a piston's front up); a solid block; a solid cube
 * light and sight go through; seconds to break by hand; the TOOL_* that
 * breaks it quicker; the tier of it that it drops only to (0: to
 * anything); its sound (SFX_*); its map colour. */
int bld_face_tile(int block, int face);
bool bld_solid(int block);
bool bld_clear(int block);
float bld_mine_time(int block);
int bld_tool(int block);
int bld_tool_tier(int block);
int bld_sfx(int block);
void bld_map_rgb(int block, int rgb[3]);

#endif
