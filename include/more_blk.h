#ifndef MORE_BLK_H
#define MORE_BLK_H

#include <stdbool.h>

#include "block.h"

/* The v0.4.0 blocks (block_more_ids.h): BLOCK_POLISHED_STONE up to
 * BLOCK_MORE_LAST. What each is like lives in one table (more_blk.c),
 * which the block, mining, tool, sound and map code ask through these, as
 * the blk- group's (blk.h). Pure C, no 3DS calls. */

static inline bool mor_is(int block)
{
    return block >= BLOCK_POLISHED_STONE && block <= BLOCK_MORE_LAST;
}

/* For a block of the group only: the TILE_* of a face; a solid cube;
 * seconds to break by hand; the TOOL_* that breaks it quicker; whether it
 * drops only to that tool; its sound (SFX_*); its map colour. */
int mor_face_tile(int block, int face);
bool mor_solid(int block);
float mor_mine_time(int block);
int mor_tool(int block);
bool mor_tool_needed(int block);
int mor_sfx(int block);
void mor_map_rgb(int block, int rgb[3]);

#endif
