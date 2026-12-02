#ifndef BLOCK_DOOR_H
#define BLOCK_DOOR_H

#include <stdbool.h>

#include "block.h"

/* Doors and beds: their ids' halves, ways and states (block.h includes
 * this; kept apart only for block.h's length). */

/* Row 5-09: a chest, whichever way it faces. */
static inline bool block_is_chest(int block)
{
    return block >= BLOCK_CHEST && block <= BLOCK_CHEST_NORTH;
}

/* Row 5-09: a furnace, whichever way it faces. */
static inline bool block_is_furnace(int block)
{
    return block >= BLOCK_FURNACE && block <= BLOCK_FURNACE_NORTH;
}

/* Row 7-10: a sign, whichever way it faces. */
static inline bool block_is_sign(int block)
{
    return block >= BLOCK_SIGN && block <= BLOCK_SIGN_NORTH;
}

/* Row 5-10: a ladder, whichever way it faces. */
static inline bool block_is_ladder(int block)
{
    return block >= BLOCK_LADDER && block <= BLOCK_LADDER_NORTH;
}

/* shp-: every kind of door by its first id, sixteen ids each laid out as
 * BLOCK_DOOR's. A door of another wood is one more X() here (its sixteen
 * ids in the block list, its tiles a line in block.c's k_doors). */
#define BLOCK_DOOR_IDS 16
#define BLOCK_DOORS(X) X(BLOCK_DOOR)

/* The first id of the door kind block is a half of; -1 for anything not a
 * door. */
static inline int block_door_first(int block)
{
#define BLOCK_DOOR_IS(first) if (block >= (first) && block < (first) + BLOCK_DOOR_IDS) return (first);
    BLOCK_DOORS(BLOCK_DOOR_IS)
#undef BLOCK_DOOR_IS
    return -1;
}

/* Row 5-10: a door, either half, shut or open, whichever way it faces. */
static inline bool block_is_door(int block)
{
    return block_door_first(block) >= 0;
}

/* Is it a door standing open? A door's upper half? A shut door? (Each
 * false for anything not a door.) */
static inline bool block_door_open(int block)
{
    return block_is_door(block) && ((block - block_door_first(block)) & 4) != 0;
}

static inline bool block_door_upper(int block)
{
    return block_is_door(block) && ((block - block_door_first(block)) & 8) != 0;
}

static inline bool block_door_shut(int block)
{
    return block_is_door(block) && ((block - block_door_first(block)) & 4) == 0;
}

/* A door half, open or shut as asked, the same half facing the same way. */
static inline int block_door_with_open(int block, bool open)
{
    int first = block_door_first(block);

    return first + (((block - first) & ~4) | (open ? 4 : 0));
}

/* A door half's other half (the upper one for the lower, and back), open
 * or shut the same and facing the same way. */
static inline int block_door_other(int block)
{
    int first = block_door_first(block);

    return first + ((block - first) ^ 8);
}

/* The side FACE_* of its cell a door's panel is against: shut, the side
 * toward the player who put it down; open, the next side round from that
 * (k_front order), having swung on the corner the two share. -1 for
 * anything not a door. */
int block_door_face(int block);

/* shp-: a door's tile (TILE_*, blocktex.h) for its hotbar picture, or for
 * its upper or lower half; -1 for anything not a door. */
int block_door_icon(int block);
int block_door_tile(int block);

/* Row 5-10: a bed, either half, whichever way it faces. */
static inline bool block_is_bed(int block)
{
    return block >= BLOCK_BED && block <= BLOCK_BED_END;
}

/* Is it a bed's head half (false for anything not a bed)? */
static inline bool block_bed_head(int block)
{
    return block_is_bed(block) && ((block - BLOCK_BED) & 4) != 0;
}

/* A bed half's other half (the head for the foot, and back), facing the
 * same way. */
static inline int block_bed_other(int block)
{
    return BLOCK_BED + ((block - BLOCK_BED) ^ 4);
}

/* The side FACE_* of its cell a bed half's other half is on: from the
 * foot, away from the player who put it down; from the head, back toward
 * them. -1 for anything not a bed. */
int block_bed_face(int block);

#endif
