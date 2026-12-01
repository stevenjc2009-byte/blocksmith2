#include "net_gen.h"

#include <stdlib.h>

#include "chunk.h"
#include "save.h"
#include "worldgen.h"

/* mp-: the land's fingerprint (net_gen.h). Three chunks: the middle, one
 * a little way out and one far off, so villages, caves and trees elsewhere
 * count too. */
uint32_t net_gen_crc(uint32_t seed)
{
    static const int k_at[3][2] = { { 0, 0 }, { 5, -3 }, { -40, 27 } };
    Chunk *c = malloc(sizeof *c);
    uint32_t crc = 0;
    int i;

    if (c == NULL)
        return 0;
    for (i = 0; i < 3; i++) {
        world_gen_chunk(c, seed, k_at[i][0], k_at[i][1]);
        crc = (crc << 7 | crc >> 25) ^ save_crc32(c->blocks, sizeof c->blocks);
    }
    free(c);
    return crc ? crc : 1;
}
