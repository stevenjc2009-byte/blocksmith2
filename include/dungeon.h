#ifndef DUNGEON_H
#define DUNGEON_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"
#include "terrain.h"

/* WORLD-2: dungeons and mineshafts underground, put in a new chunk after
 * its caves and cave rocks (worldgen.h), from the seed and the world
 * position alone, wholly inside the chunk, so a chunk gets the same
 * whatever order chunks are made in. Pure C, so the PC tests run it.
 *
 * A dungeon: one chunk in DUNGEON_ODDS tries a room of cobblestone and
 * mossy cobblestone, 5 or 7 across inside and 4 high, deep under the
 * ground, with one or two chests (loot.h: LOOT_DUNGEON). Its walls keep a
 * cave's open cells open: the way in. A try is given up if the room would
 * meet water or lava or a column dungeon_keep_out() keeps out (which keeps
 * it DUNGEON_ROOF or more under the ground too: a static assert). There is no monster spawner (no block id
 * is left for one); the dark rooms are where the night's monsters come.
 *
 * A mineshaft: one region of MINE_REGION by MINE_REGION chunks in
 * MINE_ODDS has one, all at one level. Each of its chunks has a corridor
 * along x through its middle (local z 7..9), one along z (local x 7..9),
 * or both: so they meet chunk to chunk in a grid of tunnels. A corridor is
 * 3 wide and 3 high: oak fence posts and a plank beam every MINE_FRAME
 * blocks, rails down the middle, planks bridging a cave under it, the odd
 * cobweb in its roof's corners and in one in MINE_CHEST_ODDS a chest
 * (LOOT_MINE). A slice across it is left whole where water or lava is
 * near or a column is kept out (the ground MINE_ROOF or more over it). */

#define DUNGEON_ODDS 8
#define DUNGEON_MIN_Y 12 /* its floor's lowest, over the lava (CAVE_LAVA_Y) */
#define DUNGEON_SPAN 28  /* ... and from there up to this many more */
#define DUNGEON_HIGH 4   /* air inside, floor to roof */
#define DUNGEON_ROOF 5   /* ground at least this far over its roof */

#define MINE_REGION 4 /* chunks a side */
#define MINE_ODDS 3
#define MINE_MIN_Y 14 /* its floor's lowest */
#define MINE_SPAN 24
#define MINE_FRAME 4 /* blocks between supports */
#define MINE_ROOF 5
#define MINE_WEB_ODDS 12
#define MINE_CHEST_ODDS 4
#define MINE_LO 7 /* the corridor's cells across: local 7..9 */
#define MINE_HI 9

/* Chunk (cx, cz)'s dungeon try: false if none, else its floor's middle
 * (local *x, *z, world *y) and its inside's half sizes (*hx, *hz: 2 or 3). */
bool dungeon_plan(uint32_t seed, int cx, int cz, int *x, int *y, int *z, int *hx, int *hz);

/* The floor's y of the mineshaft through chunk (cx, cz), or -1 for none;
 * *ways: bit 0 a corridor along x, bit 1 along z. */
int mineshaft_level(uint32_t seed, int cx, int cz, int *ways);

/* Put chunk (cx, cz)'s dungeon (dungeon.c) and mineshaft (mineshaft.c). */
void dungeon_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);
void mineshaft_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

/* Is the block water or lava of any kind (dungeon.c)? */
bool dungeon_fluid(int block);

/* The columns of chunk c that no dungeon or mineshaft digs under (out[z][x]
 * true), the caves' rule and more: water anywhere in the column or in one
 * beside it, sea or river ground (TERRAIN_SEA or lower) just past the
 * chunk's sides, the spawn's clear ground, or a village's box or a ruin's
 * footprint (as trees_blocked()). Worked out only for a chunk with one. */
void dungeon_keep_out(const Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE],
                      bool out[CHUNK_SIZE][CHUNK_SIZE]);

#endif
