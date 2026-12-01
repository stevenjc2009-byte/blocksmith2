#include <math.h>
#include <stddef.h>

#include "player.h"

#include "block.h"
#include "shape.h"
#include "shape_world.h"
#include "water.h"

/* Touching is not overlapping: a box face exactly on a block face, or a
 * float rounding hair past it, does not count as inside the block. */
#define EPS 1e-4f
/* Longest move in one piece: under half a block, so no piece can carry the
 * box from one side of a block to the other. */
#define PIECE 0.45f

static int down(float v)
{
    return (int)floorf(v);
}

bool player_solid(const World *w, int x, int y, int z)
{
    int b;

    if (y < 0)
        return true;
    if (y >= WORLD_HEIGHT)
        return false;
    if (world_chunk(w, block_to_chunk(x), block_to_chunk(z)) == NULL)
        return true; /* not loaded: a wall */
    b = world_get(w, x, y, z);
    return block_solid(b) || block_door_shut(b) || block_is_bed(b); /* row 5-10: a shut door, a bed, fill the cell */
}

/* The boxes of cell (i, j, k) the body meets, in world units: a shaped
 * block's (shp-: shape_boxes(), a fence's reaching into the cell above),
 * the whole cell for anything else player_solid(), else none. */
static int cell_boxes(const World *w, int i, int j, int k, ShapeBox out[SHAPE_BOXES_MAX])
{
    int b = j >= 0 && j < WORLD_HEIGHT ? world_get(w, i, j, k) : BLOCK_AIR, n, m, a;
    float at[3] = { (float)i, (float)j, (float)k };

    if (shape_kind(b) == SHAPE_NONE || world_chunk(w, block_to_chunk(i), block_to_chunk(k)) == NULL) {
        if (!player_solid(w, i, j, k))
            return 0;
        for (a = 0; a < 3; a++) {
            out[0].lo[a] = at[a];
            out[0].hi[a] = at[a] + 1.0f;
        }
        return 1;
    }
    n = shape_boxes(b, world_shape_state(w, i, j, k), world_shape_links(w, i, j, k), out);
    for (m = 0; m < n; m++)
        for (a = 0; a < 3; a++) {
            out[m].lo[a] += at[a];
            out[m].hi[a] += at[a];
        }
    return n;
}

/* Does the box from lo to hi overlap a solid one? If so and edge is not
 * NULL, *edge is how far along axis a move that way (dir +1 or -1) can go:
 * the nearest face of what it overlaps, seen from where it came. One cell
 * lower is looked at too, for a fence's top half. */
static bool box_hits(const World *w, const float lo[3], const float hi[3], int axis, int dir, float *edge)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    bool hit = false;
    int i, j, k, n, m, a;

    for (j = down(lo[1] + EPS) - 1; j <= down(hi[1] - EPS); j++)
        for (k = down(lo[2] + EPS); k <= down(hi[2] - EPS); k++)
            for (i = down(lo[0] + EPS); i <= down(hi[0] - EPS); i++) {
                n = cell_boxes(w, i, j, k, b);
                for (m = 0; m < n; m++) {
                    for (a = 0; a < 3; a++)
                        if (b[m].lo[a] >= hi[a] - EPS || b[m].hi[a] <= lo[a] + EPS)
                            break;
                    if (a < 3)
                        continue; /* apart, or only touching */
                    if (edge == NULL)
                        return true;
                    if (!hit || (dir > 0 ? b[m].lo[axis] < *edge : b[m].hi[axis] > *edge))
                        *edge = dir > 0 ? b[m].lo[axis] : b[m].hi[axis];
                    hit = true;
                }
            }
    return hit;
}

/* Does the body standing at (x, y, z) overlap anything solid? With edge,
 * as box_hits(). */
static bool body_hits(const World *w, float x, float y, float z, int axis, int dir, float *edge)
{
    float lo[3] = { x - PLAYER_HALF, y, z - PLAYER_HALF };
    float hi[3] = { x + PLAYER_HALF, y + PLAYER_HEIGHT, z + PLAYER_HALF };

    return box_hits(w, lo, hi, axis, dir, edge);
}

bool player_fits(const World *w, float x, float y, float z)
{
    return !body_hits(w, x, y, z, 0, 0, NULL);
}

void player_spawn(Player *p, const World *w, int x, int z)
{
    int y = WORLD_HEIGHT - 1;

    while (y >= 0 && !block_solid(world_get(w, x, y, z)))
        y--;
    p->x = (float)x + 0.5f;
    p->y = (float)(y + 1);
    p->z = (float)z + 0.5f;
    p->vy = 0.0f;
    p->on_ground = false;
}

/* Each move is less than a block, from a spot where the box fits, so
 * whatever it now hits its leading face just went into: stop the box
 * flush against the nearest such face (a whole block's, or shp-: a slab's
 * top or a stair's step). */
static void move_y(Player *p, const World *w, float d)
{
    float y = p->y + d, edge = 0.0f;

    if (!body_hits(w, p->x, y, p->z, 1, d > 0.0f ? 1 : -1, &edge)) {
        p->y = y;
        return;
    }
    if (d < 0.0f) {
        p->y = edge;
        p->on_ground = true;
    } else {
        p->y = edge - PLAYER_HEIGHT;
    }
    p->vy = 0.0f;
}

/* True if a block stopped the move. */
static bool move_x(Player *p, const World *w, float d)
{
    float x = p->x + d, edge = 0.0f;

    if (!body_hits(w, x, p->y, p->z, 0, d > 0.0f ? 1 : -1, &edge)) {
        p->x = x;
        return false;
    }
    p->x = d > 0.0f ? edge - PLAYER_HALF : edge + PLAYER_HALF;
    return true;
}

