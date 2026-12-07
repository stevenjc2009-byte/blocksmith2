#include <stdint.h>
#include <stdio.h>

#include "chunk.h"
#include "test.h"
#include "worldgen.h"

/* fxp- group: world_gen_chunk() pinned bit for bit. A checksum (FNV-1a) of
 * every block and biome of an area of chunks per seed, against the sums the
 * game made before the generation was sped up (12-01). Any change to what
 * a new chunk holds turns this red: a speed-up must leave it green, and a
 * real change to the world must update these sums on purpose. The areas
 * take in the spawn (kept clear of caves), seas, rivers, mountains, trees
 * reaching across chunk sides, villages, and far-off negative chunks.
 * dye- (12-01): sums redone for lapis ore veins, cocoa pods on jungle logs
 * and lilies of the valley; with those three turned off the old sums all
 * still matched, so nothing else in the world changed.
 * circ- (12-02): sums redone for red ore (ores.c's last kind); with it
 * turned off the old sums all still matched.
 * vil- (12-02): area 2 (the mountain one) redone for emerald ore; the other
 * three areas, with no deep mountain stone, kept their sums.
 * mel- (12-02): area 2 redone for the pumpkin patches (trees_melon.c);
 * merged with vil- the two changes give a third sum.
 * blk- (12-06, v0.4.0 more blocks): all ten sums redone, on purpose, for what
 * the new blocks added to new land: flowers (tulip, allium, cornflower,
 * sunflower), tall grass and large ferns among the plants (trees_plants.c),
 * podzol under spruces and vines on jungle trunks (trees_more.c), mud on
 * river banks and lily pads on swamp rivers (trees_wet.c), and under the
 * ground patches of the three cave rocks, moss and glow crystals (gen_more.c). */

#define GOLD_W 4 /* chunks per area side */

typedef struct {
    uint32_t seed;
    int cx, cz; /* the area's first chunk */
    uint32_t sum;
} Gold;

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n)
{
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

/* The checksum of the area of g (its sum ignored). */
static uint32_t gold_sum(const Gold *g)
{
    static Chunk c;
    uint32_t h = 2166136261u;
    int i, j;

    for (j = 0; j < GOLD_W; j++)
        for (i = 0; i < GOLD_W; i++) {
            world_gen_chunk(&c, g->seed, g->cx + i, g->cz + j);
            h = fnv(h, &c.blocks[0][0][0], sizeof c.blocks);
            h = fnv(h, &c.biome[0][0], sizeof c.biome);
        }
    return h;
}

/* WORLD-2: areas 2, 5 and 8 redone for dungeons and mineshafts (were
 * 0xb1cb6bfc, 0x10ccfebd and 0xbf2be930); with both off the old sums come. */
static const Gold k_gold[] = {
    { 2026u, -2, -2, 0x9bb2379eu },   { 2026u, 17, -9, 0xb7f9b5abu },
    { 1u, -2, -2, 0xede4a3a6u },      { 1u, -40, 33, 0x884078f8u },
    { 77u, 5, -3, 0xa16e69f8u },      { 77u, 250, -300, 0x6d46aa73u }, /* WORLD-3: snow layers (was 0xf93a62cf) */
    { 12345u, -2, -2, 0x9c24c395u },  { 12345u, 60, 61, 0xf10d0aa8u },
    { 999u, -9, 14, 0x843614bau },    { 31337u, -1000, 700, 0x03c88669u }, /* WORLD-3: 999's snow layers (was 0xe458520f) */
};

#ifndef FXP_GOLD_PRINT
void test_gen_golden(void)
{
    int i;

    for (i = 0; i < (int)(sizeof k_gold / sizeof k_gold[0]); i++) {
        uint32_t got = gold_sum(&k_gold[i]);

        g_checks++;
        if (got != k_gold[i].sum) {
            g_fails++;
            printf("FAIL %s:%d: world_gen_chunk area %d (seed %lu at %d, %d) sums %08lx, expected %08lx\n",
                   __FILE__, __LINE__, i, (unsigned long)k_gold[i].seed, k_gold[i].cx, k_gold[i].cz,
                   (unsigned long)got, (unsigned long)k_gold[i].sum);
        }
    }
}
#endif
