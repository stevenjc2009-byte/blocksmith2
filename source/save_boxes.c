#include "save_boxes.h"

#include "block.h"
#include "chunk.h"
#include "furnace.h"
#include "item.h"
#include "save_internal.h"
#include "save_io.h"

/* boxes.dat's packing and reading (save_boxes.h). */

#define BOXES_VERSION 3u /* 1: chests only, before furnaces (never released); 2: an id a byte */

static uint8_t s_buf[SAVE_BOXES_MAX]; /* one file read at a time */

size_t save_boxes_size(const Boxes *bs)
{
    return SAVE_BOXES_SIZE(box_used(bs));
}

size_t save_boxes_pack(const Boxes *bs, uint8_t *out)
{
    size_t size = save_boxes_size(bs);
    uint8_t *p = out + 12;
    int i, s;

    put32(out + 8, (uint32_t)box_used(bs));
    for (i = 0; i < BOX_MAX; i++) {
        const Box *b = &bs->box[i];

        if (!b->used)
            continue;
        put32(p, (uint32_t)b->x);
        put32(p + 4, (uint32_t)b->y);
        put32(p + 8, (uint32_t)b->z);
        for (s = 0; s < BOX_SLOTS; s++) { /* an id's low byte, its count, and later its high byte */
            p[12 + s] = (uint8_t)b->block[s];
            p[12 + BOX_SLOTS + s] = (uint8_t)b->count[s];
            p[SAVE_BOX_HIGH + s] = (uint8_t)(b->block[s] >> 8);
        }
        put32(p + SAVE_BOX_TIMERS, (uint32_t)b->burn);
        put32(p + SAVE_BOX_TIMERS + 4, (uint32_t)b->burn_max);
        put32(p + SAVE_BOX_TIMERS + 8, (uint32_t)b->cook);
        p += SAVE_BOX_BYTES;
    }
    seal_as(out, size, "BS2B", BOXES_VERSION);
    return size;
}

/* How many bytes a box takes in a file of version v (3 or 2). */
static uint32_t box_size(uint32_t v)
{
    return v == BOXES_VERSION ? SAVE_BOX_BYTES : SAVE_BOX_BYTES_V2;
}

/* Box k's bytes in a file of version v. */
static const uint8_t *box_bytes(const uint8_t *in, uint32_t k, uint32_t v)
{
    return in + 12 + k * box_size(v);
}

/* Slot s's id in box bytes p of version v, as numbered now: version 3's
 * in 16 bits, version 2's a byte with the items from ITEM_FIRST_V9
 * (item.h; overnight 11-30: ids). */
static int slot_id(const uint8_t *p, int s, uint32_t v)
{
    if (v == BOXES_VERSION)
        return p[12 + s] | p[SAVE_BOX_HIGH + s] << 8;
    return item_slot_from_byte(p[12 + s], ITEM_FIRST_V9, ITEM_END_V9);
}

/* One box's bytes (version v): inside the world's height, every slot
 * something a slot holds, with a count that fits it, and a furnace's
 * times as they can be. */
static bool box_ok(const uint8_t *p, uint32_t v)
{
    int32_t y = (int32_t)get32(p + 4);
    uint32_t burn = get32(p + SAVE_BOX_TIMERS), burn_max = get32(p + SAVE_BOX_TIMERS + 4);
    int s;

    if (y < 0 || y >= WORLD_HEIGHT)
        return false;
    if (burn > burn_max || burn_max > FURNACE_FUEL_MAX_MS ||
        get32(p + SAVE_BOX_TIMERS + 8) >= FURNACE_COOK_MAX_MS)
        return false;
    for (s = 0; s < BOX_SLOTS; s++) {
        int id = slot_id(p, s, v), n = p[12 + BOX_SLOTS + s];

        if (!item_slot_ok(id) || block_is_water(id) || n > item_count_max(id) ||
            (id == BLOCK_AIR) != (n == 0))
            return false;
    }
    return true;
}

bool save_boxes_ok(const uint8_t *in, long n)
{
    uint32_t count, v, i, j;

    if (n < (long)SAVE_BOXES_SIZE(0))
        return false;
    count = get32(in + 8);
    v = get32(in + 4);
    if (count > BOX_MAX || (v != BOXES_VERSION && v != 2u) ||
        n != (long)(12 + count * box_size(v) + 4) || !sealed_as(in, (size_t)n, "BS2B", v))
        return false;
    for (i = 0; i < count; i++) {
        if (!box_ok(box_bytes(in, i, v), v))
            return false;
        for (j = 0; j < i; j++) /* each chest has one box */
            if (memcmp(box_bytes(in, i, v), box_bytes(in, j, v), 12) == 0)
                return false;
    }
    return true;
}

bool save_boxes_unpack(const uint8_t *in, long n, Boxes *bs)
{
    uint32_t count, v, i;
    int s;

    if (!save_boxes_ok(in, n))
        return false;
    box_init(bs);
    count = get32(in + 8);
    v = get32(in + 4);
    for (i = 0; i < count; i++) {
        const uint8_t *p = box_bytes(in, i, v);
        Box *b = &bs->box[i];

        b->used = true;
        b->x = (int32_t)get32(p);
        b->y = (int32_t)get32(p + 4);
        b->z = (int32_t)get32(p + 8);
        for (s = 0; s < BOX_SLOTS; s++) {
            b->block[s] = slot_id(p, s, v);
            b->count[s] = p[12 + BOX_SLOTS + s];
        }
        b->burn = (int)get32(p + SAVE_BOX_TIMERS);
        b->burn_max = (int)get32(p + SAVE_BOX_TIMERS + 4);
        b->cook = (int)get32(p + SAVE_BOX_TIMERS + 8);
    }
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_boxes_ok(buf, n);
}

bool save_boxes_read(const SaveWorld *sw, Boxes *bs)
{
    char path[SAVE_PATH_MAX];
    long n;

    box_init(bs);
    if (!save_join(path, sw->dir, "boxes.dat"))
        return false;
    n = save_read_file(path, s_buf, sizeof s_buf, file_ok, NULL);
    return n >= 0 && save_boxes_unpack(s_buf, n, bs);
}
