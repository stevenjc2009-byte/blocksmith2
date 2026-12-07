#ifndef BLK_H
#define BLK_H

#include <stdbool.h>
#include <stdint.h>

#include "block.h"

/* The blk- group of blocks (overnight 11-30): the planks of the five other
 * woods, the six trees' saplings, and decor blocks (bookshelf, wool in
 * sixteen colours, bricks, stone bricks, smooth stone, cut and chiselled
 * sandstone, hay, pumpkins, melon, clay, packed ice, obsidian, the jack
 * o'lantern and the lantern). Ids BLOCK_BLK_FIRST .. BLOCK_BLK_LAST
 * (block.h). What each is like lives in one table (blk.c), which the
 * block, mining, tool, sound and map code ask through these. Pure C, no
 * 3DS calls, so the PC tests run it. */

/* Is block one of the group's? */
static inline bool blk_is(int block)
{
    return block >= BLOCK_BLK_FIRST && block <= BLOCK_BLK_LAST;
}

/* A sapling, of any of the six trees. */
static inline bool block_is_sapling(int block)
{
    return block >= BLOCK_OAK_SAPLING && block <= BLOCK_ACACIA_SAPLING;
}

/* The first block from p up to (not including) end that gives light
 * (block_emits_light(): torch, lava, jack o'lantern, lantern, rift), or
 * NULL: memchr() for all five, for light.c's and light_world.c's scans of a
 * chunk's blocks. */
const uint8_t *blk_find_light(const uint8_t *p, const uint8_t *end);

/* Every block that gives light from p up to end, first to last: the same
 * finds as calling blk_find_light() again from just past each, but each
 * kind's memchr() picks up where its last find was, so a run of lava (or
 * of any kind) costs each byte one look per kind, not one per find (fxp-
 * 12-01: blk_find_light() looked through the rest for torches at every
 * lava cell). Start with blk_light_scan_start(), then call
 * blk_light_scan_next() until it gives NULL. */
#define BLK_LIGHT_KINDS 7 /* torch, lava, jack o'lantern, lantern, lit lamp (circ-), rift (und-), glow crystal (BLK-24) */

typedef struct {
    const uint8_t *next[BLK_LIGHT_KINDS]; /* each kind's next find at or past the last, or end */
    const uint8_t *end;
} BlkLightScan;

void blk_light_scan_start(BlkLightScan *s, const uint8_t *p, const uint8_t *end);
const uint8_t *blk_light_scan_next(BlkLightScan *s);

/* Planks of any wood: oak (BLOCK_PLANKS) or the group's five. */
static inline bool blk_is_planks(int id)
{
    return id == BLOCK_PLANKS || (id >= BLOCK_BIRCH_PLANKS && id <= BLOCK_ACACIA_PLANKS);
}

/* Wool of any colour. */
static inline bool blk_is_wool(int id)
{
    return id >= BLOCK_WOOL_WHITE && id <= BLOCK_WOOL_BLACK;
}

/* The planks a log is sawn into (BLOCK_PLANKS for the oak log), or
 * BLOCK_AIR for anything not a log. */
int blk_planks_of(int log);

/* The sapling a leaves block may drop, or BLOCK_AIR for anything not
 * leaves. */
int blk_sapling_of(int leaves);

/* For a block of the group only (blk_is()): the TILE_* of a face (-1 for
 * a face out of range); solid (every one but the saplings and the
 * lantern); the seconds to break it by hand (mine.h); the TOOL_* that
 * breaks it quicker (tool.h); whether it drops only to that tool; its
 * sound (SFX_STONE, SFX_WOOD or SFX_SOFT, sfx.h); its map colour. */
int blk_face_tile(int block, int face);
bool blk_solid(int block);
float blk_mine_time(int block);
int blk_tool(int block);
bool blk_tool_needed(int block);
int blk_sfx(int block);
void blk_map_rgb(int block, int rgb[3]);

#endif
