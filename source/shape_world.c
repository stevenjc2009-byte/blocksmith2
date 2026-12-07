#include "shape_world.h"

#include <stddef.h>

#include "block.h"
#include "chunk_state.h"
#include "place.h"
#include "shape.h"
#include "snow.h"

/* shp-: the shaped blocks in the world (shape_world.h). */

int world_shape_state(const World *w, int x, int y, int z)
{
    const Chunk *c = world_chunk(w, block_to_chunk(x), block_to_chunk(z));

    return c ? chunk_state(c, block_to_local(x), y, block_to_local(z)) : 0;
}

int world_shape_links(const World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), nb[FACE_COUNT], f;

    for (f = 0; f < FACE_COUNT; f++)
        nb[f] = world_get(w, x + block_face_dx(f), y + (f == FACE_POS_Y) - (f == FACE_NEG_Y),
                          z + block_face_dz(f));
    return shape_links(b, world_shape_state(w, x, y, z), nb);
}

bool world_set_shape(World *w, int x, int y, int z, int block, int state)
{
    int cx = block_to_chunk(x), cz = block_to_chunk(z), lx = block_to_local(x), lz = block_to_local(z);
    Chunk *c = (Chunk *)world_chunk(w, cx, cz);

    if (c == NULL)
        return false;
    world_set(w, x, y, z, block);
    if (chunk_get(c, lx, y, lz) != block)
        return false;
    if (chunk_state(c, lx, y, lz) == state)
        return true;
    if (!chunk_state_set(c, lx, y, lz, state))
        return false;
    w->slots[world_slot(cz)][world_slot(cx)].changed = true;
    if (w->watch && w->watch->set) /* a state alone changed: netplay.h sends it (join-), circuits react (circ-) */
        w->watch->set(w->watch->ctx, w, x, y, z);
    return true;
}

/* Fill cell (x, y, z), holding slab b, up to its base, marked
 * SHAPE_DOUBLE (fxs-): false when the player is in it, or when the chunk
 * has no room for the mark (the slab is put back as it was: its own
 * state's room, if it had one, was what the mark failed to get). */
static bool fill_slab(World *w, const Player *p, int b, int x, int y, int z)
{
    int state = world_shape_state(w, x, y, z);

    if (place_hits_player(p, x, y, z))
        return false;
    if (world_set_shape(w, x, y, z, shape_base(b), SHAPE_DOUBLE))
        return true;
    world_set_shape(w, x, y, z, b, state);
    return false;
}

bool shape_place(World *w, const Player *p, const Camera *cam, const RayHit *hit, int b, int *x, int *y,
                 int *z)
{
    float f[3], fy;
    int was_hit = world_get(w, hit->x, hit->y, hit->z), was_spot, sx, sy, sz; /* fxs-: to put back */

    place_spot(hit, &sx, &sy, &sz);
    was_spot = world_get(w, sx, sy, sz);
    if (shape_kind(b) == SHAPE_LAYER && (was_spot == b || (was_hit == b && hit->face == FACE_POS_Y))) {
        *x = was_spot == b ? sx : hit->x; /* WORLD-3: onto a layer's top, or into its cell: one more */
        *y = was_spot == b ? sy : hit->y;
        *z = was_spot == b ? sz : hit->z;
        return snow_layer_add(w, p, *x, *y, *z);
    }
    if (shape_kind(b) == SHAPE_SLAB) {
        bool top = (world_shape_state(w, hit->x, hit->y, hit->z) & SHAPE_TOP) != 0;

        *x = hit->x;
        *y = hit->y;
        *z = hit->z;
        if (world_get(w, hit->x, hit->y, hit->z) == b &&
            ((hit->face == FACE_POS_Y && !top) || (hit->face == FACE_NEG_Y && top)))
            return fill_slab(w, p, b, *x, *y, *z); /* on its open half */
        place_spot(hit, x, y, z);
        if (world_get(w, *x, *y, *z) == b) /* into a cell holding the other half */
            return fill_slab(w, p, b, *x, *y, *z);
    }
    if (!place_block(w, p, hit, b, x, y, z))
        return false;
    camera_forward(cam, f);
    fy = cam->y + f[1] * hit->dist - (float)hit->y; /* up the face the aim met */
    if (!world_set_shape(w, *x, *y, *z, b, shape_place_state(b, cam->yaw, hit->face, fy))) {
        /* fxs-: no room in the chunk for its state: undone, the item kept */
        world_set(w, *x, *y, *z, *x == hit->x && *y == hit->y && *z == hit->z ? was_hit : was_spot);
        return false;
    }
    return true;
}

/* fxs-: a torch or a lantern, which a trapdoor does not open out from under */
static bool lamp(int b)
{
    return b == BLOCK_TORCH || b == BLOCK_LANTERN;
}

bool shape_toggle(World *w, const Player *p, int x, int y, int z)
{
    int b = world_get(w, x, y, z), state = world_shape_state(w, x, y, z);
    bool fitted = player_fits(w, p->x, p->y, p->z);
    bool held = place_full_top(w, x, y, z); /* fxs-: something may stand on it */

    if (!shape_opens(b) || !world_set_shape(w, x, y, z, b, state ^ SHAPE_OPEN))
        return false;
    if ((fitted && !player_fits(w, p->x, p->y, p->z)) || /* it would swing into the player */
        (held && !place_full_top(w, x, y, z) && place_needs_top(world_get(w, x, y + 1, z))) ||
        (!(state & SHAPE_OPEN) && lamp(world_get(w, x, y + 1, z)))) { /* a trapdoor or a gate */
        /* fxs-: or out from under a rail, a plant, a door, a torch or a lantern */
        world_set_shape(w, x, y, z, b, state);
        return false;
    }
    return true;
}
