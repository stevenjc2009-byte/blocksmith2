#include "hopper.h"

#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "circuit.h"
#include "furnace.h"
#include "item.h"
#include "shape_world.h"
#include "tool.h"

/* BUILD-6: hoppers, droppers and note blocks (hopper.h). */

static int dy_of(int f)
{
    return (f == FACE_POS_Y) - (f == FACE_NEG_Y);
}

static int facing(int s)
{
    int f = s & BLD_FACING;

    return f < FACE_COUNT ? f : FACE_NEG_Y;
}

int hopper_place_state(int face)
{
    int into = face ^ 1; /* the face's own block, back across it */

    return into == FACE_POS_Y || into == FACE_NEG_Y || into < 0 || into >= FACE_COUNT ? FACE_NEG_Y : into;
}

bool hopper_holds(int b)
{
    return block_holds(b) && b != BLOCK_ENCHANT_TABLE;
}

bool hopper_move(Box *from, int s, Box *to, int only)
{
    int id = from->block[s], i, max = item_count_max(id), lo = only >= 0 ? only : 0,
        hi = only >= 0 ? only + 1 : BOX_SLOTS;

    if (id == BLOCK_AIR || from->count[s] <= 0)
        return false;
    if (tool_is(id)) { /* a tool goes whole, into an empty slot */
        for (i = lo; i < hi; i++)
            if (to->block[i] == BLOCK_AIR) {
                to->block[i] = id;
                to->count[i] = from->count[s];
                from->block[s] = BLOCK_AIR;
                from->count[s] = 0;
                return true;
            }
        return false;
    }
    for (i = lo; i < hi && !(to->block[i] == id && to->count[i] < max); i++)
        ;
    if (i == hi)
        for (i = lo; i < hi && to->block[i] != BLOCK_AIR; i++)
            ;
    if (i == hi)
        return false;
    to->block[i] = id;
    to->count[i]++;
    if (--from->count[s] <= 0) {
        from->block[s] = BLOCK_AIR;
        from->count[s] = 0;
    }
    return true;
}

/* One thing of from into to, a block tb at to's place given from face:
 * from above into a furnace's cooking, from the side into its fuel. */
static bool give_one(Box *from, Box *to, int tb, bool from_above)
{
    int s;

    for (s = 0; s < BOX_SLOTS; s++) {
        if (from->block[s] == BLOCK_AIR)
            continue;
        if (block_is_furnace(tb)) {
            if (from_above ? hopper_move(from, s, to, FURNACE_IN)
                           : furnace_fuel_ms(from->block[s]) > 0 && hopper_move(from, s, to, FURNACE_FUEL))
                return true;
        } else if (hopper_move(from, s, to, -1)) {
            return true;
        }
    }
    return false;
}

/* A hopper's Box at (x, y, z) ready to move again, made if it had none:
 * NULL if it is busy, locked or there is no room for a Box. */
static Box *ready(World *w, int x, int y, int z, bool *made)
{
    Box *b = box_at(&w->boxes, x, y, z);

    *made = b == NULL;
    if ((b != NULL && b->cook > 0) || circuit_powered(w, x, y, z))
        return NULL;
    return b != NULL ? b : box_get(&w->boxes, x, y, z);
}

/* The Box at t, made empty if it had none (*made set); NULL if no room. */
static Box *box_there(World *w, const int t[3], bool *made)
{
    *made = box_at(&w->boxes, t[0], t[1], t[2]) == NULL;
    return box_get(&w->boxes, t[0], t[1], t[2]);
}

/* A Box made for nothing (nothing went in) let go again. */
static void unmade(Box *b, bool made)
{
    if (b != NULL && made && box_empty(b))
        box_free(b);
}

