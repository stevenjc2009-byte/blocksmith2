#include "circuit.h"

#include <string.h>

#include "block.h"
#include "chunk.h"
#include "circ.h"
#include "hopper.h"
#include "piston.h"
#include "shape_world.h"
#include "world_coords.h"

/* circ-: the circuits running (circuit.h): the queue, as water_flow.c's,
 * the list of parts to turn later, and each cell's turn. */

_Static_assert((CIRC_QUEUE & (CIRC_QUEUE - 1)) == 0, "queue size a power of two");
_Static_assert((CIRC_HASH & (CIRC_HASH - 1)) == 0, "table size a power of two");
_Static_assert(CIRC_HASH >= 2 * CIRC_QUEUE && CIRC_QUEUE < 65535, "table room for every waiting cell");

#define QMASK (CIRC_QUEUE - 1)
#define HMASK (CIRC_HASH - 1)


/* A circuit cell, a part or a lamp (the ore is only a block). */
static bool live(int b)
{
    return (b >= BLOCK_RED_DUST && b <= BLOCK_CIRC_LAST) || piston_is_base(b) || /* BUILD-5 */
           b == BLOCK_DROPPER || b == BLOCK_NOTE_BLOCK; /* BUILD-6 */
}

static unsigned home(int x, int y, int z, unsigned mask)
{
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u;

    h ^= h >> 15;
    return h & mask;
}

static bool same(const CircCell *c, int x, int y, int z)
{
    return c->x == x && c->y == y && c->z == z;
}

/* The table slot holding cell (x, y, z), or the empty slot it would take. */
static unsigned slot_of(const Circuits *c, int x, int y, int z, bool *found)
{
    unsigned s = home(x, y, z, HMASK);

    while (c->hash[s] != 0) {
        if (same(&c->queue[c->hash[s] - 1], x, y, z)) {
            *found = true;
            return s;
        }
        s = (s + 1) & HMASK;
    }
    *found = false;
    return s;
}

/* Empty table slot s, moving later entries of its run back into the gap
 * (linear probing's deletion, as water_flow.c's). */
static void unhash(Circuits *c, unsigned s)
{
    unsigned j = s;

    for (;;) {
        const CircCell *q;

        j = (j + 1) & HMASK;
        if (c->hash[j] == 0)
            break;
        q = &c->queue[c->hash[j] - 1];
        if (((j - home(q->x, q->y, q->z, HMASK)) & HMASK) >= ((j - s) & HMASK)) {
            c->hash[s] = c->hash[j];
            s = j;
        }
    }
    c->hash[s] = 0;
}

static bool push(Circuits *c, int x, int y, int z, uint32_t due)
{
    bool found;
    unsigned s = slot_of(c, x, y, z, &found);
    int i;

    if (found)
        return true; /* already waiting: keeps its place */
    if (c->count == CIRC_QUEUE) {
        c->dropped++;
        return false;
    }
    i = (c->head + c->count) & QMASK;
    c->queue[i].x = x;
    c->queue[i].y = (int16_t)y;
    c->queue[i].z = z;
    c->queue[i].due = due;
    c->hash[s] = (uint16_t)(i + 1);
    c->count++;
    return true;
}

static CircCell pop(Circuits *c)
{
    CircCell q = c->queue[c->head];
    bool found;
    unsigned s = slot_of(c, q.x, q.y, q.z, &found);

    if (found)
        unhash(c, s);
    c->head = (c->head + 1) & QMASK;
    c->count--;
    return q;
}

bool circuit_add(Circuits *c, int x, int y, int z)
{
    return push(c, x, y, z, c->tick + 1);
}

/* Put the part at (x, y, z) on the list to turn after ticks (once). */
static void later(Circuits *c, int x, int y, int z, int ticks)
{
    int i;

    for (i = 0; i < c->sched_n; i++)
        if (same(&c->sched[i], x, y, z))
            return;
    if (c->sched_n == CIRC_SCHED_MAX) {
        c->dropped++;
        return;
    }
    c->sched[c->sched_n].x = x;
    c->sched[c->sched_n].y = (int16_t)y;
    c->sched[c->sched_n].z = z;
    c->sched[c->sched_n].due = c->tick + (uint32_t)ticks;
    c->sched_n++;
}

static bool *has(Circuits *c, int x, int z)
{
    return &c->has[world_slot(block_to_chunk(z))][world_slot(block_to_chunk(x))];
}

