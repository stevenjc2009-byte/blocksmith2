#ifndef SAVE_BOXES_H
#define SAVE_BOXES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "box.h"
#include "save.h"

/* boxes.dat (roadmap row 5-09): what a world's chests and furnaces hold
 * (box.h), next to its world.dat. Its mark "BS2B", version 3, how many
 * boxes, then each box's x, y and z (4 bytes each), its slots' ids' low
 * bytes and counts (a byte each), a furnace's burn, burn_max and cook (4
 * bytes each, 0 for a chest) and its slots' ids' high bytes (a byte each),
 * and a CRC-32 at the end, as the other files. A world saved before row
 * 5-09 has none: its chests (it has none either) start empty. Version 2
 * (before overnight 11-30: ids) is version 3 without the high bytes, a
 * byte for each id, the items from ITEM_FIRST_V9: it reads as today's
 * ids (item.h). Version 1 (chests only, never released) is not read. */

#define SAVE_BOX_BYTES (12 + 3 * BOX_SLOTS + 12)
#define SAVE_BOX_BYTES_V2 (12 + 2 * BOX_SLOTS + 12)
#define SAVE_BOX_TIMERS (12 + 2 * BOX_SLOTS) /* where in a box its burn, burn_max and cook are */
#define SAVE_BOX_HIGH (12 + 2 * BOX_SLOTS + 12) /* and its ids' high bytes (version 3) */
#define SAVE_BOXES_SIZE(n) (12 + (n) * SAVE_BOX_BYTES + 4)
#define SAVE_BOXES_SIZE_V2(n) (12 + (n) * SAVE_BOX_BYTES_V2 + 4)
#define SAVE_BOXES_MAX SAVE_BOXES_SIZE(BOX_MAX)

/* How many bytes save_boxes_pack() writes for bs. */
size_t save_boxes_size(const Boxes *bs);

/* bs into out (save_boxes_size() bytes); returns that size. */
size_t save_boxes_pack(const Boxes *bs, uint8_t *out);

/* Is in (n bytes) a whole boxes.dat the game would take: version 3 or 2,
 * sealed, its size right for its count and version (at most BOX_MAX), each box inside the world's
 * height and in a place of its own, each slot a thing a slot may hold
 * (not water) with a count that fits it (as world.dat's slots), and burn
 * at most burn_max at most FURNACE_FUEL_MAX_MS, cook under FURNACE_COOK_MS
 * (furnace.h)? */
bool save_boxes_ok(const uint8_t *in, long n);

/* in (n bytes) into bs; false (bs untouched) unless save_boxes_ok(). */
bool save_boxes_unpack(const uint8_t *in, long n, Boxes *bs);

/* The open world's boxes.dat into bs. False if it has none, or none that
 * reads whole: then bs is left empty. */
bool save_boxes_read(const SaveWorld *sw, Boxes *bs);

#endif
