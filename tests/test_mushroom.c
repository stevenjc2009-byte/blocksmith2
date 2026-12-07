#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk.h"
#include "terrain.h"
#include "test.h"
#include "test_world1.h"
#include "trees.h"
#include "worldgen.h"

/* WORLD-1: giant mushrooms (trees.h): their shapes, where they grow (dark
 * forests only, among the dark oaks) and the world making them. */

#define SPAN (2 * TREES_REACH + 1)
#define TALL 16

static int s_box[TALL][SPAN][SPAN]; /* what a tree put, round its trunk */
static int s_out;                   /* blocks put outside the box */

static void put(void *ctx, int x, int y, int z, int block)
{
    const Tree *t = ctx;
    int i = x - t->x + TREES_REACH, j = z - t->z + TREES_REACH, k = y - t->y;

    if (i < 0 || i >= SPAN || j < 0 || j >= SPAN || k < 0 || k >= TALL) {
        s_out++;
        return;
    }
    if (s_box[k][j][i] == BLOCK_AIR || block == BLOCK_DIRT) /* logs, then caps only fill air */
        s_box[k][j][i] = block;
}

static int at(int dx, int k, int dz)
{
    return s_box[k][dz + TREES_REACH][dx + TREES_REACH];
}

/* Tree t's blocks into s_box; how tall its stem is. */
static int grow(Tree *t)
{
    int pass, k;

    memset(s_box, 0, sizeof s_box);
    s_out = 0;
    for (pass = 0; pass < 3; pass++)
        tree_shape(t, pass, put, t);
    for (k = 1; k < TALL && at(0, k, 0) == TREES_MUSHROOM_STEM; k++)
        ;
    return k - 1;
}

static int count(int k, int block)
{
    int i, j, n = 0;

    for (j = 0; j < SPAN; j++)
        for (i = 0; i < SPAN; i++)
            n += s_box[k][j][i] == block;
    return n;
}