/* World cell (x, y, z) changed: wake the circuit cells round it. */
static void on_set(void *ctx, const World *w, int x, int y, int z)
{
    Circuits *c = (Circuits *)ctx;
    int dx, dy, dz, b = world_get(w, x, y, z);

    if (c->prev && c->prev->set)
        c->prev->set(c->prev->ctx, w, x, y, z);
    if (live(b))
        *has(c, x, z) = true;
    if (!*has(c, x - CIRC_WAKE, z - CIRC_WAKE) && !*has(c, x + CIRC_WAKE, z - CIRC_WAKE) &&
        !*has(c, x - CIRC_WAKE, z + CIRC_WAKE) && !*has(c, x + CIRC_WAKE, z + CIRC_WAKE))
        return; /* no circuit near: the most changes */
    for (dy = -CIRC_WAKE; dy <= CIRC_WAKE; dy++)
        for (dz = -CIRC_WAKE; dz <= CIRC_WAKE; dz++)
            for (dx = -CIRC_WAKE; dx <= CIRC_WAKE; dx++) {
                int n, ny = y + dy;

                if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) + (dz < 0 ? -dz : dz) > CIRC_WAKE ||
                    ny < 0 || ny >= WORLD_HEIGHT)
                    continue;
                n = world_get(w, x + dx, ny, z + dz);
                if ((live(n) && !(c->quiet && n == BLOCK_RED_DUST)) || block_is_door(n))
                    push(c, x + dx, ny, z + dz, c->tick + 1);
            }
}

/* Chunk (cx, cz) loaded: wake every circuit cell in it. */
static void on_load(void *ctx, const World *w, int cx, int cz)
{
    Circuits *c = (Circuits *)ctx;
    const Chunk *ch = world_chunk(w, cx, cz);
    bool any = false;
    int x, y, z;

    if (c->prev && c->prev->load)
        c->prev->load(c->prev->ctx, w, cx, cz);
    if (ch == NULL)
        return;
    for (y = 1; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                if (live(ch->blocks[y][z][x])) {
                    any = true;
                    push(c, cx * CHUNK_SIZE + x, y, cz * CHUNK_SIZE + z, c->tick + 1);
                }
    c->has[world_slot(cz)][world_slot(cx)] = any;
}

void circuit_attach(Circuits *c, World *w)
{
    memset(c, 0, sizeof *c);
    c->prev = w->watch;
    c->watch.set = on_set;
    c->watch.load = on_load;
    c->watch.ctx = c;
    world_set_watch(w, &c->watch);
}

/* Make (x, y, z) block b in state s, noting it for the meshes (a lamp's
 * light too). */
static void put(Circuits *c, World *w, int x, int y, int z, int b, int s)
{
    int old = world_get(w, x, y, z);

    if (old == b && world_shape_state(w, x, y, z) == s)
        return;
    if (c->changed_n < CIRC_CHANGES) {
        WaterFlowChange *ch = &c->changed[c->changed_n++];

        ch->x = x;
        ch->y = (int16_t)y;
        ch->z = z;
        ch->torch = block_is_lamp(old) && old != b; /* its light came or went */
        ch->plant = true; /* the parts are in the solid mesh */
        ch->sky = false;
    }
    world_set_shape(w, x, y, z, b, s);
}

/* The dust joined to (x, y, z) given its power (circuit_net()), written
 * quiet: the dust is all worked out, so it wakes only what it powers. */
static void dust_turn(Circuits *c, World *w, int x, int y, int z)
{
    static int32_t pos[CIRC_NET_MAX][3];
    static uint8_t power[CIRC_NET_MAX];
    int n = circuit_net(w, x, y, z, pos, power), i;

    c->quiet = true;
    for (i = 0; i < n; i++)
        put(c, w, pos[i][0], pos[i][1], pos[i][2], BLOCK_RED_DUST, power[i]);
    c->quiet = false;
}

/* A door opens when power comes to either half, shuts when it goes; a
 * door still powered or still not stays as the player left it. */
static void door_turn(Circuits *c, World *w, int x, int y, int z)
{
    int low = block_door_upper(world_get(w, x, y, z)) ? y - 1 : y;
    int lb = world_get(w, x, low, z), ub = world_get(w, x, low + 1, z), s = world_shape_state(w, x, low, z);
    bool on = circuit_powered(w, x, low, z) || circuit_powered(w, x, low + 1, z);

    if (!block_is_door(lb) || block_door_upper(lb) || on == ((s & CIRC_DOOR_POWERED) != 0))
        return;
    put(c, w, x, low, z, block_door_with_open(lb, on), on ? s | CIRC_DOOR_POWERED : s & ~CIRC_DOOR_POWERED);
    if (ub == block_door_other(lb))
        put(c, w, x, low + 1, z, block_door_with_open(ub, on), 0);
}

/* BUILD-5: a piston pushes out when powered, draws back when not; the
 * cells it moved are noted for the meshes and the light, as fire's. */
static void piston_turn(Circuits *c, World *w, int x, int y, int z)
{
    static int32_t moved[PISTON_MOVED_MAX][3];
    int n = piston_update(w, x, y, z, circuit_powered(w, x, y, z), moved), i;

    for (i = 0; i < n && c->changed_n < CIRC_CHANGES; i++) {
        WaterFlowChange *ch = &c->changed[c->changed_n++];

        ch->x = moved[i][0];
        ch->y = (int16_t)moved[i][1];
        ch->z = moved[i][2];
        ch->torch = ch->plant = ch->sky = true; /* whole meshes, and the light again */
    }
}

/* What CIRC_ON a red torch (out) or a repeater (giving) should have. */
static bool wants_on(const World *w, int b, int x, int y, int z)
{
    return b == BLOCK_RED_TORCH ? circuit_torch_out(w, x, y, z) : circuit_repeater_in(w, x, y, z);
}

static void turn(Circuits *c, World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), s = world_shape_state(w, x, y, z);

    if (b == BLOCK_RED_DUST)
        dust_turn(c, w, x, y, z);
    else if (block_is_lamp(b))
        put(c, w, x, y, z, circuit_powered(w, x, y, z) ? BLOCK_LAMP_LIT : BLOCK_LAMP, 0);
    else if (block_is_door(b))
        door_turn(c, w, x, y, z);
    else if (piston_is_base(b))
        piston_turn(c, w, x, y, z);
    else if (b == BLOCK_DROPPER || b == BLOCK_NOTE_BLOCK)
        circuit_build_turn(c, w, x, y, z); /* BUILD-6 */
    else if (b == BLOCK_BUTTON && (s & CIRC_ON))
        later(c, x, y, z, CIRC_BUTTON_TICKS); /* let go in a second */
    else if ((b == BLOCK_RED_TORCH || b == BLOCK_REPEATER) && wants_on(w, b, x, y, z) != ((s & CIRC_ON) != 0))
        later(c, x, y, z, b == BLOCK_REPEATER ? circ_delay(s) : CIRC_TORCH_TICKS);
}

