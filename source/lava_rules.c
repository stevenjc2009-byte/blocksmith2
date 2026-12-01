#include <string.h>

#include "lava_rules.h"

#include "block.h"

/* fxi-: the rules of a lava cell's turn (lava_rules.h), water's
 * (water_rules.c) with lava's numbers. */

_Static_assert(BLOCK_LAVA_FALL == BLOCK_LAVA_FLOW_1 + LAVA_LEVEL_MAX, "flowing ids then falling, in order");
_Static_assert(BLOCK_LAVA_FLOW_1 > 128 && BLOCK_LAVA_FALL <= 255, "flowing lava ids fit lava_row_flowing()");

/* The four sides, in FACE_* order (+x, -x, +z, -z). */
static const int k_side[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

#define WIN (2 * LAVA_FLOW_SLOPE + 3)

int lava_level(int b)
{
    if (b == BLOCK_LAVA)
        return 0;
    if (b >= BLOCK_LAVA_FLOW_1 && b <= BLOCK_LAVA_FALL)
        return b - BLOCK_LAVA_FLOW_1 + 1;
    return -1;
}

int lava_block(int level)
{
    if (level == 0)
        return BLOCK_LAVA;
    if (level >= 1 && level <= LAVA_FALLING)
        return BLOCK_LAVA_FLOW_1 + level - 1;
    return BLOCK_AIR;
}

/* How much lava b holds: 4 still or falling, 4 - n flowing at level n. */
static int amount(int b)
{
    int n = lava_level(b);

    if (n < 0)
        return 0;
    return n == 0 || n == LAVA_FALLING ? 4 : 4 - n;
}

/* Can lava run into b: air, or what water washes away (it burns)? */
static bool takes(int b)
{
    return b == BLOCK_AIR || b == BLOCK_TORCH || b == BLOCK_LANTERN || block_is_plant(b) ||
           block_is_ladder(b) || block_is_rail(b);
}

/* Can lava pass b on its way to a drop: what it runs into, or flowing
 * lava. */
static bool passable(int b)
{
    return takes(b) || lava_level(b) > 0;
}

/* Is (x, y - 1, z) a drop for lava: something it runs into, water, or
 * flowing lava? */
static bool drop_under(const World *w, int x, int y, int z)
{
    int b = y > 0 ? world_get(w, x, y - 1, z) : BLOCK_STONE;

    return passable(b) || block_is_water(b);
}

int lava_rules_new(const World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), most = 0, i;
    bool wet = block_is_water(world_get(w, x, y + 1, z));

    for (i = 0; i < 4; i++) {
        int s = world_get(w, x + k_side[i][0], y, z + k_side[i][1]);

        wet |= block_is_water(s);
        if (amount(s) > most)
            most = amount(s);
    }
    if (wet) /* Minecraft's LiquidBlock.shouldSpreadLiquid() */
        return b == BLOCK_LAVA ? BLOCK_OBSIDIAN : BLOCK_COBBLESTONE;
    if (b == BLOCK_LAVA)
        return BLOCK_LAVA;
    if (lava_level(world_get(w, x, y + 1, z)) >= 0)
        return BLOCK_LAVA_FALL;
    return most - 1 <= 0 ? BLOCK_AIR : lava_block(4 - (most - 1));
}

/* How many cells on from side (px, pz) the nearest drop is, through cells
 * lava passes and not back through (x, z), up to LAVA_FLOW_SLOPE; 1000 if
 * none is that near (Minecraft's getSlopeDistance()). */
static int slope(const World *w, int x, int y, int z, int px, int pz)
{
    int qx[WIN * WIN], qz[WIN * WIN], qd[WIN * WIN], head = 0, tail = 0;
    uint8_t seen[WIN][WIN];

    memset(seen, 0, sizeof seen);
    seen[WIN / 2][WIN / 2] = 1;
    seen[pz - z + WIN / 2][px - x + WIN / 2] = 1;
    qx[tail] = px;
    qz[tail] = pz;
    qd[tail++] = 0;
    while (head < tail) {
        int cx = qx[head], cz = qz[head], d = qd[head++], i;

        for (i = 0; i < 4; i++) {
            int nx = cx + k_side[i][0], nz = cz + k_side[i][1];
            uint8_t *s = &seen[nz - z + WIN / 2][nx - x + WIN / 2];

            if (*s || !passable(world_get(w, nx, y, nz)))
                continue;
            *s = 1;
            if (drop_under(w, nx, y, nz))
                return d + 1;
            if (d + 1 < LAVA_FLOW_SLOPE) {
                qx[tail] = nx;
                qz[tail] = nz;
                qd[tail++] = d + 1;
            }
        }
    }
    return 1000;
}

int lava_rules_spread(const World *w, int x, int y, int z, int b,
                      WaterWrite out[WATER_SPREAD_MAX])
{
    int under, cost[4], best = 1000, i, n = 0;

    if (lava_level(b) < 0)
        return 0;
    under = y > 0 ? world_get(w, x, y - 1, z) : BLOCK_STONE;
    if (block_is_water(under) || takes(under)) { /* down first */
        out[0].x = x;
        out[0].y = y - 1;
        out[0].z = z;
        out[0].b = block_is_water(under) ? BLOCK_STONE : lava_rules_new(w, x, y - 1, z);
        return 1;
    }
    if (b != BLOCK_LAVA && lava_level(under) >= 0)
        return 0; /* flowing lava on lava stays put */
    if ((b == BLOCK_LAVA_FALL ? 3 : amount(b) - 1) <= 0)
        return 0; /* level 3 runs no further */
    for (i = 0; i < 4; i++) {
        int px = x + k_side[i][0], pz = z + k_side[i][1], s = world_get(w, px, y, pz);

        cost[i] = !passable(s) ? -1 : drop_under(w, px, y, pz) ? 0 : slope(w, x, y, z, px, pz);
        if (cost[i] >= 0 && cost[i] < best)
            best = cost[i];
    }
    for (i = 0; i < 4; i++) {
        int px = x + k_side[i][0], pz = z + k_side[i][1];

        if (cost[i] != best || !takes(world_get(w, px, y, pz)))
            continue;
        out[n].x = px;
        out[n].y = y;
        out[n].z = pz;
        out[n++].b = lava_rules_new(w, px, y, pz);
    }
    return n;
}

#define ONES 0x01010101u

bool lava_row_flowing(const uint8_t *row, int n)
{
    /* With each byte's top bit turned over, the ids from 128 up are 0 ..
     * 127 and the rest 128 up, so water.c's exact "hasbetween" applies. */
    const uint32_t m = BLOCK_LAVA_FLOW_1 - 128 - 1, k = BLOCK_LAVA_FALL - 128 + 1;
    int i;

    for (i = 0; i < n; i += 4) {
        uint32_t x, low;

        memcpy(&x, row + i, sizeof x);
        x ^= ONES * 128u;
        low = x & (ONES * 127u);
        if (((ONES * (127u + k) - low) & ~x & (low + ONES * (127u - m)) & (ONES * 128u)) != 0)
            return true;
    }
    return false;
}
