#include "piston.h"

#include <math.h>

#include "blocktex.h"
#include "deco.h"
#include "shape_world.h"

/* BUILD-5: pistons (piston.h). */

static int face_of(int s)
{
    int f = s & PISTON_FACING;

    return f < FACE_COUNT ? f : FACE_POS_Y;
}

static int dy_of(int f)
{
    return (f == FACE_POS_Y) - (f == FACE_NEG_Y);
}

static void step(int f, int i, const int at[3], int out[3])
{
    out[0] = at[0] + i * block_face_dx(f);
    out[1] = at[1] + i * dy_of(f);
    out[2] = at[2] + i * block_face_dz(f);
}

/* A cell a piston may change: in the world, over the bottom layer, its
 * chunk loaded. */
static bool cell_ok(const World *w, const int c[3])
{
    return c[1] > 0 && c[1] < WORLD_HEIGHT &&
           world_chunk(w, block_to_chunk(c[0]), block_to_chunk(c[2])) != NULL;
}

/* Room for a pushed block: air, water, or a plant it crushes. */
static bool room(int b)
{
    return b == BLOCK_AIR || block_is_water(b) || (block_is_plant(b) && !block_solid(b));
}

int piston_place_state(float yaw, float pitch)
{
    static const int k_front[4] = { FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z, FACE_POS_X }; /* looking north, east, south, west */

    if (pitch < -PISTON_STEEP)
        return FACE_POS_Y;
    if (pitch > PISTON_STEEP)
        return FACE_NEG_Y;
    return k_front[(int)floorf(yaw / 1.5707963f + 0.5f) & 3];
}

bool piston_movable(int b, int s)
{
    if (!block_solid(b) || block_holds(b) || block_is_sign(b) || block_is_door(b) || block_is_bed(b) ||
        block_is_lava(b) || b == BLOCK_OBSIDIAN || piston_is_head(b) || deco_is(b)) /* BUILD-4: a frame's Box stays */
        return false;
    return !(piston_is_base(b) && (s & PISTON_OUT));
}

static void note(int32_t moved[PISTON_MOVED_MAX][3], int *n, const int c[3])
{
    moved[*n][0] = c[0];
    moved[*n][1] = c[1];
    moved[*n][2] = c[2];
    (*n)++;
}

static int head_of(int base)
{
    return base == BLOCK_STICKY_PISTON ? BLOCK_STICKY_HEAD : BLOCK_PISTON_HEAD;
}

/* Is there base's own head in front of it, at c? */
static bool head_at(const World *w, int base, int f, const int c[3])
{
    return world_get(w, c[0], c[1], c[2]) == head_of(base) && face_of(world_shape_state(w, c[0], c[1], c[2])) == f;
}

static int extend(World *w, const int at[3], int b, int s, int32_t moved[PISTON_MOVED_MAX][3])
{
    int f = face_of(s), n = 0, i, k = 0, c[3], to[3];

    for (;;) { /* the blocks in the way, up to the first room */
        int cb;

        step(f, n + 1, at, c);
        if (!cell_ok(w, c))
            return 0;
        cb = world_get(w, c[0], c[1], c[2]);
        if (room(cb))
            break;
        if (n == PISTON_PUSH_MAX || !piston_movable(cb, world_shape_state(w, c[0], c[1], c[2])))
            return 0;
        n++;
    }
    if (world_get(w, c[0], c[1], c[2]) != BLOCK_AIR && !block_is_water(world_get(w, c[0], c[1], c[2])))
        world_break(w, c[0], c[1], c[2]); /* a plant crushed */
    for (i = n; i >= 1; i--) { /* the far one first */
        step(f, i, at, c);
        step(f, i + 1, at, to);
        world_set_shape(w, to[0], to[1], to[2], world_get(w, c[0], c[1], c[2]),
                        world_shape_state(w, c[0], c[1], c[2]));
        note(moved, &k, to);
    }
    world_set_shape(w, at[0], at[1], at[2], b, s | PISTON_OUT);
    note(moved, &k, at);
    step(f, 1, at, c);
    world_set_shape(w, c[0], c[1], c[2], head_of(b), f);
    note(moved, &k, c);
    return k;
}

static int retract(World *w, const int at[3], int b, int s, int32_t moved[PISTON_MOVED_MAX][3])
{
    int f = face_of(s), k = 0, c1[3], c2[3];

    world_set_shape(w, at[0], at[1], at[2], b, s & ~PISTON_OUT);
    note(moved, &k, at);
    step(f, 1, at, c1);
    if (!cell_ok(w, c1) || !head_at(w, b, f, c1))
        return k; /* its head went some other way */
    note(moved, &k, c1);
    step(f, 2, at, c2);
    if (b == BLOCK_STICKY_PISTON && cell_ok(w, c2)) {
        int pb = world_get(w, c2[0], c2[1], c2[2]), ps = world_shape_state(w, c2[0], c2[1], c2[2]);

        if (piston_movable(pb, ps)) { /* pulled into the head's cell */
            world_break(w, c2[0], c2[1], c2[2]);
            world_set_shape(w, c1[0], c1[1], c1[2], pb, ps);
            note(moved, &k, c2);
            return k;
        }
    }
    world_break(w, c1[0], c1[1], c1[2]);
    return k;
}