/* A part's tick has come: a button let go, a torch or a repeater turned
 * if it still should. */
static void fire(Circuits *c, World *w, const CircCell *q)
{
    int b = world_get(w, q->x, q->y, q->z), s = world_shape_state(w, q->x, q->y, q->z);

    if (b == BLOCK_BUTTON)
        put(c, w, q->x, q->y, q->z, b, s & ~CIRC_ON);
    else if (b == BLOCK_RED_TORCH || b == BLOCK_REPEATER)
        put(c, w, q->x, q->y, q->z, b, wants_on(w, b, q->x, q->y, q->z) ? s | CIRC_ON : s & ~CIRC_ON);
}

int circuit_update(Circuits *c, World *w, float dt)
{
    static CircCell due[CIRC_SCHED_MAX];
    int i, j, n = 0, looked = 0;

    c->worked = 0;
    c->changed_n = 0;
    c->fired_n = 0;
    c->time += dt;
    if (c->time >= CIRC_TICK) {
        c->tick++;
        c->time -= CIRC_TICK;
        if (c->time > CIRC_TICK)
            c->time = CIRC_TICK; /* after a long pause, one tick more, not all */
    }
    for (i = j = 0; i < c->sched_n; i++) /* off the list first: turning may add more */
        if ((int32_t)(c->sched[i].due - c->tick) <= 0)
            due[n++] = c->sched[i];
        else
            c->sched[j++] = c->sched[i];
    c->sched_n = j;
    for (i = 0; i < n; i++)
        fire(c, w, &due[i]);
    while (c->count > 0 && (int32_t)(c->queue[c->head].due - c->tick) <= 0 && c->worked < CIRC_CAP &&
           looked < CIRC_LOOKS && c->changed_n <= CIRC_CHANGES - CIRC_NET_MAX - 4) {
        CircCell q = pop(c);

        looked++;
        if (world_chunk(w, block_to_chunk(q.x), block_to_chunk(q.z)) == NULL)
            continue; /* its chunk went: woken again if it comes back */
        c->worked++;
        turn(c, w, q.x, q.y, q.z);
    }
    return c->changed_n;
}

bool circuit_use(World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), s = world_shape_state(w, x, y, z);

    switch (b) {
    case BLOCK_LEVER:
        return world_set_shape(w, x, y, z, b, s ^ CIRC_ON);
    case BLOCK_BUTTON:
        return (s & CIRC_ON) || world_set_shape(w, x, y, z, b, s | CIRC_ON);
    case BLOCK_REPEATER: /* 1, 2, 3, 4, then 1 again */
        return world_set_shape(w, x, y, z, b, (s & ~CIRC_DELAY) | ((circ_delay(s) % 4) << CIRC_DELAY_SHIFT));
    case BLOCK_NOTE_BLOCK: /* BUILD-6: the next note */
        return world_set_shape(w, x, y, z, b, (s & ~NOTE_PITCH) | note_tapped(s));
    default:
        return false;
    }
}
