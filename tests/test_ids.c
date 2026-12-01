#include <stdint.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "chunk_layers.h"
#include "item.h"
#include "save.h"
#include "save_boxes.h"
#include "test.h"

/* Overnight 11-30 (ids): a block id may be any byte, 0 up to 255, and the
 * items start at 256. The four-bytes-at-once plant test is right for every
 * byte; boxes.dat version 3 keeps each slot's id in 16 bits, and a version
 * 2 file (a byte each, the items from 128) reads as today's ids.
 * world.dat's versions: test_save_ids.c. Water's four-at-once tests:
 * test_flow.c tries every byte in every place of a row. */

static Boxes s_a, s_b;
static uint8_t s_buf[SAVE_BOXES_SIZE(2)], s_old[SAVE_BOXES_SIZE_V2(2)];

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void reseal(uint8_t *p, size_t size)
{
    put32(p + size - 4, save_crc32(p, size - 4));
}

/* x with every byte fill but byte lane, which is b. */
static uint32_t word(int lane, int b, int fill)
{
    uint32_t x = 0x01010101u * (uint32_t)fill;

    x &= ~(0xFFu << (8 * lane));
    return x | (uint32_t)b << (8 * lane);
}

/* chunk_any_at_least(): every byte in every lane, the others 0 or just
 * under k; and every pair of bytes in two lanes, for the plants' k. */
static void test_at_least(void)
{
    static const int k_ks[] = { 0, 1, 2, 63, 64, 65, BLOCK_SHORT_GRASS, 126, 127, 128 };
    int i, lane, b, c, f, wrong = 0, tried = 0;

    for (i = 0; i < (int)(sizeof k_ks / sizeof k_ks[0]); i++) {
        int k = k_ks[i];

        for (f = 0; f < 2; f++) {
            int fill = f && k > 0 ? k - 1 : 0;

            for (lane = 0; lane < 4; lane++)
                for (b = 0; b < 256; b++) {
                    int want = b >= k || fill >= k;

                    wrong += chunk_any_at_least(word(lane, b, fill), (uint32_t)k) != want;
                    tried++;
                }
        }
    }
    CHECK_EQ_INT(tried, 10 * 2 * 4 * 256);
    CHECK_EQ_INT(wrong, 0);
    for (b = 0; b < 256; b++)
        for (c = 0; c < 256; c++) {
            uint32_t lo = (uint32_t)b | (uint32_t)c << 8, hi = (uint32_t)b << 16 | (uint32_t)c << 24;
            int want = b >= BLOCK_SHORT_GRASS || c >= BLOCK_SHORT_GRASS;

            wrong += chunk_any_at_least(lo, BLOCK_SHORT_GRASS) != want;
            wrong += chunk_any_at_least(hi, BLOCK_SHORT_GRASS) != want;
            wrong += chunk_any_at_least((uint32_t)b << 8 | (uint32_t)c << 16, BLOCK_SHORT_GRASS) != want;
        }
    CHECK_EQ_INT(wrong, 0);
    /* The bytes the old test missed: 128 and up, alone in a word. */
    CHECK_EQ_INT(chunk_any_at_least(0x00000080u, BLOCK_SHORT_GRASS), 1);
    CHECK_EQ_INT(chunk_any_at_least(0xC8000000u, BLOCK_SHORT_GRASS), 1); /* 200 */
    CHECK_EQ_INT(chunk_any_at_least(0x00FF0000u, BLOCK_SHORT_GRASS), 1);
    CHECK_EQ_INT(chunk_any_at_least(0x01010101u * (BLOCK_SHORT_GRASS - 1), BLOCK_SHORT_GRASS), 0);
}

/* Two boxes: a chest with a block, the highest block there is (200 once
 * there are that many), an item and the last item; a lit furnace. */
static void sample(Boxes *bs, int big)
{
    Box *a, *b;

    box_init(bs);
    a = box_get(bs, 5, 60, -7);
    a->block[0] = BLOCK_STONE;
    a->count[0] = 64;
    a->block[3] = big;
    a->count[3] = 1;
    a->block[10] = ITEM_STONE_PICKAXE;
    a->count[10] = 1;
    a->block[BOX_SLOTS - 1] = ITEM_END - 1;
    a->count[BOX_SLOTS - 1] = 1;
    b = box_get(bs, -100, 3, 40000);
    b->block[0] = BLOCK_LOG;
    b->count[0] = 3;
    b->block[2] = ITEM_CHARCOAL;
    b->count[2] = 5;
}

static int same_boxes(const Boxes *x, const Boxes *y)
{
    int i, s, same = 1;

    for (i = 0; i < BOX_MAX; i++) {
        const Box *p = &x->box[i], *q = &y->box[i];

        same &= p->used == q->used;
        if (!p->used || !q->used)
            continue;
        same &= p->x == q->x && p->y == q->y && p->z == q->z;
        same &= p->burn == q->burn && p->burn_max == q->burn_max && p->cook == q->cook;
        for (s = 0; s < BOX_SLOTS; s++)
            same &= p->block[s] == q->block[s] && p->count[s] == q->count[s];
    }
    return same;
}

/* Box k's slot s's low byte in a version 3 file, and its high byte. */
static uint8_t *low_at(uint8_t *buf, int k, int s)
{
    return buf + 12 + k * SAVE_BOX_BYTES + 12 + s;
}