int hopper_tick(World *w, int ms)
{
    int i, moved = 0;

    for (i = 0; i < BOX_MAX; i++) { /* the clocks */
        Box *b = &w->boxes.box[i];

        if (b->used && world_get(w, b->x, b->y, b->z) == BLOCK_HOPPER && b->cook > 0)
            b->cook = b->cook > ms ? b->cook - ms : 0;
    }
    for (i = 0; i < BOX_MAX; i++) { /* the hoppers give on */
        Box *b = &w->boxes.box[i], *to;
        int s, f, t[3], tb;
        bool made;

        if (!b->used || box_empty(b) || world_get(w, b->x, b->y, b->z) != BLOCK_HOPPER || b->cook > 0 ||
            circuit_powered(w, b->x, b->y, b->z))
            continue;
        s = world_shape_state(w, b->x, b->y, b->z);
        f = facing(s);
        t[0] = b->x + block_face_dx(f);
        t[1] = b->y + dy_of(f);
        t[2] = b->z + block_face_dz(f);
        tb = world_get(w, t[0], t[1], t[2]);
        if (!hopper_holds(tb) || (to = box_there(w, t, &made)) == NULL)
            continue;
        if (give_one(b, to, tb, f == FACE_NEG_Y)) {
            moved++;
            b->cook = HOPPER_MS;
            if (tb == BLOCK_HOPPER && to->cook <= 0)
                to->cook = HOPPER_MS; /* it waits its turn before giving on */
        }
        unmade(to, made);
    }
    for (i = 0; i < BOX_MAX; i++) { /* hoppers take from above */
        Box *b = &w->boxes.box[i], *h;
        int bb = b->used ? world_get(w, b->x, b->y, b->z) : BLOCK_AIR, s;
        bool made;

        if (!b->used || bb == BLOCK_HOPPER || !hopper_holds(bb) || box_empty(b) ||
            world_get(w, b->x, b->y - 1, b->z) != BLOCK_HOPPER || (h = ready(w, b->x, b->y - 1, b->z, &made)) == NULL)
            continue;
        for (s = block_is_furnace(bb) ? FURNACE_OUT : 0; s < BOX_SLOTS; s++)
            if (b->block[s] != BLOCK_AIR && hopper_move(b, s, h, -1)) {
                moved++;
                h->cook = HOPPER_MS;
                break;
            }
        unmade(h, made); /* (a furnace gives only what it cooked) */
    }
    return moved;
}

int dropper_fire(World *w, int x, int y, int z, int *id, int *n, int at[3])
{
    Box *b = box_at(&w->boxes, x, y, z), *to;
    int f = facing(world_shape_state(w, x, y, z)), t[3], tb, s;

    if (b == NULL)
        return 0;
    for (s = 0; s < BOX_SLOTS && b->block[s] == BLOCK_AIR; s++)
        ;
    if (s == BOX_SLOTS)
        return 0;
    t[0] = x + block_face_dx(f);
    t[1] = y + dy_of(f);
    t[2] = z + block_face_dz(f);
    tb = world_get(w, t[0], t[1], t[2]);
    if (hopper_holds(tb)) {
        bool made;

        to = box_there(w, t, &made);
        if (to == NULL || !give_one(b, to, tb, f == FACE_NEG_Y)) {
            unmade(to, made);
            return 0;
        }
        return 1;
    }
    if (block_solid(tb))
        return 0;
    at[0] = t[0];
    at[1] = t[1];
    at[2] = t[2];
    *id = b->block[s];
    *n = tool_is(*id) ? b->count[s] : 1;
    if ((b->count[s] -= *n) <= 0) {
        b->block[s] = BLOCK_AIR;
        b->count[s] = 0;
    }
    return 2;
}

int hopper_tile(int b, int s, int face)
{
    (void)b;
    return face == (s & BLD_FACING) ? TILE_DROPPER_FRONT : TILE_COBBLE;
}

int note_tapped(int s)
{
    int n = s & NOTE_PITCH;

    return n >= NOTE_TOP ? 0 : n + 1;
}

float note_rate(int n)
{
    if (n < 0)
        n = 0;
    if (n > NOTE_TOP)
        n = NOTE_TOP;
    return powf(2.0f, (float)(n - 12) / 12.0f);
}

float note_heard(float dist)
{
    return dist >= NOTE_NEAR ? 0.0f : dist <= 0.0f ? 1.0f : 1.0f - dist / NOTE_NEAR;
}
