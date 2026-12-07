#include <stdio.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "furnace.h"
#include "item.h"
#include "save.h"
#include "save_boxes.h"
#include "test.h"
#include "test_backup_files.h"
#include "world_coords.h"

/* Row 5-09: what the chests hold (box.h) and boxes.dat (save_boxes.h):
 * finding, making and letting go of a Box, packing and reading the file,
 * every file the game must refuse, and backups copying it. The file tests
 * work in a folder of their own under build-host (wiped first). */

#define ROOT "build-host/saveboxes"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"

static Boxes s_a, s_b;
static uint8_t s_buf[SAVE_BOXES_SIZE(BOX_MAX + 1)], s_got[SAVE_BOXES_SIZE(BOX_MAX + 1)];

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* The CRC at the end of buf (n bytes) made right again. */
static void reseal(uint8_t *buf, size_t n)
{
    put32(buf + n - 4, save_crc32(buf, n - 4));
}

/* Box k's slot s in a packed file: its id byte and its count byte. */
static uint8_t *id_at(uint8_t *buf, int k, int s)
{
    return buf + 12 + k * SAVE_BOX_BYTES + 12 + s;
}

static uint8_t *count_at(uint8_t *buf, int k, int s)
{
    return id_at(buf, k, s) + BOX_SLOTS;
}

static void test_store(void)
{
    Box *a, *b;
    int i, ok = 1;

    box_init(&s_a);
    CHECK_EQ_INT(box_used(&s_a), 0);
    CHECK_EQ_INT(box_at(&s_a, 1, 2, 3) == NULL, 1);
    a = box_get(&s_a, 1, 2, 3);
    CHECK_EQ_INT(a != NULL && a->used && a->x == 1 && a->y == 2 && a->z == 3, 1);
    CHECK_EQ_INT(box_at(&s_a, 1, 2, 3) == a, 1);
    CHECK_EQ_INT(box_get(&s_a, 1, 2, 3) == a, 1); /* the same one again */
    CHECK_EQ_INT(box_used(&s_a), 1);
    CHECK_EQ_INT(box_empty(a), 1);
    a->block[26] = BLOCK_DIRT; /* the last slot counts too */
    a->count[26] = 3;
    CHECK_EQ_INT(box_empty(a), 0);
    /* Each place its own: not found by another axis or sign. */
    b = box_get(&s_a, -1, 2, -3);
    CHECK_EQ_INT(b != NULL && b != a, 1);
    CHECK_EQ_INT(box_at(&s_a, -1, 2, -3) == b, 1);
    CHECK_EQ_INT(box_at(&s_a, 1, 3, 2) == NULL, 1);
    CHECK_EQ_INT(box_at(&s_a, 3, 2, 1) == NULL, 1);
    CHECK_EQ_INT(box_at(&s_a, 1, 2, -3) == NULL, 1);
    CHECK_EQ_INT(box_at(&s_a, 1, 1, 3) == NULL, 1);
    CHECK_EQ_INT(box_used(&s_a), 2);
    a->burn = 5;
    a->burn_max = 6;
    a->cook = 7;
    box_free(a);
    CHECK_EQ_INT(box_at(&s_a, 1, 2, 3) == NULL, 1);
    CHECK_EQ_INT(box_at(&s_a, -1, 2, -3) == b, 1);
    CHECK_EQ_INT(box_used(&s_a), 1);
    CHECK_EQ_INT(a->block[26] == BLOCK_AIR && a->count[26] == 0, 1);
    CHECK_EQ_INT(a->burn == 0 && a->burn_max == 0 && a->cook == 0, 1); /* no fire left */
    /* A Box made again where one was let go starts empty, even if its
     * slots were left holding something. */
    a = box_get(&s_a, 7, 7, 7);
    a->block[0] = BLOCK_STONE;
    a->count[0] = 5;
    a->burn = a->burn_max = a->cook = 9;
    a->used = false;
    a = box_get(&s_a, 8, 8, 8);
    CHECK_EQ_INT(a != NULL && box_empty(a) && a->count[0] == 0, 1);
    CHECK_EQ_INT(a->burn == 0 && a->burn_max == 0 && a->cook == 0, 1); /* a new furnace is cold */
    /* Up to BOX_MAX, then no more; the ones there still found. */
    box_init(&s_a);
    for (i = 0; i < BOX_MAX; i++)
        ok &= box_get(&s_a, i, 10, -i) != NULL;
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(box_used(&s_a), BOX_MAX);
    CHECK_EQ_INT(box_get(&s_a, 500, 10, 500) == NULL, 1);
    CHECK_EQ_INT(box_get(&s_a, 5, 10, -5) != NULL, 1); /* an old one: still there */
    CHECK_EQ_INT(box_at(&s_a, BOX_MAX - 1, 10, 1 - BOX_MAX) != NULL, 1);
    box_free(box_at(&s_a, 5, 10, -5));
    CHECK_EQ_INT(box_get(&s_a, 500, 10, 500) != NULL, 1); /* its place free again */
    box_init(&s_a);
    CHECK_EQ_INT(box_used(&s_a), 0);
}

