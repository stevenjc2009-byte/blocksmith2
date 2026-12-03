#include "block.h"
#include "dropped.h"
#include "item.h"
#include "test.h"

/* bugs-7: a full list of drops (DROPPED_MAX) made room for a new one by
 * losing the oldest, whatever it was. Now equal drops near each other join
 * first (nothing lost), and else the least valuable goes: never a tool
 * while a plain stack will do, the smallest stack, the oldest of those. */

static Dropped s_d;

static int total(const Dropped *d, int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (d->d[k].live && d->d[k].id == id)
            n += d->d[k].count;
    return n;
}

/* DROPPED_MAX drops of id, count each, gap blocks apart along x, slot 0 the
 * oldest. */
static void fill(int id, int count, float gap)
{
    int k;

    dropped_init(&s_d);
    for (k = 0; k < DROPPED_MAX; k++) {
        dropped_pop(&s_d, gap * (float)k, 70.0f, 0.0f, id, count);
        s_d.d[k].age = (float)(DROPPED_MAX - k);
    }
    CHECK_EQ_INT(dropped_live(&s_d), DROPPED_MAX);
}

void test_dropped_full(void)
{
    int k;

    /* near drops join, so none is lost (2 blocks apart: past the join of a
     * pop, inside the room made for a new drop) */
    fill(BLOCK_DIRT, 1, 2.0f);
    dropped_pop(&s_d, 500.0f, 70.0f, 0.0f, BLOCK_STONE, 1);
    CHECK_EQ_INT(total(&s_d, BLOCK_DIRT), DROPPED_MAX);
    CHECK_EQ_INT(total(&s_d, BLOCK_STONE), 1);
    CHECK_EQ_INT(dropped_live(&s_d), DROPPED_MAX);

    /* none near enough: the smallest stack goes, not the oldest, and a
     * tool (the oldest of all) stays */
    fill(BLOCK_DIRT, 5, 10.0f);
    s_d.d[0].id = ITEM_IRON_PICKAXE;
    s_d.d[0].count = 100;
    s_d.d[7].count = 1;
    dropped_pop(&s_d, 500.0f, 70.0f, 0.0f, BLOCK_STONE, 1);
    CHECK_EQ_INT(total(&s_d, ITEM_IRON_PICKAXE), 100);
    CHECK_EQ_INT(total(&s_d, BLOCK_DIRT), 62 * 5);
    CHECK_EQ_INT(total(&s_d, BLOCK_STONE), 1);

    /* near but too full to join (40 and 40 are more than a stack): the
     * oldest of the equal stacks goes */
    fill(BLOCK_DIRT, 40, 2.0f);
    dropped_pop(&s_d, 500.0f, 70.0f, 0.0f, BLOCK_STONE, 1);
    CHECK_EQ_INT(total(&s_d, BLOCK_DIRT), (DROPPED_MAX - 1) * 40);
    CHECK_EQ_INT(s_d.d[0].id, BLOCK_STONE); /* its place */
    for (k = 1; k < DROPPED_MAX; k++)
        CHECK_EQ_INT(s_d.d[k].id, BLOCK_DIRT);
}
