#include "block.h"
#include "chunk.h"
#include "light.h"
#include "test.h"

/* settle() (light.c) finishes a build whose queue filled, and tests the
 * cells of the NEIGHBOURING chunks for blocks that stop light. Glass is
 * solid but lets light through (row 5-10), so a glass cell in the chunk
 * next door must still be lit by a torch beside it. The scene: the three
 * chunks to the north are all torches, so the queue is full before the
 * chunk to the west and the middle chunk are looked at; the middle chunk's
 * torch is then never queued, and only settle() lights what is round it,
 * including a pane of glass at the west chunk's last column. */

static Chunk s_area[3][3];

static void test_glass_in_neighbour(void)
{
    const Chunk *nb[NB_COUNT];
    int i, j, x, y, z;

    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++)
            chunk_clear(&s_area[j][i]);
    for (i = 0; i < 3; i++)
        for (y = 0; y < WORLD_HEIGHT; y++)
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++)
                    chunk_set(&s_area[0][i], x, y, z, BLOCK_TORCH);
    for (i = 0; i < NB_COUNT; i++)
        nb[i] = NULL;
    nb[NB_NEG_X_NEG_Z] = &s_area[0][0];
    nb[NB_NEG_Z] = &s_area[0][1];
    nb[NB_POS_X_NEG_Z] = &s_area[0][2];
    nb[NB_NEG_X] = &s_area[1][0];
    chunk_set(&s_area[1][0], CHUNK_SIZE - 1, 60, 8, BLOCK_GLASS);
    chunk_set(&s_area[1][1], 0, 60, 8, BLOCK_TORCH);
    CHECK_EQ_INT(light_build(&s_area[1][1], nb, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(0, 60, 8), LIGHT_TORCH);
    CHECK_EQ_INT(light_level(-1, 60, 8), LIGHT_TORCH - 1); /* the glass: lit through */
    /* Stone there instead stops the light: dark as the far torches leave it. */
    chunk_set(&s_area[1][0], CHUNK_SIZE - 1, 60, 8, BLOCK_STONE);
    CHECK_EQ_INT(light_build(&s_area[1][1], nb, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(-1, 60, 8) < LIGHT_TORCH - 1, 1);
}

void test_light_edge(void)
{
    test_glass_in_neighbour();
}
