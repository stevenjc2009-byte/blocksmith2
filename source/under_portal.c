#include "under_portal.h"

#include <math.h>

#include "block.h"
#include "dim.h"

/* The rift's frame, lighting and timer (under_portal.h). */

void under_gate_cell(const UnderGate *g, int u, int v, int out[3])
{
    out[0] = g->at[0] + (g->axis == 0 ? u : 0);
    out[1] = g->at[1] + v;
    out[2] = g->at[2] + (g->axis == 1 ? u : 0);
}

static bool doorway(int b)
{
    return b == BLOCK_AIR || b == BLOCK_LAVA || b == BLOCK_RIFT;
}

/* Every frame block obsidian and every doorway cell air, lava or rift? */
static bool whole(const World *w, const UnderGate *g)
{
    int u, v, c[3];

    if (g->at[1] < 1 || g->at[1] + UNDER_GATE_H >= WORLD_HEIGHT)
        return false;
    for (v = -1; v <= UNDER_GATE_H; v++)
        for (u = -1; u <= UNDER_GATE_W; u++) {
            bool in = u >= 0 && u < UNDER_GATE_W && v >= 0 && v < UNDER_GATE_H;
            int b;

            under_gate_cell(g, u, v, c);
            b = world_get(w, c[0], c[1], c[2]);
            if (in ? !doorway(b)
                   : b != BLOCK_OBSIDIAN && !(u == UNDER_KEY_U && v == UNDER_KEY_V && dim_of_key(b) > 0))
                return false; /* DIM-2: a key block in the keystone */
        }
    return true;
}

bool under_gate_find(const World *w, int x, int y, int z, UnderGate *g)
{
    int axis, u, v;

    for (axis = 0; axis < 2; axis++)
        for (v = 0; v < UNDER_GATE_H; v++)
            for (u = 0; u < UNDER_GATE_W; u++) {
                g->axis = axis;
                g->at[0] = x - (axis == 0 ? u : 0);
                g->at[1] = y - v;
                g->at[2] = z - (axis == 1 ? u : 0);
                if (whole(w, g))
                    return true;
            }
    return false;
}

void under_gate_fill(World *w, const UnderGate *g, int block)
{
    int u, v, c[3];

    for (v = 0; v < UNDER_GATE_H; v++)
        for (u = 0; u < UNDER_GATE_W; u++) {
            under_gate_cell(g, u, v, c);
            world_set(w, c[0], c[1], c[2], block);
        }
}

bool under_portal_light(World *w, int x, int y, int z)
{
    UnderGate g;

    if (world_get(w, x, y, z) != BLOCK_LAVA || !under_gate_find(w, x, y, z, &g))
        return false;
    under_gate_fill(w, &g, BLOCK_RIFT);
    return true;
}

int under_gate_key(const World *w, const UnderGate *g)
{
    int c[3], d;

    under_gate_cell(g, UNDER_KEY_U, UNDER_KEY_V, c);
    d = dim_of_key(world_get(w, c[0], c[1], c[2]));
    return d > 0 ? d : DIM_UNDER;
}

void under_gate_build_key(World *w, const UnderGate *g, int dim)
{
    int c[3], key = dim_info(dim)->key;

    under_gate_build(w, g);
    under_gate_cell(g, UNDER_KEY_U, UNDER_KEY_V, c);
    world_set(w, c[0], c[1], c[2], dim_ok(dim) && dim != DIM_HOME && key != 0 ? key : BLOCK_OBSIDIAN);
}

void under_gate_build(World *w, const UnderGate *g)
{
    int u, v, side, c[3];

    for (v = -1; v <= UNDER_GATE_H; v++)
        for (u = -1; u <= UNDER_GATE_W; u++) {
            under_gate_cell(g, u, v, c);
            world_set(w, c[0], c[1], c[2], BLOCK_OBSIDIAN);
        }
    under_gate_fill(w, g, BLOCK_RIFT);
    /* A floor either side of the doorway, and room to stand on it. */
    for (side = -1; side <= 1; side += 2)
        for (u = -1; u <= UNDER_GATE_W; u++) {
            int o[3] = { 0, 0, 0 };

            o[g->axis == 0 ? 2 : 0] = side;
            for (v = -1; v < UNDER_GATE_H; v++) {
                under_gate_cell(g, u, v, c);
                world_set(w, c[0] + o[0], c[1], c[2] + o[2], v < 0 ? BLOCK_OBSIDIAN : BLOCK_AIR);
            }
        }
}

void under_timer_init(UnderTimer *t)
{
    t->t = 0.0f;
    t->armed = true;
}

bool under_timer_step(UnderTimer *t, bool in_rift, float dt)
{
    if (!in_rift) {
        t->t = 0.0f;
        t->armed = true;
        return false;
    }
    if (!t->armed)
        return false;
    t->t += dt;
    if (t->t < UNDER_PORTAL_TIME)
        return false;
    t->t = 0.0f;
    t->armed = false;
    return true;
}

bool under_in_rift(const World *w, float x, float y, float z)
{
    int bx = (int)floorf(x), bz = (int)floorf(z), by = (int)floorf(y + 0.1f);

    return world_get(w, bx, by, bz) == BLOCK_RIFT || world_get(w, bx, by + 1, bz) == BLOCK_RIFT;
}