/* s_a: three boxes holding blocks, items, a tool and full stacks. */
static void three(void)
{
    Box *b;

    box_init(&s_a);
    b = box_get(&s_a, -40, 0, 17);
    b->block[0] = BLOCK_STONE;
    b->count[0] = item_count_max(BLOCK_STONE);
    b->block[26] = ITEM_STICK;
    b->count[26] = 2;
    b = box_get(&s_a, 3, WORLD_HEIGHT - 1, -900);
    b->burn = b->burn_max = FURNACE_FUEL_MAX_MS; /* a furnace's times: the most they can be */
    b->block[13] = ITEM_STONE_PICKAXE;
    b->count[13] = item_count_max(ITEM_STONE_PICKAXE);
    b->block[14] = BLOCK_CHEST;
    b->count[14] = 1;
    b = box_get(&s_a, 100000, 64, -100000);
    b->burn = 1234;
    b->burn_max = 15000;
    b->cook = FURNACE_COOK_MAX_MS - 1;
    b->block[5] = ITEM_APPLE;
    b->count[5] = 1;
    box_free(box_get(&s_a, 9, 9, 9)); /* made and let go: not saved */
}

static void test_pack(void)
{
    size_t n;
    int i, s, same = 1;

    three();
    n = save_boxes_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_BOXES_SIZE(3));
    CHECK_EQ_INT((int)save_boxes_size(&s_a), SAVE_BOXES_SIZE(3));
    CHECK_EQ_INT(memcmp(s_buf, "BS2B", 4), 0);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 1);
    box_init(&s_b);
    CHECK_EQ_INT(save_boxes_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(box_used(&s_b), 3);
    for (i = 0; i < BOX_MAX; i++) {
        const Box *a = &s_a.box[i];
        Box *b = a->used ? box_at(&s_b, a->x, a->y, a->z) : NULL;

        if (!a->used)
            continue;
        same &= b != NULL;
        for (s = 0; b != NULL && s < BOX_SLOTS; s++)
            same &= b->block[s] == a->block[s] && b->count[s] == a->count[s];
        same &= b != NULL && b->burn == a->burn && b->burn_max == a->burn_max && b->cook == a->cook;
    }
    CHECK_EQ_INT(same, 1);
    /* NULL if the unpack failed: a failed check, not a crash */
    CHECK_EQ_INT(box_at(&s_b, 100000, 64, -100000) != NULL &&
                     box_at(&s_b, 100000, 64, -100000)->cook == FURNACE_COOK_MAX_MS - 1, 1); /* not all 0 */
    CHECK_EQ_INT(box_at(&s_b, -40, 0, 17) != NULL && box_at(&s_b, -40, 0, 17)->burn_max == 0, 1);
    /* None: a file all the same, which reads as none. */
    box_init(&s_a);
    n = save_boxes_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_BOXES_SIZE(0));
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 1);
    s_b.box[0].used = true;
    CHECK_EQ_INT(save_boxes_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(box_used(&s_b), 0);
}

/* Packs three() into s_got, runs edit on it, reseals it
 * unless told not to, and asks save_boxes_ok(). */
static int ok_after(void (*edit)(uint8_t *buf), int seal)
{
    size_t n;

    three();
    n = save_boxes_pack(&s_a, s_got);
    edit(s_got);
    if (seal)
        reseal(s_got, n);
    return save_boxes_ok(s_got, (long)n);
}

