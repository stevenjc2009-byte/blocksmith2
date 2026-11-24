#include <string.h>

#include "block.h"
#include "chunk_layers.h"
#include "water.h"

/* Which layers of a chunk can hold a seen face (chunk_layers.h). Kept
 * apart from chunk_mesh.c only for its length (row 5-10). */

_Static_assert(BLOCK_AIR == 0, "solid_top() compares layers against zero bytes");
/* first_air_layer() takes every id from BLOCK_SHORT_GRASS up for maybe not
 * opaque: the plants and, since row 5-09, the special blocks after them (a
 * layer holding one just meshes from lower down). A block that is not
 * opaque must be air, the torch, water or have an id from the short grass
 * up, as row 5-10's glass and ladder have. */
_Static_assert(BLOCK_GLASS > BLOCK_DEAD_BUSH, "first_air_layer(): glass is not opaque");
_Static_assert(BLOCK_LADDER > BLOCK_DEAD_BUSH, "first_air_layer(): a ladder is not opaque");
_Static_assert(BLOCK_SHORT_GRASS > BLOCK_CACTUS && BLOCK_DEAD_BUSH < BLOCK_COUNT, "first_air_layer(): the plants are the ids from the short grass to the dead bush, after every other block of row 4-03");
_Static_assert(BLOCK_COUNT <= 128, "row_has_plant() reads four ids at a time and needs every id under 128");

/* Does a layer (n bytes, n a multiple of 4) hold a plant (row 4-03: the
 * last ids, BLOCK_SHORT_GRASS up)? Four bytes at a time: adding 127 -
 * (BLOCK_SHORT_GRASS - 1) to a byte under 128 sets its top bit exactly when
 * the byte is at least BLOCK_SHORT_GRASS, and never carries into the next. */
static bool row_has_plant(const uint8_t *row, int n)
{
    const uint32_t ones = 0x01010101u;
    int i;

    for (i = 0; i < n; i += 4) {
        uint32_t x;

        memcpy(&x, row + i, sizeof x);
        if (((x + ones * (128u - BLOCK_SHORT_GRASS)) | x) & (ones * 128u))
            return true;
    }
    return false;
}

/* The first layer, from the bottom, with anything not solid in it (air, a
 * torch, water of any kind or a plant; WORLD_HEIGHT if none; 0 for a
 * missing chunk, which is all air). */
static int first_air_layer(const Chunk *c)
{
    int y;

    if (c == NULL)
        return 0;
    for (y = 0; y < WORLD_HEIGHT; y++)
        if (memchr(c->blocks[y], BLOCK_AIR, sizeof c->blocks[y]) != NULL ||
            memchr(c->blocks[y], BLOCK_TORCH, sizeof c->blocks[y]) != NULL ||
            water_row_has(c->blocks[y][0], sizeof c->blocks[y]) ||
            row_has_plant(c->blocks[y][0], sizeof c->blocks[y]))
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
