#include <string.h>

#include "block.h"
#include "chunk_layers.h"
#include "water.h"

/* Which layers of a chunk can hold a seen face (chunk_layers.h). Kept
 * apart from chunk_mesh.c only for its length (row 5-10). */

_Static_assert(BLOCK_AIR == 0, "solid_top() compares layers against zero bytes");
/* first_air_layer() looks at the ids from BLOCK_SHORT_GRASS up one by one
 * (block_opaque()): the plants and the later blocks, see-through or not.
 * A block that is not opaque must be air, the torch, ice, water or have an id
 * from the short grass up, as row 5-10's glass and ladder have. */
_Static_assert(BLOCK_GLASS > BLOCK_DEAD_BUSH, "first_air_layer(): glass is not opaque");
_Static_assert(BLOCK_LADDER > BLOCK_DEAD_BUSH, "first_air_layer(): a ladder is not opaque");
_Static_assert(BLOCK_LANTERN > BLOCK_DEAD_BUSH, "first_air_layer(): a lantern is not opaque (blk-)");
_Static_assert(BLOCK_SHORT_GRASS > BLOCK_CACTUS && BLOCK_DEAD_BUSH < BLOCK_COUNT, "first_air_layer(): the plants are the ids from the short grass to the dead bush, after every other block of row 4-03");
_Static_assert(BLOCK_SHORT_GRASS <= 128, "chunk_any_at_least() takes k up to 128");

/* Does a layer (n bytes, n a multiple of 4) hold a block with an id from
 * BLOCK_SHORT_GRASS up (up to 255 since overnight 11-30: ids) that is not
 * opaque: a plant, glass, a ladder, a shaped block, a sapling, a lantern?
 * Four bytes at a time (chunk_layers.h); only a word with such an id in it
 * is looked at byte by byte, so the opaque ones (ores, lava, a barrel, wool,
 * bricks ...) do not stop the skipping. */
static bool row_has_see_through(const uint8_t *row, int n)
{
    int i, k;

    for (i = 0; i < n; i += 4) {
        uint32_t x;

        memcpy(&x, row + i, sizeof x);
        if (chunk_any_at_least(x, BLOCK_SHORT_GRASS))
            for (k = 0; k < 4; k++)
                if (row[i + k] >= BLOCK_SHORT_GRASS && !block_opaque(row[i + k]))
                    return true;
    }
    return false;
}

/* The first layer, from the bottom, with anything not opaque in it (air, a
 * torch, ice, water of any kind, a plant or another see-through block;
 * WORLD_HEIGHT if none; 0 for a missing chunk, which is all air). */
static int first_air_layer(const Chunk *c)
{
    int y;

    if (c == NULL)
        return 0;
    for (y = 0; y < WORLD_HEIGHT; y++)
        if (memchr(c->blocks[y], BLOCK_AIR, sizeof c->blocks[y]) != NULL ||
            memchr(c->blocks[y], BLOCK_TORCH, sizeof c->blocks[y]) != NULL ||
            memchr(c->blocks[y], BLOCK_ICE, sizeof c->blocks[y]) != NULL || /* see-through, with a low id */
            water_row_has(c->blocks[y][0], sizeof c->blocks[y]) ||
            row_has_see_through(c->blocks[y][0], sizeof c->blocks[y]))
            break;
    return y;
}

/* One above the highest layer with any block in it (0 if none). */
static int solid_top(const Chunk *c)
{
    static const uint8_t k_air[CHUNK_SIZE][CHUNK_SIZE];
    int y;

    for (y = WORLD_HEIGHT; y > 0; y--)
        if (memcmp(c->blocks[y - 1], k_air, sizeof k_air) != 0)
            break;
    return y;
}

/* The layers [*lo, *hi) that can hold a seen face, so a mesh need not walk
 * all WORLD_HEIGHT of them (row 2-01: one mesh a frame must fit in a
 * 30-a-second frame). Above *hi there are no blocks. Below *lo every block
 * is buried: the layers under it, at it and over it in this chunk are full,
 * and so is its layer in all four neighbours (a missing neighbour is air,
 * which stops the skipping). */
void chunk_face_layers(const Chunk *c, const Chunk *const nb[NB_COUNT], int *lo, int *hi)
{
    int low = first_air_layer(c) - 1, i;

    for (i = 0; i < NB_SIDES; i++) {
        int f = first_air_layer(nb ? nb[i] : NULL);

        if (f < low)
            low = f;
    }
    *lo = low < 0 ? 0 : low;
    *hi = solid_top(c);
}
