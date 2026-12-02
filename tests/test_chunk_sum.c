#include <string.h>

#include "block.h"
#include "chunk_sum.h"
#include "light.h"
#include "light_sky.h"
#include "test.h"
#include "world.h"

/* opt-mesh (12-02), OPT-8: a chunk's light summary (chunk_sum.h) says
 * what its blocks say, is worked out once and kept while they stay the
 * same, and is worked out again after any change: a block set, the chunk
 * cleared, or another chunk loaded at its address. The light it gives is
 * checked by test_mesh_golden (the same hashes as before). */

static World s_w;

/* c's summary worked out straight from its blocks. */
static void by_hand(const Chunk *c, ChunkSum *s)
{
    int x, y, z;

    memset(s, 0, sizeof *s);
    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                if (c->blocks[y][z][x] != BLOCK_AIR)
                    s->top = y + 1;
                if (block_emits_light(c->blocks[y][z][x]))
                    s->emits[y >> 5] |= 1u << (y & 31);
            }
}

/* Is the summary chunk_sum.h gives for chunk (cx, cz) right now? */
static int right(int cx, int cz)
{
    const Chunk *c = world_chunk(&s_w, cx, cz);
    const ChunkSum *s = chunk_sum_of(c);
    ChunkSum h;

    by_hand(c, &h);
    return s->top == h.top && memcmp(s->emits, h.emits, sizeof h.emits) == 0;
}

static int ground(int x, int z)
{
    int y = WORLD_HEIGHT - 1;

    while (y > 0 && world_get(&s_w, x, y, z) == BLOCK_AIR)
        y--;
    return y;
}

/* Kept: asked again, or lit again, nothing is worked out again. */
static void kept(void)
{
    const Chunk *nb[NB_COUNT], *c = world_chunk(&s_w, 0, 0);
    long made;

    CHECK_EQ_INT(right(0, 0), 1);
    made = chunk_sum_made();
    CHECK_EQ_INT(right(0, 0), 1);
    world_neighbours(&s_w, 0, 0, nb);
    light_forget();
    light_sky_forget();
    light_build(c, nb, 0, WORLD_HEIGHT - 1);
    light_sky_build(c, nb, 0, WORLD_HEIGHT - 1);
    made = chunk_sum_made() - made; /* the neighbours' first time, at most */
    light_forget();
    light_sky_forget();
    light_build(c, nb, 0, WORLD_HEIGHT - 1);
    light_sky_build(c, nb, 0, WORLD_HEIGHT - 1);
    CHECK_EQ_INT(made <= 8, 1);
    made = chunk_sum_made();
    light_forget();
    light_sky_forget();
    light_build(c, nb, 0, WORLD_HEIGHT - 1);
    light_sky_build(c, nb, 0, WORLD_HEIGHT - 1);
    CHECK_EQ_INT((int)(chunk_sum_made() - made), 0);
}

/* Each change through world_set() (chunk_set()) is seen at once. */
static void edits(void)
{
    int g = ground(5, 5), x, y;

    CHECK_EQ_INT(right(0, 0), 1);
    world_set(&s_w, 5, g + 1, 5, BLOCK_TORCH); /* a light where there was none */
    CHECK_EQ_INT(right(0, 0) && chunk_sum_emits(chunk_sum_of(world_chunk(&s_w, 0, 0)), g + 1), 1);
    world_set(&s_w, 5, g + 1, 5, BLOCK_AIR); /* and gone */
    CHECK_EQ_INT(right(0, 0) && !chunk_sum_emits(chunk_sum_of(world_chunk(&s_w, 0, 0)), g + 1), 1);
    world_set(&s_w, 3, WORLD_HEIGHT - 2, 3, BLOCK_STONE); /* the top rises */
    CHECK_EQ_INT(right(0, 0) && chunk_sum_of(world_chunk(&s_w, 0, 0))->top == WORLD_HEIGHT - 1, 1);
    world_set(&s_w, 3, WORLD_HEIGHT - 2, 3, BLOCK_AIR); /* and falls */
    CHECK_EQ_INT(right(0, 0) && chunk_sum_of(world_chunk(&s_w, 0, 0))->top < WORLD_HEIGHT - 1, 1);
    world_set(&s_w, 9, 2, 9, BLOCK_LAVA); /* low down, in the stone */
    world_set(&s_w, 9, 3, 9, BLOCK_LAMP_LIT);
    CHECK_EQ_INT(right(0, 0), 1);
    /* Many changes, each checked. */
    for (y = 1; y < 40; y += 3)
        for (x = 0; x < 16; x += 5) {
            world_set(&s_w, x, y, 15 - x, (x + y) % 4 == 0 ? BLOCK_RIFT : (x + y) % 4 == 1 ? BLOCK_AIR : BLOCK_DIRT);
            CHECK_EQ_INT(right(0, 0), 1);
        }
}

/* Another chunk loaded at a chunk's old address, and a cleared chunk. */
static void reloads(void)
{
    int k, same = 0;

    for (k = 0; k < 6; k++) {
        /* far: the same slot, 2 * WORLD_SLOTS chunks on, so no other chunk moves */
        int cx = SMALL_MIN + k % SMALL_CHUNKS, cz = SMALL_MIN + (k * 2) % SMALL_CHUNKS, far = cx + 2 * WORLD_SLOTS;
        const Chunk *was;

        CHECK_EQ_INT(right(cx, cz), 1);
        world_set(&s_w, cx * CHUNK_SIZE + 4, 70, cz * CHUNK_SIZE + 4, BLOCK_JACK_O_LANTERN);
        CHECK_EQ_INT(right(cx, cz), 1);
        was = world_chunk(&s_w, cx, cz);
        world_unload(&s_w, cx, cz); /* freed or to the spares: the next load may take its address */
        world_load(&s_w, far, cz);
        same += world_chunk(&s_w, far, cz) == was;
        CHECK_EQ_INT(right(far, cz), 1);
        world_unload(&s_w, far, cz);
        world_load(&s_w, cx, cz); /* the seed's blocks again: the lantern was never saved */
        CHECK_EQ_INT(right(cx, cz), 1);
    }
    CHECK_EQ_INT(same >= 3, 1); /* the address did come back: not passed by new memory */
    chunk_clear((Chunk *)world_chunk(&s_w, 0, 0));
    CHECK_EQ_INT(right(0, 0) && chunk_sum_of(world_chunk(&s_w, 0, 0))->top == 0, 1);
}

void test_chunk_sum(void)
{
    test_world_small(&s_w, 2026u);
    kept();
    edits();
    reloads();
    world_release(&s_w);
}