static uint8_t *high_at(uint8_t *buf, int k, int s)
{
    return buf + 12 + k * SAVE_BOX_BYTES + SAVE_BOX_HIGH + s;
}

static void test_boxes_v3(void)
{
    int big = BLOCK_COUNT > 200 ? 200 : BLOCK_COUNT - 1;
    size_t n;

    CHECK_EQ_INT(SAVE_BOX_BYTES, SAVE_BOX_BYTES_V2 + BOX_SLOTS);
    sample(&s_a, big);
    n = save_boxes_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_BOXES_SIZE(2));
    CHECK_EQ_INT((int)s_buf[4], 3);
    CHECK_EQ_INT(*low_at(s_buf, 0, 3) == big && *high_at(s_buf, 0, 3) == 0, 1);
    CHECK_EQ_INT(*low_at(s_buf, 0, 10) == (ITEM_STONE_PICKAXE & 0xFF) && *high_at(s_buf, 0, 10) == ITEM_STONE_PICKAXE >> 8, 1);
    CHECK_EQ_INT(*high_at(s_buf, 0, BOX_SLOTS - 1), (ITEM_END - 1) >> 8);
    CHECK_EQ_INT(*high_at(s_buf, 1, 2) == 1 && *high_at(s_buf, 1, 0) == 0, 1);
    CHECK_EQ_INT(save_boxes_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(same_boxes(&s_a, &s_b), 1);
    CHECK_EQ_INT(s_b.box[0].block[3] == big && s_b.box[0].block[10] == ITEM_STONE_PICKAXE, 1);

    /* Block 200 before there is one: refused, never read as an item. */
    *low_at(s_buf, 0, 3) = 200;
    reseal(s_buf, n);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 200 < BLOCK_COUNT);
    /* A high byte past the items, or ITEM_ID_BAD: refused. */
    *low_at(s_buf, 0, 3) = (uint8_t)ITEM_END;
    *high_at(s_buf, 0, 3) = (uint8_t)(ITEM_END >> 8);
    reseal(s_buf, n);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 0);
    *low_at(s_buf, 0, 3) = 0xFF;
    *high_at(s_buf, 0, 3) = 0xFF;
    reseal(s_buf, n);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 0);
}

/* The same two boxes as boxes.dat version 2 saved them: no high bytes,
 * the items from 128 (before overnight 11-30). */
static void make_v2(const Boxes *bs)
{
    int k, s;

    save_boxes_pack(bs, s_buf);
    memcpy(s_old, s_buf, 12);
    put32(s_old + 4, 2);
    for (k = 0; k < 2; k++) {
        uint8_t *p = s_old + 12 + k * SAVE_BOX_BYTES_V2;

        memcpy(p, s_buf + 12 + k * SAVE_BOX_BYTES, SAVE_BOX_BYTES_V2);
        for (s = 0; s < BOX_SLOTS; s++) {
            int id = bs->box[k].block[s];

            p[12 + s] = (uint8_t)(item_is(id) ? id - ITEM_FIRST + ITEM_FIRST_V9 : id);
        }
    }
    reseal(s_old, sizeof s_old);
}

static void test_boxes_v2(void)
{
    uint8_t *slot3 = s_old + 12 + 12 + 3;

    sample(&s_a, BLOCK_COUNT > 127 ? 127 : BLOCK_COUNT - 1); /* version 2 had no block past 127 */
    s_a.box[0].block[BOX_SLOTS - 1] = ITEM_FISHING_ROD - 1; /* nor an item past the hoe (sto-) */
    make_v2(&s_a);
    CHECK_EQ_INT((int)sizeof s_old, SAVE_BOXES_SIZE_V2(2));
    CHECK_EQ_INT(s_old[12 + 12 + 10], ITEM_STONE_PICKAXE - ITEM_FIRST + 128); /* 133 */
    CHECK_EQ_INT(save_boxes_unpack(s_old, (long)sizeof s_old, &s_b), 1);
    CHECK_EQ_INT(same_boxes(&s_a, &s_b), 1);
    CHECK_EQ_INT(s_b.box[1].block[2], ITEM_CHARCOAL);
    /* Past the old items: refused. A version 2 file at version 3's size,
     * or version 3 at version 2's: refused. */
    *slot3 = ITEM_END_V9;
    reseal(s_old, sizeof s_old);
    CHECK_EQ_INT(save_boxes_ok(s_old, (long)sizeof s_old), 0);
    *slot3 = 255;
    reseal(s_old, sizeof s_old);
    CHECK_EQ_INT(save_boxes_ok(s_old, (long)sizeof s_old), 0);
    *slot3 = 167; /* the last old item: the twice-upgraded stone hoe */
    reseal(s_old, sizeof s_old);
    CHECK_EQ_INT(save_boxes_unpack(s_old, (long)sizeof s_old, &s_b) && s_b.box[0].block[3] == ITEM_FISHING_ROD - 1, 1);
    put32(s_old + 4, 3);
    reseal(s_old, sizeof s_old);
    CHECK_EQ_INT(save_boxes_ok(s_old, (long)sizeof s_old), 0);
    save_boxes_pack(&s_a, s_buf);
    put32(s_buf + 4, 2);
    reseal(s_buf, sizeof s_buf);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)sizeof s_buf), 0);
}

void test_block_ids(void)
{
    test_at_least();
    test_boxes_v3();
    test_boxes_v2();
}