static void mushroom_t_shapes(void)
{
    Tree t;
    int s, k, th, bad = 0, heights = 0;

    memset(&t, 0, sizeof t);
    t.x = 100;
    t.z = -50;
    t.y = 0;
    for (s = 0; s < 6; s++) {
        t.salt = (uint32_t)s;
        t.kind = TREE_MUSHROOM_BROWN;
        th = grow(&t);
        heights |= 1 << th;
        bad += at(0, 0, 0) != BLOCK_DIRT || th < 4 || th > 6 || s_out != 0;
        bad += count(th + 1, TREES_MUSHROOM_BROWN_CAP) != 45; /* 7 x 7, no corners */
        bad += at(3, th + 1, 3) != BLOCK_AIR || at(3, th + 1, 2) != TREES_MUSHROOM_BROWN_CAP;
        for (k = 1; k <= th; k++)
            bad += count(k, BLOCK_AIR) != SPAN * SPAN - 1; /* the stem alone under it */
        bad += count(th + 2, BLOCK_AIR) != SPAN * SPAN;

        t.kind = TREE_MUSHROOM_RED;
        th = grow(&t);
        bad += th < 4 || th > 6 || s_out != 0;
        bad += count(th + 1, TREES_MUSHROOM_RED_CAP) != 21; /* 5 x 5, no corners */
        for (k = th - 2; k <= th; k++) /* the rim hangs three down: 12 a layer, round the stem */
            bad += count(k, TREES_MUSHROOM_RED_CAP) != 12 || at(2, k, 0) != TREES_MUSHROOM_RED_CAP ||
                   at(2, k, 2) != BLOCK_AIR || at(1, k, 1) != BLOCK_AIR || at(0, k, 0) != TREES_MUSHROOM_STEM;
        bad += count(th - 3, TREES_MUSHROOM_RED_CAP) != 0 || count(th + 2, BLOCK_AIR) != SPAN * SPAN;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(heights, (1 << 4) | (1 << 5) | (1 << 6)); /* each height comes */
    CHECK_EQ_INT(TREES_MUSHROOM_STEM, BLOCK_TERRACOTTA_WHITE); /* the blocks they are made of, and drop */
    CHECK_EQ_INT(TREES_MUSHROOM_RED_CAP, BLOCK_WOOL_RED);
    CHECK_EQ_INT(TREES_MUSHROOM_BROWN_CAP, BLOCK_WOOL_BROWN);
}

/* Over a stretch of seeds' land: giant mushrooms of both kinds in the dark
 * forests, about one tree in six there, and nowhere else. */
static void mushroom_t_where(void)
{
    static const uint32_t k_seeds[] = { 2026u, 1u, 77u };
    static Tree t[4096];
    int s, w, i, n, red = 0, brown = 0, dark = 0, bad = 0;

    for (s = 0; s < 3; s++)
        for (w = 0; w < 16; w++) {
            n = trees_in_area(k_seeds[s], -2048 + (w % 4) * 1024, -2048 + (w / 4) * 1024, 256, 256, t, 4096);
            for (i = 0; i < n; i++) {
                bool mush = t[i].kind == TREE_MUSHROOM_RED || t[i].kind == TREE_MUSHROOM_BROWN;
                int biome = terrain_column(k_seeds[s], t[i].x, t[i].z).biome;

                red += t[i].kind == TREE_MUSHROOM_RED;
                brown += t[i].kind == TREE_MUSHROOM_BROWN;
                if (biome == BIOME_DARK_FOREST && terrain_column(k_seeds[s], t[i].x, t[i].z).kind != TERRAIN_MOUNTAIN)
                    dark++;
                bad += mush && biome != BIOME_DARK_FOREST;
            }
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(red > 0 && brown > 0, 1);
    CHECK_EQ_INT(dark > 100, 1);
    CHECK_EQ_INT((red + brown) * 100 > dark * 8 && (red + brown) * 100 < dark * 30, 1);
    printf("     (dark forest trees %d: giant mushrooms red %d, brown %d)\n", dark, red, brown);
}

/* The world makes them: every giant mushroom well inside its chunk (of the
 * first 20) stands there on its stem, nearly all with their caps (a
 * neighbour's leaves may take a cell of one first). */
static void mushroom_t_world(void)
{
    static Tree t[4096];
    static Chunk c;
    int i, n, found = 0, stems = 0, caps = 0, x0;

    for (x0 = -2048; x0 < 2048 && found < 20; x0 += 256) {
        n = trees_in_area(2026u, x0, -1024, 256, 2048, t, 4096);
        for (i = 0; i < n && found < 20; i++) {
            int lx = t[i].x & (CHUNK_SIZE - 1), lz = t[i].z & (CHUNK_SIZE - 1), th, cap;

            if ((t[i].kind != TREE_MUSHROOM_RED && t[i].kind != TREE_MUSHROOM_BROWN) || lx < 4 || lx > 11 || lz < 4 ||
                lz > 11)
                continue;
            world_gen_chunk(&c, 2026u, t[i].x >> 4, t[i].z >> 4);
            th = grow(&t[i]);
            cap = t[i].kind == TREE_MUSHROOM_RED ? TREES_MUSHROOM_RED_CAP : TREES_MUSHROOM_BROWN_CAP;
            found++;
            stems += c.blocks[t[i].y + 1][lz][lx] == TREES_MUSHROOM_STEM && c.blocks[t[i].y + th][lz][lx] == TREES_MUSHROOM_STEM;
            caps += c.blocks[t[i].y + th + 1][lz][lx] == cap && c.blocks[t[i].y + th + 1][lz][lx + 2] == cap;
        }
    }
    CHECK_EQ_INT(found, 20);
    CHECK_EQ_INT(stems, found);
    CHECK_EQ_INT(caps * 10 >= found * 8, 1);
}

void test_mushroom(void)
{
    mushroom_t_shapes();
    mushroom_t_where();
    mushroom_t_world();
}
