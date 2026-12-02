#include "circuit.h"

#include "block.h"
#include "circ.h"
#include "shape.h"
#include "shape_world.h"

/* circ-: the circuit rules (circuit.h), read from the world. A face f of
 * a cell leads to the cell at step(f); the cell there sees it as f ^ 1. */

static int dy_of(int f)
{
    return (f == FACE_POS_Y) - (f == FACE_NEG_Y);
}

/* The block and state over face f of (x, y, z). */
static int next(const World *w, int x, int y, int z, int f, int *state)
{
    int nx = x + block_face_dx(f), ny = y + dy_of(f), nz = z + block_face_dz(f);

    *state = world_shape_state(w, nx, ny, nz);
    return world_get(w, nx, ny, nz);
}

/* The side a repeater in state s gives power out of: its back, away from
 * the player who put it down (its input is its front, shape_front()). */
static int repeater_out(int s)
{
    return shape_front(s) ^ 1;
}

/* The sides dust at (x, y, z) runs out of (circ_dust_dirs()). */
static int dust_dirs(const World *w, int x, int y, int z)
{
    return circ_dust_dirs(world_shape_links(w, x, y, z));
}

/* Does the part b in state s at (x, y, z) give power out of side f? */
static bool gives(const World *w, int b, int s, int x, int y, int z, int f)
{
    switch (b) {
    case BLOCK_LEVER:
    case BLOCK_BUTTON:
        return (s & CIRC_ON) != 0;
    case BLOCK_RED_TORCH: /* lit unless CIRC_ON; not into its own block */
        return !(s & CIRC_ON) && f != FACE_NEG_Y;
    case BLOCK_REPEATER:
        return (s & CIRC_ON) && f == repeater_out(s);
    case BLOCK_RED_DUST:
        if ((s & CIRC_POWER_MAX) == 0 || f == FACE_POS_Y)
            return false;
        return f == FACE_NEG_Y || (dust_dirs(w, x, y, z) & (1 << f)) != 0;
    default:
        return false;
    }
}

bool circuit_gives(const World *w, int x, int y, int z, int f)
{
    return gives(w, world_get(w, x, y, z), world_shape_state(w, x, y, z), x, y, z, f);
}

bool circuit_strong(const World *w, int x, int y, int z)
{
    int f, s, b;

    for (f = 0; f < FACE_COUNT; f++) {
        b = next(w, x, y, z, f, &s);
        if ((b == BLOCK_LEVER || b == BLOCK_BUTTON) && f == FACE_POS_Y && (s & CIRC_ON))
            return true; /* on it, on */
        if (b == BLOCK_RED_TORCH && f == FACE_NEG_Y && !(s & CIRC_ON))
            return true; /* lit under it */
        if (b == BLOCK_REPEATER && (s & CIRC_ON) && repeater_out(s) == (f ^ 1))
            return true; /* giving into it */
    }
    return false;
}

bool circuit_weak(const World *w, int x, int y, int z)
{
    int f, s, b;

    if (circuit_strong(w, x, y, z))
        return true;
    for (f = 0; f < FACE_COUNT; f++) {
        if (f == FACE_NEG_Y)
            continue;
        b = next(w, x, y, z, f, &s);
        if (b == BLOCK_RED_DUST && gives(w, b, s, x + block_face_dx(f), y + dy_of(f), z + block_face_dz(f),
                                         f ^ 1))
            return true; /* lit dust on it or running into it */
    }
    return false;
}

bool circuit_powered(const World *w, int x, int y, int z)
{
    int f, s, b;

    for (f = 0; f < FACE_COUNT; f++) {
        int nx = x + block_face_dx(f), ny = y + dy_of(f), nz = z + block_face_dz(f);

        b = next(w, x, y, z, f, &s);
        if (gives(w, b, s, nx, ny, nz, f ^ 1))
            return true;
        if (block_opaque(b) && circuit_weak(w, nx, ny, nz))
            return true;
    }
    return false;
}

bool circuit_repeater_in(const World *w, int x, int y, int z)
{
    int f = shape_front(world_shape_state(w, x, y, z)), s, b;
    int nx = x + block_face_dx(f), nz = z + block_face_dz(f);

    b = next(w, x, y, z, f, &s);
    if (gives(w, b, s, nx, y, nz, f ^ 1))
        return true;
    return block_opaque(b) && circuit_weak(w, nx, y, nz);
}

bool circuit_torch_out(const World *w, int x, int y, int z)
{
    return block_opaque(world_get(w, x, y - 1, z)) && circuit_weak(w, x, y - 1, z);
}

int circuit_dust_seed(const World *w, int x, int y, int z)
{
    int f, s, b;

    for (f = 0; f < FACE_COUNT; f++) {
        int nx = x + block_face_dx(f), ny = y + dy_of(f), nz = z + block_face_dz(f);

        b = next(w, x, y, z, f, &s);
        if (b == BLOCK_RED_DUST)
            continue; /* its own dust: worked out together */
        if (gives(w, b, s, nx, ny, nz, f ^ 1))
            return CIRC_POWER_MAX;
        if (block_opaque(b) && circuit_strong(w, nx, ny, nz))
            return CIRC_POWER_MAX;
    }
    return 0;
}

int circuit_dust_next(const World *w, int x, int y, int z, int out[4][3])
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    bool roofed = block_opaque(world_get(w, x, y + 1, z));
    int i, n = 0;

    for (i = 0; i < 4; i++) {
        int nx = x + block_face_dx(k_sides[i]), nz = z + block_face_dz(k_sides[i]);
        int side = world_get(w, nx, y, nz), ny = -1;

        if (side == BLOCK_RED_DUST)
            ny = y;
        else if (!roofed && block_opaque(side) && world_get(w, nx, y + 1, nz) == BLOCK_RED_DUST)
            ny = y + 1; /* up a step */
        else if (!block_opaque(side) && world_get(w, nx, y - 1, nz) == BLOCK_RED_DUST)
            ny = y - 1; /* down a step */
        if (ny < 0)
            continue;
        out[n][0] = nx;
        out[n][1] = ny;
        out[n][2] = nz;
        n++;
    }
    return n;
}
