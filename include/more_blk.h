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
 * seconds to break by hand; the TOOL_* that breaks it quicker; the tier of
 * it that it drops only to (0: drops to anything, 2: iron and lapis blocks'
 * stone, 3: the other metals' iron); its sound (SFX_*); its map colour. */
int mor_face_tile(int block, int face);
bool mor_solid(int block);
bool mor_clear(int block); /* a solid cube light and sight go through, as glass's (block_opaque()) */
float mor_mine_time(int block);
int mor_tool(int block);
int mor_tool_tier(int block);
int mor_sfx(int block);
void mor_map_rgb(int block, int rgb[3]);

/* BLK-8: a pillar's cell state: the axis its length runs along. */
enum {
    MOR_UPRIGHT,
    MOR_ALONG_X,
    MOR_ALONG_Z,
};

/* The state a pillar put against face `face` (FACE_*) takes: along the way
 * the face looks, as a log's. */
int mor_pillar_state(int face);

/* The tile a pillar with that state shows on a face, and whether the tile
 * is drawn a quarter round there (its grooves run up the tile). */
int mor_pillar_tile(int state, int face);
bool mor_pillar_turned(int state, int face);

#endif
