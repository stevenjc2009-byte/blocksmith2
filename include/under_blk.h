#ifndef UNDER_BLK_H
#define UNDER_BLK_H

#include <stdbool.h>

#include "block.h"

/* und- group (row 9-21): the underworld's four blocks, BLOCK_RIFT ..
 * BLOCK_EMBERGLOW (block.h). What each is like lives in one table
 * (under_blk.c), which the block, mining, tool, sound and map code ask
 * through these, as the blk- group's (blk.h). Pure C. */

static inline bool und_is(int block)
{
    return block >= BLOCK_RIFT && block <= BLOCK_EMBERGLOW;
}

/* For a block of the group only: the TILE_* of a face; solid (all but
 * the rift); seconds to break by hand (-1: never, the rift); the TOOL_*
 * that breaks it quicker; whether it drops only to that tool; its sound;
 * its map colour. */
int und_face_tile(int block, int face);
bool und_solid(int block);
float und_mine_time(int block);
int und_tool(int block);
bool und_tool_needed(int block);
int und_sfx(int block);
void und_map_rgb(int block, int rgb[3]);

#endif
