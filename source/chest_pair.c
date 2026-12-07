#include "chest_pair.h"

#include "block.h"

/* Double chests (chest_pair.h). */

static const int k_side[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }; /* x, z */

/* The first chest beside (x, y, z): its side, or -1. */
static int first_beside(const World *w, int x, int y, int z)
{
    int k;

    for (k = 0; k < 4; k++)
        if (block_is_chest(world_get(w, x + k_side[k][0], y, z + k_side[k][1])))
            return k;
    return -1;
}

bool chest_partner(const World *w, int x, int y, int z, int out[3])
{
    int k = first_beside(w, x, y, z), back;

    if (k < 0)
        return false;
    out[0] = x + k_side[k][0];
    out[1] = y;
    out[2] = z + k_side[k][1];
    back = first_beside(w, out[0], y, out[2]);
    return back >= 0 && out[0] + k_side[back][0] == x && out[2] + k_side[back][1] == z;
}

void chest_join(Chest *c, Boxes *bs, const World *w)
{
    int p[3];

    if (!c->open || c->oven || c->barrel || c->table || c->anvil || c->brew || c->twin)
        return;
    if (!block_is_chest(world_get(w, c->x, c->y, c->z)) || !chest_partner(w, c->x, c->y, c->z, p))
        return;
    if (box_get(bs, p[0], p[1], p[2]) == NULL)
        return; /* BOX_MAX: this half alone */
    c->twin = true;
    c->page = 0;
    if (p[0] < c->x || (p[0] == c->x && p[2] < c->z)) { /* the lower first */
        c->tx = c->x;
        c->ty = c->y;
        c->tz = c->z;
        c->x = p[0];
        c->z = p[2];
    } else {
        c->tx = p[0];
        c->ty = p[1];
        c->tz = p[2];
    }
}
