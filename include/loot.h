#ifndef LOOT_H
#define LOOT_H

#include <stdbool.h>
#include <stdint.h>

#include "box.h"
#include "chunk.h"
#include "use.h"
#include "world.h"

/* WORLD-4, WORLD-2: chests the world makes with treasure in them. Pure C,
 * so the PC tests run it.
 *
 * The world's making (on any thread, with no World) cannot fill a Box
 * (box.h: BOX_MAX, kept by the World), so a made chest is only marked: its
 * cell's state (chunk_state.h) is LOOT_MARK plus which table fills it. The
 * first time it is opened (loot_take()) or broken (loot_broke()) its Box
 * is filled from the table, the seed and where it stands - the same every
 * time - and the mark taken away, so its chunk is a changed one and is
 * saved: emptied and shut, it is never filled again. A chest the player
 * puts down has no state (a cell's state goes when its block changes,
 * chunk_set()), so it is never filled. */

#define LOOT_MARK 0x40
#define LOOT_TABLE_MASK 0x0F
enum { LOOT_UNDER, LOOT_DUNGEON, LOOT_MINE, LOOT_TABLES };

/* Is state the mark of a made chest not yet opened? */
static inline bool loot_marked(int state)
{
    return (state & LOOT_MARK) != 0 && (state & LOOT_TABLE_MASK) < LOOT_TABLES;
}

/* Made chest (block a BLOCK_CHEST..BLOCK_CHEST_NORTH) at local (x, y, z) of
 * c, marked for table. False if the chunk has no room for the mark. */
bool loot_put(Chunk *c, int x, int y, int z, int block, int table);

/* b emptied, then filled from table for the chest at (x, y, z) of a world
 * of this seed: some stacks in some slots, the same every time. */
void loot_fill(Box *b, int table, uint32_t seed, int x, int y, int z);

/* The chest at (x, y, z) of w is about to open: if it is a made one not
 * yet opened, fill its Box and take its mark away. True if it was filled. */
bool loot_take(World *w, int x, int y, int z);

/* use_open_chest() (use.h) for block `block` at (x, y, z) of w, a made
 * chest filled first (loot_take()) when a survival world opens it. */
bool loot_open_chest(World *w, Chest *ch, Craft *c, Hotbar *hb, Bag *bag, const GameRules *r, int block, int x,
                     int y, int z);

/* Block `block`, its cell's state `state`, was broken at (x, y, z): if it
 * was a made chest not yet opened, fill its Box (in bs), so it drops what
 * it held (use_chest_broke()). True if it was filled. */
bool loot_broke(Boxes *bs, uint32_t seed, int x, int y, int z, int block, int state);

#endif
