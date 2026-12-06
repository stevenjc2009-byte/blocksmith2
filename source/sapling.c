#include "sapling.h"

#include "blk.h"
#include "block.h"
#include "chunk.h"
#include "trees.h"

bool sapling_ground_ok(int ground)
{
    return ground == BLOCK_GRASS || ground == BLOCK_SNOWY_GRASS || ground == BLOCK_DIRT ||
           ground == BLOCK_FARMLAND ||
           ground == BLOCK_PODZOL || ground == BLOCK_COARSE_DIRT; /* BLK-25 */
}

bool sapling_drops(uint32_t seed, int x, int y, int z, int block)
{
    uint32_t h;

    if (blk_sapling_of(block) == BLOCK_AIR)
        return false;
    h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
        (uint32_t)z * 0x27D4EB2Fu ^ 0x5A9u; /* not the apple's hash (item.c) */
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h % SAPLING_DROP_CHANCE == 0;
}

/* The north-west column of a 2 x 2 of sapling s at height y holding
 * column (x, z), into at[0], at[1]; false if there is none. */
static bool square_of(const World *w, int s, int x, int y, int z, int at[2])
{
    int ox, oz, i;

    for (oz = -1; oz <= 0; oz++)
        for (ox = -1; ox <= 0; ox++) {
            for (i = 0; i < 4 && world_get(w, x + ox + (i & 1), y, z + oz + (i >> 1)) == s; i++)
                ;
            if (i == 4) {
                at[0] = x + ox;
                at[1] = z + oz;
                return true;
            }
        }
    return false;
}

typedef struct {
    World *w;
    int pass;
    int bad; /* cells the tree may not go in */
} Grow;

/* Is world cell (x, y, z) inside the world and a loaded chunk? */
static bool in_world(const World *w, int x, int y, int z)
{
    return y >= 0 && y < WORLD_HEIGHT && world_chunk(w, block_to_chunk(x), block_to_chunk(z)) != NULL;
}

static void check(void *ctx, int x, int y, int z, int block)
{
    Grow *g = ctx;
    int was = world_get(g->w, x, y, z);

    (void)block;
    if (!in_world(g->w, x, y, z))
        g->bad++;
    else if (g->pass == 1 && was != BLOCK_AIR && !block_is_plant(was) && blk_sapling_of(was) == BLOCK_AIR)
        g->bad++; /* a log only through air, plants and leaves */
}

static void put(void *ctx, int x, int y, int z, int block)
{
    Grow *g = ctx;
    int was = world_get(g->w, x, y, z);

    if (g->pass == 0 && was != BLOCK_DIRT && !sapling_ground_ok(was))
        return; /* only grass and farmland under the trunk turn to dirt */
    if (g->pass == 2 && was != BLOCK_AIR && !block_is_plant(was))
        return; /* leaves only into air and plants */
    world_set(g->w, x, y, z, block);
}

bool sapling_tree_box(const World *w, int x, int y, int z, int reach, int box[4])
{
    int r = TREES_REACH + reach + 1; /* + 1: the ring a mesh samples */

    if (blk_planks_of(world_get(w, x, y, z)) == BLOCK_AIR)
        return false;
    box[0] = block_to_chunk(x - 1 - r); /* - 1: the 2 x 2's other columns */
    box[1] = block_to_chunk(z - 1 - r);
    box[2] = block_to_chunk(x + 1 + r);
    box[3] = block_to_chunk(z + 1 + r);
    return true;
}

bool sapling_grow(World *w, int x, int y, int z, uint32_t salt)
{
    int s = world_get(w, x, y, z), sq[2] = { x, z }, i;
    bool square = block_is_sapling(s) && y > 0 && square_of(w, s, x, y, z, sq);
    Tree t = { TREE_NONE, 0, 0, 0, { 0, 0, 0, 0 }, 0, 0 };
    Grow g;

    switch (s) {
    case BLOCK_OAK_SAPLING: t.kind = TREE_OAK; break;
    case BLOCK_BIRCH_SAPLING: t.kind = TREE_BIRCH; break;
    case BLOCK_SPRUCE_SAPLING: t.kind = TREE_SPRUCE; break;
    case BLOCK_DARK_OAK_SAPLING: t.kind = square ? TREE_DARK_OAK : TREE_NONE; break;
    case BLOCK_JUNGLE_SAPLING: t.kind = square ? TREE_JUNGLE_GIANT : TREE_JUNGLE; break;
    case BLOCK_ACACIA_SAPLING: t.kind = TREE_ACACIA; break;
    default: return false;
    }
    if (t.kind == TREE_NONE || y <= 0)
        return false;
    if (t.kind == TREE_DARK_OAK || t.kind == TREE_JUNGLE_GIANT) {
        t.x = sq[0];
        t.z = sq[1];
    } else {
        t.x = x;
        t.z = z;
    }
    t.y = y - 1;
    for (i = 0; i < 4; i++)
        t.gy[i] = y - 1;
    t.salt = salt;
    g.w = w;
    g.bad = 0;
    for (g.pass = 1; g.pass <= 2; g.pass++)
        tree_shape(&t, g.pass, check, &g);
    if (g.bad > 0)
        return false;
    for (g.pass = 0; g.pass <= 2; g.pass++)
        tree_shape(&t, g.pass, put, &g);
    return true;
}
