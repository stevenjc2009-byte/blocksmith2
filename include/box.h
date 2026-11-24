#ifndef BOX_H
#define BOX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the chests and furnaces of a world hold (roadmap row 5-09). Pure
 * C, so the PC tests run it.
 *
 * A chest's 27 slots (as many as the bag) are a Box, found by where the
 * chest stands. A Box is made the first time its chest is opened and let go
 * again when the chest is shut empty (chest.h), so only chests holding
 * something take one: up to BOX_MAX in a world. Breaking a chest drops what
 * it held and lets its Box go (use.h). The World holds its Boxes (world.h);
 * they are saved in the world's boxes.dat (save_boxes.h). */

#define BOX_SLOTS 27
#define BOX_MAX 128

typedef struct {
    bool used;
    int x, y, z;              /* where its chest stands */
    int block[BOX_SLOTS];     /* BLOCK_AIR for an empty slot (item.h's ids) */
    int count[BOX_SLOTS];     /* how many, or a tool's uses left (tool.h) */
    /* A furnace's (furnace.h; 0 for a chest), in milliseconds: how long
     * its fire burns yet, how long it burned when lit, and how far its
     * cooking has gone. */
    int burn, burn_max, cook;
} Box;

typedef struct {
    Box box[BOX_MAX];
} Boxes;

/* No boxes. */
void box_init(Boxes *bs);

/* The Box of the chest at (x, y, z), or NULL if it has none. */
Box *box_at(Boxes *bs, int x, int y, int z);

/* The Box of the chest at (x, y, z), made empty if it had none; NULL if
 * BOX_MAX are in use. */
Box *box_get(Boxes *bs, int x, int y, int z);

/* Does b hold nothing? */
bool box_empty(const Box *b);

/* Let b go: its slots emptied, its place free for another chest. */
void box_free(Box *b);

/* How many Boxes are in use. */
int box_used(const Boxes *bs);

#endif