static bool move_z(Player *p, const World *w, float d)
{
    float z = p->z + d, edge = 0.0f;

    if (!body_hits(w, p->x, p->y, z, 2, d > 0.0f ? 1 : -1, &edge)) {
        p->z = z;
        return false;
    }
    p->z = d > 0.0f ? edge - PLAYER_HALF : edge + PLAYER_HALF;
    return true;
}

static bool is_water(const World *w, int x, int y, int z)
{
    return y >= 0 && y < WORLD_HEIGHT && block_is_water(world_get(w, x, y, z));
}

bool player_in_water(const World *w, const Player *p, float *surface)
{
    int x = down(p->x), z = down(p->z), y = down(p->y + EPS);

    if (!is_water(w, x, y, z))
        return false;
    while (is_water(w, x, y + 1, z))
        y++;
    if (surface != NULL) {
        /* Row 4-04: thinner flowing water floats the body lower, by as
         * much as its drawn top is under still water's. */
        float h = water_height(world_get(w, x, y, z));

        *surface = (float)(y + 1) - (h < WATER_TOP ? WATER_TOP - h : 0.0f);
    }
    return true;
}

bool player_on_ladder(const World *w, const Player *p)
{
    int x = down(p->x), y = down(p->y + EPS), z = down(p->z), k;

    /* The feet's cell or the one above: a ladder hung at head height is
     * reached too, with no jump button to get the feet onto it. */
    for (k = 0; k < 2; k++, y++)
        if (y >= 0 && y < WORLD_HEIGHT && block_is_ladder(world_get(w, x, y, z)))
            return true;
    return false;
}

/* In water the up speed eases toward a pull to the float height (slow and
 * capped, so it neither jerks nor bobs), and gravity is not used. A fast
 * climb (the kick) is left alone, falling under gravity as on land. */
static void swim_speed(Player *p, float surface, float dt)
{
    float want = (surface - PLAYER_SWIM_LINE - p->y) * PLAYER_SWIM_PULL;
    float k = PLAYER_SWIM_EASE * dt;

    if (p->vy > PLAYER_SWIM_MAX) {
        p->vy -= PLAYER_GRAVITY * dt;
        return;
    }
    if (want > PLAYER_SWIM_MAX)
        want = PLAYER_SWIM_MAX;
    if (want < -PLAYER_SWIM_MAX)
        want = -PLAYER_SWIM_MAX;
    if (k > 1.0f)
        k = 1.0f;
    p->vy += (want - p->vy) * k;
}

static float bigger(float a, float b)
{
    return a > b ? a : b;
}

void player_step(Player *p, const World *w, float vx, float vz, float dt)
{
    float dx = vx * dt, dz = vz * dt, dy;
    bool hit_x = false, hit_z = false;
    float surface = 0.0f;
    bool wet = player_in_water(w, p, &surface);
    int n, i;

    if (wet) {
        float fx, fz;

        dx *= PLAYER_SWIM_SCALE;
        dz *= PLAYER_SWIM_SCALE;
        /* Row 4-04: the current at the feet carries the body along. */
        water_current(w, down(p->x), down(p->y + EPS), down(p->z), &fx, &fz);
        dx += fx * PLAYER_CURRENT * dt;
        dz += fz * PLAYER_CURRENT * dt;
        swim_speed(p, surface, dt);
    } else if (player_on_ladder(w, p)) { /* row 5-10: climb, or slide down */
        if ((dx != 0.0f || dz != 0.0f) && !player_fits(w, p->x + dx, p->y, p->z + dz)) {
            p->vy = PLAYER_CLIMB_SPEED;
        } else {
            p->vy -= PLAYER_GRAVITY * dt;
            if (p->vy < -PLAYER_LADDER_SLIDE)
                p->vy = -PLAYER_LADDER_SLIDE;
        }
    } else {
        p->vy -= PLAYER_GRAVITY * dt;
    }
    if (p->vy < -PLAYER_FALL_MAX)
        p->vy = -PLAYER_FALL_MAX;
    dy = p->vy * dt;
    n = (int)(bigger(fabsf(dy), bigger(fabsf(dx), fabsf(dz))) / PIECE) + 1;
    p->on_ground = false;
    for (i = 0; i < n; i++) {
        move_y(p, w, dy / n);
        hit_x |= move_x(p, w, dx / n);
        hit_z |= move_z(p, w, dz / n);
    }

    /* Swimming into a bank one block above the water: kick up and out. A
     * higher wall leaves no room at that height, so it stops the swimmer. */
    if (wet && (hit_x || hit_z) && p->vy <= PLAYER_SWIM_MAX &&
        player_fits(w, p->x, surface + 1.0f, p->z) &&
        player_fits(w, p->x + (hit_x ? dx : 0.0f), surface + 1.0f, p->z + (hit_z ? dz : 0.0f))) {
        p->vy = PLAYER_SWIM_KICK;
        return;
    }

    /* Walked into something while standing: if it is one block high (the
     * spot ahead fits one block up) and there is room to rise here, hop. */
    if (!wet && p->on_ground && (hit_x || hit_z) &&
        player_fits(w, p->x, p->y + 1.0f, p->z) &&
        player_fits(w, p->x + (hit_x ? dx : 0.0f), p->y + 1.0f, p->z + (hit_z ? dz : 0.0f)))
        p->vy = PLAYER_HOP_SPEED;
}
