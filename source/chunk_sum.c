#include <stdint.h>
#include <string.h>

#include "block.h"
#include "chunk_sum.h"

/* opt-mesh (12-02): chunks' summaries for the light code (chunk_sum.h). */

/* One summary a slot, the slot from the chunk's address; another chunk
 * on the same slot takes it (worked out again when asked for). More slots
 * than the world's 19 x 19 chunks. */
#define SUM_SLOTS 1024

typedef struct {
    const Chunk *c; /* NULL: free */
    ChunkSum s;
} Kept;

static Kept s_kept[SUM_SLOTS];
static bool s_light[256], s_tables;
static long s_made;

static unsigned slot_of(const Chunk *c)
{
    uint32_t a = (uint32_t)((uintptr_t)c >> 4);

    return (unsigned)((a * 2654435761u) >> 22) & (SUM_SLOTS - 1);
}

static void work_out(const Chunk *c, ChunkSum *s)
{
    static const uint8_t k_air[CHUNK_SIZE][CHUNK_SIZE];
    int y, k;

    if (!s_tables) {
        for (k = 0; k < 256; k++)
            s_light[k] = block_emits_light(k);
        s_tables = true;
    }
    for (y = WORLD_HEIGHT; y > 0; y--)
        if (memcmp(c->blocks[y - 1], k_air, sizeof k_air) != 0)
            break;
    s->top = y;
    memset(s->emits, 0, sizeof s->emits);
    for (y = 0; y < s->top; y++) {
        const uint8_t *p = &c->blocks[y][0][0];
        bool any = false;

        for (k = 0; k < CHUNK_SIZE * CHUNK_SIZE; k++)
            any |= s_light[p[k]];
        if (any)
            s->emits[y >> 5] |= 1u << (y & 31);
    }
    s_made++;
}

const ChunkSum *chunk_sum_of(const Chunk *c)
{
    Kept *k = &s_kept[slot_of(c)];

    if (k->c != c) {
        work_out(c, &k->s);
        k->c = c;
    }
    return &k->s;
}

bool chunk_sum_lights(const ChunkSum *s, int ylo, int yhi, int *lo, int *hi)
{
    int a = ylo, b = yhi;

    while (a <= b && !chunk_sum_emits(s, a))
        a++;
    if (a > b)
        return false;
    while (!chunk_sum_emits(s, b))
        b--;
    *lo = a;
    *hi = b;
    return true;
}

void chunk_sum_forget(const Chunk *c)
{
    Kept *k = &s_kept[slot_of(c)];

    if (k->c == c)
        k->c = NULL;
}

long chunk_sum_made(void)
{
    return s_made;
}
