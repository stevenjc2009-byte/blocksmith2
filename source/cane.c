#include "cane.h"

#include "block.h"

/* Sugar cane (cane.h). */

bool cane_soil_ok(const World *w, int x, int y, int z)
{
    static const int k_side[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int g = world_get(w, x, y - 1, z), f;

    if (g == BLOCK_SUGAR_CANE)
        return true;
    /* fix2-: snowy grass and red sand are cane soil too, as in Minecraft */
    if (g != BLOCK_GRASS && g != BLOCK_DIRT && g != BLOCK_SAND && g != BLOCK_SNOWY_GRASS &&
        g != BLOCK_RED_SAND)
        return false;
    for (f = 0; f < 4; f++) /* water beside the ground, on one of its four sides */
        if (block_is_water(world_get(w, x + k_side[f][0], y - 1, z + k_side[f][1])))
            return true;
    return false;
}

int cane_stalk(const World *w, int x, int y, int z)
{
    int n = 0;

    while (y + n < WORLD_HEIGHT && world_get(w, x, y + n, z) == BLOCK_SUGAR_CANE)
        n++;
    return n;
}

bool cane_grow(World *w, int x, int y, int z, int at[3])
{
    int base = y, top;

    if (world_get(w, x, y, z) != BLOCK_SUGAR_CANE)
        return false;
    while (base > 0 && world_get(w, x, base - 1, z) == BLOCK_SUGAR_CANE)
        base--;
    top = base + cane_stalk(w, x, base, z); /* the cell over the stalk */
    if (top - base >= CANE_MAX || top >= WORLD_HEIGHT || world_get(w, x, top, z) != BLOCK_AIR)
        return false;
    world_set(w, x, top, z, BLOCK_SUGAR_CANE);
    at[0] = x;
    at[1] = top;
    at[2] = z;
    return true;
}
