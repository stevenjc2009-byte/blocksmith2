#include <string.h>

#include "block.h"
#include "test.h"
#include "world.h"

/* bugs-2: a changed chunk whose save fails is kept in memory (a few of
 * them), not thrown away, and goes to the store when the card is back. */

typedef struct {
    bool fail;
    int saves;
    int kept_x, kept_blocks; /* what the last good save held */
    uint8_t seen[WORLD_HEIGHT]; /* block at (3, y, 3) of the last save */
} Card;

static Card s_card;
static World s_w;

static bool c_load(void *ctx, Chunk *c, int cx, int cz)
{
    (void)ctx;
    (void)c;
    (void)cx;
    (void)cz;
    return false; /* never saved: made from the seed */
}

static bool c_save(void *ctx, const Chunk *c, int cx, int cz)
{
    Card *k = ctx;
    int y;

    (void)cx;
    (void)cz;
    if (k->fail)
        return false;
    k->saves++;
    for (y = 0; y < WORLD_HEIGHT; y++)
        k->seen[y] = c->blocks[y][3][3];
    return true;
}

static const WorldStore k_store = { c_load, c_save, &s_card };

void test_world_held(void)
{
    int i;

    memset(&s_card, 0, sizeof s_card);
    world_init(&s_w, 12345);
    world_set_store(&s_w, &k_store);

    /* an edit, the card gone, the chunk put away by another in its slot */
    world_load(&s_w, 0, 0);
    world_set(&s_w, 3, 5, 3, BLOCK_GLASS);
    s_card.fail = true;
    world_load(&s_w, WORLD_SLOTS, 0);
    CHECK_EQ_INT(s_w.lost >= 1, 1); /* the warning stays */
    /* back to it: the edit is still there, and it still needs saving */
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(world_get(&s_w, 3, 5, 3), BLOCK_GLASS);
    CHECK_EQ_INT(world_chunk_changed(&s_w, 0, 0), 1);
    /* the card back: it is saved */
    s_card.fail = false;
    CHECK_EQ_INT(world_save_changed(&s_w), 0);
    CHECK_EQ_INT(s_card.saves >= 1 && s_card.seen[5] == BLOCK_GLASS, 1);

    /* put away, card gone, edit kept in the held list; the card back saves it without a reload */
    s_card.saves = 0;
    world_set(&s_w, 3, 6, 3, BLOCK_GLASS);
    s_card.fail = true;
    world_unload(&s_w, 0, 0);
    CHECK_EQ_INT(world_get(&s_w, 3, 6, 3), BLOCK_AIR); /* not loaded */
    s_card.fail = false;
    CHECK_EQ_INT(world_save_changed(&s_w), 0);
    CHECK_EQ_INT(s_card.saves, 1);
    CHECK_EQ_INT(s_card.seen[6], BLOCK_GLASS);
    CHECK_EQ_INT(world_save_changed(&s_w), 0); /* nothing left held */
    CHECK_EQ_INT(s_card.saves, 1);

    /* gone for good: bounded, still streams, no crash */
    s_card.fail = true;
    s_w.lost = 0;
    for (i = 0; i < 40; i++) {
        world_load(&s_w, i, 0);
        world_set(&s_w, i * CHUNK_SIZE + 3, 7, 3, BLOCK_GLASS);
        world_unload(&s_w, i, 0);
    }
    CHECK_EQ_INT(s_w.lost >= 40 - WORLD_HELD, 1); /* the ones that did not fit are lost, counted */
    CHECK_EQ_INT(world_held(&s_w) <= WORLD_HELD && world_held(&s_w) >= 1, 1);
    world_load(&s_w, 39, 0); /* the newest is still held */
    CHECK_EQ_INT(world_get(&s_w, 39 * CHUNK_SIZE + 3, 7, 3), BLOCK_GLASS);
    world_load(&s_w, 0, 0); /* the oldest was let go: made from the seed again */
    CHECK_EQ_INT(world_get(&s_w, 3, 7, 3) != BLOCK_GLASS, 1);
    CHECK_EQ_INT(world_save_changed(&s_w) >= 1, 1); /* the warning goes on while the card is gone */
    world_release(&s_w);
}
