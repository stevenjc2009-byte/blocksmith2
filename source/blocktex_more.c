#include "blocktex_internal.h"

/* The v0.4.0 blocks' tiles (TILE_MORE_FIRST on, spare tiles), drawn in
 * code, my own pixel art: soft and wrapping, so a wall of them does not
 * show the tile (blocktex_looks.c). */

static int grain(int x, int y, uint32_t seed, int amount)
{
    return wobble(hash3((uint32_t)x, (uint32_t)y, seed), amount);
}

/* Polished stone: even grey with long soft streaks, a faint light edge
 * along the top and left and a faint dark one along the other two. */
static uint32_t polished(int x, int y)
{
    int v = 142 + grain(x, y, 300, 3) + blocktex_vnoise(x, y, 8, 5, 301);

    if (x == 15 || y == 15)
        v -= 11;
    else if (x == 0 || y == 0)
        v += 7;
    return rgb(v, v, v + 3);
}

/* A cave rock: a soft ground of two scales with grains of a lighter and a
 * darker mineral scattered through it, some two texels long. */
static uint32_t rock(int x, int y, const int base[3], const int lit[3], const int dim[3], uint32_t seed)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, seed), l = hash3((uint32_t)((x + 15) & 15), (uint32_t)y, seed);
    int d = wobble(h >> 8, 7) + blocktex_vnoise(x, y, 4, 7, seed + 1) + blocktex_vnoise(x, y, 8, 3, seed + 2);
    const int *c = h % 9u == 0 || l % 9u == 0 ? lit : h % 7u == 1 ? dim : base;

    return rgb(c[0] + d, c[1] + d, c[2] + d);
}

/* Squared rings cut into a face: the texel's ring (0 at the rim, 7 in the
 * middle), shifted lit on its top and left edges and dark on the others. */
static int carve(int x, int y, int *ring)
{
    int dx = x < 8 ? x : 15 - x, dy = y < 8 ? y : 15 - y;

    *ring = dx < dy ? dx : dy;
    return (dx <= dy && x < 8) || (dy < dx && y < 8) ? 1 : -1;
}

/* Chiseled stone: a stone block with a deep square groove and a raised
 * square in it, cut with a small cross. */
static uint32_t chiseled(int x, int y)
{
    int ring, lit = carve(x, y, &ring), v = 122 + grain(x, y, 340, 5) + blocktex_vnoise(x, y, 8, 5, 341);

    if (ring == 0)
        v += 4 * lit;
    else if (ring == 2)
        v -= 34 + 8 * lit; /* the groove: its lit side is the far one */
    else if (ring == 3)
        v += 14 * lit;
    else if (ring >= 6 || ((x == 7 || x == 8) && y >= 5 && y <= 10) || ((y == 7 || y == 8) && x >= 5 && x <= 10))
        v -= 28;
    return rgb(v, v, v + 2);
}

/* A pale pillar's side: grooves up it, rounded between. */
static uint32_t pillar_side(int x, int y)
{
    static const signed char k_flute[8] = { -26, -8, 2, 8, 10, 6, -2, -12 };
    int v = 214 + k_flute[x & 7] + grain(x, y, 350, 3);

    return rgb(v, v - 4, v - 14);
}

/* Its end: a plain slab with one square ring. */
static uint32_t pillar_end(int x, int y)
{
    int ring, lit = carve(x, y, &ring), v = 218 + grain(x, y, 351, 3);

    v += ring == 0 ? -14 : ring == 2 ? -30 : ring == 3 ? 8 * lit : 0;
    return rgb(v, v - 4, v - 14);
}

/* A soft block of gold or iron: `bands` pressed plates one over the other,
 * each lit along its top and dark along its foot, with a brushed grain. */
static uint32_t plates(int x, int y, const int c[3], int tall, uint32_t seed)
{
    int row = y % tall, d = grain(0, y, seed, 5) + blocktex_vnoise(x, y, 8, 5, seed + 1) + grain(x, y, seed + 2, 2);

    d += row == 0 ? 16 : row == tall - 1 ? -30 : row == tall - 2 ? -10 : 0;
    if (x == 0 || x == 15) /* where one block meets the next */
        d -= 14;
    return rgb(c[0] + d, c[1] + d, c[2] + d);
}

/* Cut gems set edge to edge: a lit and a dark facet either side of each
 * square's diagonals, its flat top in the middle. n squares across. */
static uint32_t gems(int x, int y, const int c[3], int n, uint32_t seed)
{
    int side = 16 / n, ux = x % side, uy = y % side, far = side - 1, d = grain(x, y, seed, 3);
    bool tl = ux + uy < far, tr = ux > uy;
    int rim = ux < far - ux ? ux : far - ux, rimy = uy < far - uy ? uy : far - uy;

    rim = rim < rimy ? rim : rimy;
    if (rim >= side / 4)
        d += 12 + (ux + uy == side / 2 + 1 ? 22 : 0); /* the flat, with a glint */
    else
        d += tl ? (tr ? 18 : 6) : (tr ? -14 : -34);
    if (rim == 0)
        d -= 10;
    return rgb(c[0] + d, c[1] + d, c[2] + d);
}

/* Lapis: deep blue stone with darker and lighter clouds and flecks of gold. */
static uint32_t lapis(int x, int y)
{
    int d = blocktex_vnoise(x, y, 4, 16, 370) + blocktex_vnoise(x, y, 8, 10, 371) + grain(x, y, 372, 7);

    if (hash3((uint32_t)x, (uint32_t)y, 373) % 41u == 0)
        return rgb(206, 176, 84);
    return rgb(38 + d / 2, 70 + d, 162 + d);
}

uint32_t blocktex_more_texel(int tile, int x, int y)
{
    static const int k_red[3][3] = { { 150, 104, 88 }, { 190, 140, 120 }, { 112, 74, 64 } };
    static const int k_pale[3][3] = { { 188, 188, 184 }, { 218, 218, 214 }, { 140, 140, 142 } };
    static const int k_dark[3][3] = { { 88, 90, 96 }, { 118, 121, 128 }, { 62, 64, 70 } };

    static const int k_iron[3] = { 214, 214, 212 }, k_gold[3] = { 242, 200, 58 };
    static const int k_diamond[3] = { 96, 208, 206 }, k_emerald[3] = { 40, 178, 88 };

    switch (tile) {
    case TILE_POLISHED_STONE: return polished(x, y);
    case TILE_RED_ROCK: return rock(x, y, k_red[0], k_red[1], k_red[2], 310);
    case TILE_PALE_ROCK: return rock(x, y, k_pale[0], k_pale[1], k_pale[2], 320);
    case TILE_DARK_ROCK: return rock(x, y, k_dark[0], k_dark[1], k_dark[2], 330);
    case TILE_CHISELED_STONE: return chiseled(x, y);
    case TILE_PILLAR_SIDE: return pillar_side(x, y);
    case TILE_PILLAR_END: return pillar_end(x, y);
    case TILE_IRON_BLOCK: return plates(x, y, k_iron, 4, 360);
    case TILE_GOLD_BLOCK: return plates(x, y, k_gold, 8, 363);
    case TILE_DIAMOND_BLOCK: return gems(x, y, k_diamond, 2, 366);
    case TILE_LAPIS_BLOCK: return lapis(x, y);
    case TILE_EMERALD_BLOCK: return gems(x, y, k_emerald, 1, 368);
    default: return blocktex_more2_texel(tile, x, y); /* BLK-17 on */
    }
}