int piston_update(World *w, int x, int y, int z, bool powered, int32_t moved[PISTON_MOVED_MAX][3])
{
    int at[3] = { x, y, z }, c[3], b = world_get(w, x, y, z), s = world_shape_state(w, x, y, z);
    bool out = (s & PISTON_OUT) != 0;

    if (!piston_is_base(b))
        return 0;
    step(face_of(s), 1, at, c);
    if (out && (!powered || !cell_ok(w, c) || !head_at(w, b, face_of(s), c)))
        return retract(w, at, b, s, moved); /* or its head went: out no more */
    return powered && !out ? extend(w, at, b, s, moved) : 0;
}

void piston_broke(World *w, int x, int y, int z, int b, int s)
{
    int at[3] = { x, y, z }, f = face_of(s), c[3];

    if (piston_is_base(b) && (s & PISTON_OUT)) {
        step(f, 1, at, c);
        if (head_at(w, b, f, c))
            world_break(w, c[0], c[1], c[2]);
    } else if (piston_is_head(b)) {
        int base = b == BLOCK_STICKY_HEAD ? BLOCK_STICKY_PISTON : BLOCK_PISTON;

        step(f, -1, at, c);
        if (world_get(w, c[0], c[1], c[2]) == base && (world_shape_state(w, c[0], c[1], c[2]) & PISTON_OUT) &&
            face_of(world_shape_state(w, c[0], c[1], c[2])) == f)
            world_break(w, c[0], c[1], c[2]);
    }
}

int piston_tile(int b, int s, int face)
{
    int f = face_of(s);
    bool sticky = b == BLOCK_STICKY_PISTON || b == BLOCK_STICKY_HEAD;

    if (piston_is_head(b))
        return face == f ? (sticky ? TILE_STICKY_FRONT : TILE_PISTON_FRONT) : TILE_PISTON_ARM;
    if (face == f)
        return (s & PISTON_OUT) ? TILE_PISTON_INNER : sticky ? TILE_STICKY_FRONT : TILE_PISTON_FRONT;
    return face == (f ^ 1) ? TILE_PISTON_BACK : TILE_PISTON_SIDE;
}

int piston_head_boxes(int s, ShapeBox out[2])
{
    int f = face_of(s), a = f / 2, i;
    bool pos = f % 2 == 0;

    for (i = 0; i < 3; i++) {
        out[0].lo[i] = 0.0f;
        out[0].hi[i] = 1.0f;
        out[1].lo[i] = 6.0f / 16.0f;
        out[1].hi[i] = 10.0f / 16.0f;
    }
    out[0].lo[a] = pos ? 12.0f / 16.0f : 0.0f; /* the plate */
    out[0].hi[a] = pos ? 1.0f : 4.0f / 16.0f;
    out[1].lo[a] = pos ? 0.0f : 4.0f / 16.0f; /* the arm */
    out[1].hi[a] = pos ? 12.0f / 16.0f : 1.0f;
    return 2;
}

void piston_spin_uv(MeshVertex *v, int n, int tile, int s, int face, float x, float y, float z)
{
    int f = face_of(s), i;
    float uv[4], up[3], nr[3], rt[3];

    if (f / 2 == face / 2)
        return; /* the front or the back */
    up[0] = (float)block_face_dx(f);
    up[1] = (float)dy_of(f);
    up[2] = (float)block_face_dz(f);
    nr[0] = (float)block_face_dx(face);
    nr[1] = (float)dy_of(face);
    nr[2] = (float)block_face_dz(face);
    rt[0] = up[1] * nr[2] - up[2] * nr[1]; /* right, seen from outside: up x out */
    rt[1] = up[2] * nr[0] - up[0] * nr[2];
    rt[2] = up[0] * nr[1] - up[1] * nr[0];
    blocktex_tile_uv(tile, uv);
    for (i = 0; i < n; i++) {
        float p[3] = { v[i].x - x - 0.5f, v[i].y - y - 0.5f, v[i].z - z - 0.5f };
        float fu = p[0] * rt[0] + p[1] * rt[1] + p[2] * rt[2] + 0.5f;
        float fv = p[0] * up[0] + p[1] * up[1] + p[2] * up[2] + 0.5f;

        v[i].u = uv[0] + fu * (uv[2] - uv[0]);
        v[i].v = uv[1] + fv * (uv[3] - uv[1]);
    }
}