static void e_none(uint8_t *b) { (void)b; }
static void e_byte(uint8_t *b) { b[20] ^= 1; }
static void e_mark(uint8_t *b) { b[3] = 'C'; }
static void e_version(uint8_t *b) { put32(b + 4, 4); } /* overnight 11-30: ids, 3 is today's */
static void e_v1(uint8_t *b) { put32(b + 4, 1); }
static uint8_t *times(uint8_t *b, int k) { return b + 12 + k * SAVE_BOX_BYTES + SAVE_BOX_TIMERS; }
static void e_burn_over(uint8_t *b) { put32(times(b, 0), 1); }
static void e_max_over(uint8_t *b) { put32(times(b, 0) + 4, FURNACE_FUEL_MAX_MS + 1); }
static void e_max_top(uint8_t *b) { put32(times(b, 0), FURNACE_FUEL_MAX_MS); put32(times(b, 0) + 4, FURNACE_FUEL_MAX_MS); }
static void e_burn_less(uint8_t *b) { put32(times(b, 2), 0); }
static void e_cook_over(uint8_t *b) { put32(times(b, 0) + 8, FURNACE_COOK_MAX_MS); }
static void e_cook_less(uint8_t *b) { put32(times(b, 0) + 8, 0x80000000u); }
static void e_count_less(uint8_t *b) { put32(b + 8, 2); }
static void e_count_more(uint8_t *b) { put32(b + 8, 4); }
static void e_water(uint8_t *b) { *id_at(b, 0, 1) = BLOCK_WATER; *count_at(b, 0, 1) = 1; }
static void e_not_item(uint8_t *b) { *id_at(b, 0, 1) = (uint8_t)ITEM_END; /* WORLD-3: every low byte is a block now, so the id past every item */ id_at(b, 0, 1)[SAVE_BOX_HIGH - 12] = (uint8_t)(ITEM_END >> 8); *count_at(b, 0, 1) = 1; }
static void e_over(uint8_t *b) { *count_at(b, 0, 0) = (uint8_t)(item_count_max(BLOCK_STONE) + 1); }
static void e_tool_over(uint8_t *b) { *count_at(b, 1, 13) = (uint8_t)(item_count_max(ITEM_STONE_PICKAXE) + 1); }
static void e_air_counts(uint8_t *b) { *count_at(b, 0, 1) = 1; }
static void e_none_counted(uint8_t *b) { *count_at(b, 0, 26) = 0; }
static void e_low(uint8_t *b) { put32(b + 12 + 4, (uint32_t)-1); }
static void e_high(uint8_t *b) { put32(b + 12 + SAVE_BOX_BYTES + 4, WORLD_HEIGHT); }
static void e_twin(uint8_t *b) { memcpy(b + 12 + 2 * SAVE_BOX_BYTES, b + 12, 12); }
static void e_near_twin(uint8_t *b) { memcpy(b + 12 + 2 * SAVE_BOX_BYTES, b + 12, 12); b[12 + 2 * SAVE_BOX_BYTES + 8] ^= 1; }

static void test_refuse(void)
{
    size_t n;
    int i;

    CHECK_EQ_INT(ok_after(e_none, 1), 1);           /* as packed: fine */
    CHECK_EQ_INT(ok_after(e_byte, 0), 0);           /* a byte off */
    CHECK_EQ_INT(ok_after(e_mark, 1), 0);           /* another file's mark */
    CHECK_EQ_INT(ok_after(e_version, 1), 0);        /* a version it does not know */
    CHECK_EQ_INT(ok_after(e_v1, 1), 0);             /* version 1: chests only, never released */
    CHECK_EQ_INT(ok_after(e_burn_over, 1), 0);      /* burning longer than it was lit for */
    CHECK_EQ_INT(ok_after(e_max_over, 1), 0);       /* lit for longer than any fuel burns */
    CHECK_EQ_INT(ok_after(e_max_top, 1), 1);        /* charcoal just lit: fine */
    CHECK_EQ_INT(ok_after(e_burn_less, 1), 1);      /* its fire out: fine */
    CHECK_EQ_INT(ok_after(e_cook_over, 1), 0);      /* cooked a whole one, not taken out */
    CHECK_EQ_INT(ok_after(e_cook_less, 1), 0);      /* under 0 */
    CHECK_EQ_INT(ok_after(e_count_less, 1), 0);     /* its count wrong for its size */
    CHECK_EQ_INT(ok_after(e_count_more, 1), 0);
    CHECK_EQ_INT(ok_after(e_water, 1), 0);          /* water in a slot */
    CHECK_EQ_INT(ok_after(e_not_item, 1), 0);       /* no such thing */
    CHECK_EQ_INT(ok_after(e_over, 1), 0);           /* more than a stack */
    CHECK_EQ_INT(ok_after(e_tool_over, 1), 0);      /* more uses than a tool has */
    CHECK_EQ_INT(ok_after(e_air_counts, 1), 0);     /* nothing, counted */
    CHECK_EQ_INT(ok_after(e_none_counted, 1), 0);   /* something, none of it */
    CHECK_EQ_INT(ok_after(e_low, 1), 0);            /* under the world */
    CHECK_EQ_INT(ok_after(e_high, 1), 0);           /* over it */
    CHECK_EQ_INT(ok_after(e_twin, 1), 0);           /* two boxes for one chest */
    CHECK_EQ_INT(ok_after(e_near_twin, 1), 1);      /* one z apart: fine */
    /* Too short to be one; cut short. */
    three();
    n = save_boxes_pack(&s_a, s_got);
    CHECK_EQ_INT(save_boxes_ok(s_got, SAVE_BOXES_SIZE(0) - 1), 0);
    CHECK_EQ_INT(save_boxes_ok(s_got, (long)n - 1), 0);
    /* Refused: what it read into is left as it was. */
    s_got[20] ^= 1;
    box_init(&s_b);
    box_get(&s_b, 1, 1, 1)->block[0] = BLOCK_DIRT;
    s_b.box[0].count[0] = 1;
    CHECK_EQ_INT(save_boxes_unpack(s_got, (long)n, &s_b), 0);
    CHECK_EQ_INT(box_used(&s_b) == 1 && box_at(&s_b, 1, 1, 1) != NULL, 1);
    /* BOX_MAX boxes: fine; one more: refused. */
    box_init(&s_a);
    for (i = 0; i < BOX_MAX; i++) {
        Box *b = box_get(&s_a, i, 5, 0);

        b->block[0] = BLOCK_DIRT;
        b->count[0] = 1;
    }
    n = save_boxes_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_BOXES_MAX);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 1);
    memcpy(s_buf + n - 4, s_buf + n - 4 - SAVE_BOX_BYTES, SAVE_BOX_BYTES); /* box 129... */
    put32(s_buf + n - 4, BOX_MAX); /* ...at x BOX_MAX, a place of its own */
    put32(s_buf + 8, BOX_MAX + 1);
    reseal(s_buf, n + SAVE_BOX_BYTES);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)(n + SAVE_BOX_BYTES)), 0);
}

static void test_file(void)
{
    SaveWorld sw;
    size_t n;
    long got;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&sw, ROOT, 1, true), 1);
    /* None there (a world from before row 5-09): false, and empty. */
    box_init(&s_b);
    box_get(&s_b, 2, 2, 2);
    CHECK_EQ_INT(save_boxes_read(&sw, &s_b), 0);
    CHECK_EQ_INT(box_used(&s_b), 0);
    /* As saved: read back whole. */
    three();
    n = save_boxes_pack(&s_a, s_buf);
    CHECK_EQ_INT(file_write(W1 "/boxes.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_boxes_read(&sw, &s_b), 1);
    CHECK_EQ_INT(box_used(&s_b), 3);
    CHECK_EQ_INT(box_at(&s_b, -40, 0, 17) != NULL && box_at(&s_b, -40, 0, 17)->block[26] == ITEM_STICK, 1);
    /* Backups copy it, and put it back. */
    {
        SaveInfo info;

        memset(&info, 0, sizeof info);
        gamerules_new(&info.rules);
        info.health = 20;
        info.food = 20;
        weather_init(&info.weather, 1);
        CHECK_EQ_INT(save_world_write(&sw, &info), 1);
    }
    save_world_close(&sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(B1 "/boxes.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    remove(W1 "/boxes.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(W1 "/boxes.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    /* Damaged: read as none, and a backup leaves it out. */
    s_buf[30] ^= 2;
    CHECK_EQ_INT(file_write(W1 "/boxes.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_world_open(&sw, ROOT, 1, false), 1);
    box_get(&s_b, 2, 2, 2);
    CHECK_EQ_INT(save_boxes_read(&sw, &s_b), 0);
    CHECK_EQ_INT(box_used(&s_b), 0);
    save_world_close(&sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(B1 "/boxes.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}

void test_box(void)
{
    test_store();
    test_pack();
    test_refuse();
    test_file();
}
