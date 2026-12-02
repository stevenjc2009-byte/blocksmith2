#include "world.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "blk.h"
#include "block.h"
#include "chunk_state.h"
#include "chunk_sum.h"
#include "terrain.h"
#include "under.h"
#include "worldgen.h"

static bool in_pool(const World *w, const Chunk *c)
{
    return c >= w->pool && c < w->pool + WORLD_POOL;
}

/* Slot s gives its chunk's room back. */
static void give_back(World *w, WorldSlot *s)
{
    if (s->chunk == NULL)
        return;
    if (in_pool(w, s->chunk))
        w->spare[w->spares++] = s->chunk;
    else
        free(s->chunk);
    s->chunk = NULL;
}

static void held_drop(World *w, int k)
{
    free(w->held[k]);
    for (; k + 1 < w->held_n; k++) {
        w->held[k] = w->held[k + 1];
        w->held_cx[k] = w->held_cx[k + 1];
        w->held_cz[k] = w->held_cz[k + 1];
        w->held_dim[k] = w->held_dim[k + 1];
    }
    w->held_n--;
}

int world_held(const World *w)
{
    return w->held_n;
}

void world_release(World *w)
{
    int i, j;

    while (w->held_n > 0)
        held_drop(w, w->held_n - 1);

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            if (w->slots[j][i].chunk != NULL && !in_pool(w, w->slots[j][i].chunk))
                free(w->slots[j][i].chunk);
}

void world_init(World *w, uint32_t seed)
{
    int i, j;

    for (i = 0; i < WORLD_POOL; i++)
        w->spare[i] = &w->pool[i];
    w->spares = WORLD_POOL;

    w->seed = seed;
    w->store = NULL;
    w->lost = 0;
    w->held_n = 0; /* (world_release() first on a used World) */
    w->torch_edits = 0;
    w->edits = 0;
    w->watch = NULL;
    w->map = NULL;
    w->dim = UNDER_OVER;
    box_init(&w->boxes);
    sign_init(&w->signs);
    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            w->slots[j][i].chunk = NULL;
            w->slots[j][i].loaded = false;
            w->slots[j][i].changed = false;
        }
}

void world_set_store(World *w, const WorldStore *store)
{
    w->store = store;
}

void world_set_map(World *w, MapStore *map)
{
    w->map = map;
}

void world_set_watch(World *w, const WorldWatch *watch)
{
    w->watch = watch;
}

int world_slot(int c)
{
    int r = c % WORLD_SLOTS;

    return r < 0 ? r + WORLD_SLOTS : r;
}

static WorldSlot *slot_of(const World *w, int cx, int cz)
{
    return (WorldSlot *)&w->slots[world_slot(cz)][world_slot(cx)];
}

/* Hand a changed loaded chunk to the store; true if it was kept (or had
 * nothing to keep). */
static bool keep(World *w, WorldSlot *s)
{
    if (!s->loaded || !s->changed)
        return true;
    if (w->store == NULL || !w->store->save(w->store->ctx, s->chunk, s->cx, s->cz))
        return false;
    s->changed = false;
    return true;
}

/* bugs-2: a changed chunk the store refused, copied and held (at most
 * WORLD_HELD: the oldest goes, counted lost, when it is full; no memory for
 * the copy: lost). Held for its dimension, until loaded or saved. */
static void hold(World *w, const WorldSlot *s)
{
    int k;
    Chunk *copy;

    if (w->store == NULL || s->chunk == NULL)
        return;
    for (k = 0; k < w->held_n; k++)
        if (w->held_cx[k] == s->cx && w->held_cz[k] == s->cz && w->held_dim[k] == w->dim) {
            held_drop(w, k);
            break;
        }
    if (w->held_n == WORLD_HELD) {
        held_drop(w, 0);
        w->lost++;
    }
    copy = malloc(sizeof *copy);
    if (copy == NULL)
        return;
    memcpy(copy, s->chunk, sizeof *copy);
    k = w->held_n++;
    w->held[k] = copy;
    w->held_cx[k] = s->cx;
    w->held_cz[k] = s->cz;
    w->held_dim[k] = w->dim;
}

/* Hand the held chunks of this dimension to the store again; how many
 * still would not go. */
static int retry_held(World *w)
{
    int k = 0, left = 0;

    while (k < w->held_n) {
        if (w->held_dim[k] != w->dim) {
            k++;
        } else if (w->store != NULL &&
                   w->store->save(w->store->ctx, w->held[k], w->held_cx[k], w->held_cz[k])) {
            held_drop(w, k);
        } else {
            left++;
            k++;
        }
    }
    return left;
}

/* Take the held copy of (cx, cz), if any, into c. */
static bool held_take(World *w, Chunk *c, int cx, int cz)
{
    int k;

    for (k = 0; k < w->held_n; k++)
        if (w->held_cx[k] == cx && w->held_cz[k] == cz && w->held_dim[k] == w->dim) {
            memcpy(c, w->held[k], sizeof *c);
            held_drop(w, k);
            return true;
        }
    return false;
}

/* Put away whatever chunk is in slot s. */
static void put_away(World *w, WorldSlot *s)
{
    if (!keep(w, s)) {
        w->lost++;
        hold(w, s);
    }
    s->loaded = false;
    s->changed = false;
    give_back(w, s);
}

void world_load(World *w, int cx, int cz)
{
    WorldSlot *s = slot_of(w, cx, cz);

    put_away(w, s);
    s->chunk = w->spares > 0 ? w->spare[--w->spares] : malloc(sizeof *s->chunk);
    if (s->chunk == NULL) /* no memory: the chunk stays unloaded */
        return;
    chunk_state_clear(s->chunk); /* shp-: none left from the chunk before (chunk_state.h) */
    if (held_take(w, s->chunk, cx, cz)) {
        s->changed = true; /* its edits are not in the store yet */
    } else if (w->store == NULL || !w->store->load(w->store->ctx, s->chunk, cx, cz)) {
        if (w->dim == UNDER_BELOW) /* und-: the underworld's own ground */
            under_gen_chunk(s->chunk, w->seed, cx, cz);
        else
            world_gen_chunk(s->chunk, w->seed, cx, cz);
    } else if (w->dim != UNDER_BELOW) {
        terrain_fill_biomes(s->chunk, w->seed, cx, cz); /* saves keep blocks only */
    } else {
        memset(s->chunk->biome, 0, sizeof s->chunk->biome); /* und-: one biome below */
    }
    chunk_sum_forget(s->chunk); /* opt-mesh: new blocks, maybe at an old chunk's address */
    s->cx = cx;
    s->cz = cz;
    s->loaded = true; /* (and changed, if it came from the held ones) */
    if (w->map && w->dim == UNDER_OVER) /* row 7-04: once a load, never a frame; und-: the map is the world's */
        mapstore_record_chunk(w->map, s->chunk, cx, cz);
    if (w->watch && w->watch->load)
        w->watch->load(w->watch->ctx, w, cx, cz);
}

void world_unload(World *w, int cx, int cz)
{
    WorldSlot *s = slot_of(w, cx, cz);

    if (s->loaded && s->cx == cx && s->cz == cz)
        put_away(w, s);
}

int world_save_changed(World *w)
{
    int i, j, failed = retry_held(w);

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            failed += !keep(w, &w->slots[j][i]);
    return failed;
}

bool world_chunk_changed(const World *w, int cx, int cz)
{
    const WorldSlot *s = slot_of(w, cx, cz);

    return s->loaded && s->cx == cx && s->cz == cz && s->changed;
}

const Chunk *world_chunk(const World *w, int cx, int cz)
{
    const WorldSlot *s = slot_of(w, cx, cz);

    return s->loaded && s->cx == cx && s->cz == cz ? s->chunk : NULL;
}

int world_get(const World *w, int x, int y, int z)
{
    const Chunk *c = world_chunk(w, block_to_chunk(x), block_to_chunk(z));

    return c ? chunk_get(c, block_to_local(x), y, block_to_local(z)) : BLOCK_AIR;
}

void world_set(World *w, int x, int y, int z, int block)
{
    int cx = block_to_chunk(x), cz = block_to_chunk(z);
    int lx = block_to_local(x), lz = block_to_local(z);
    Chunk *c = (Chunk *)world_chunk(w, cx, cz);
    int before;

    if (c == NULL)
        return;
    before = chunk_get(c, lx, y, lz);
    chunk_set(c, lx, y, lz, block);
    if (chunk_get(c, lx, y, lz) != before) {
        slot_of(w, cx, cz)->changed = true;
        w->edits++;
        if (w->map && w->dim == UNDER_OVER) /* row 7-04: the one place every block change goes through */
            mapstore_set_column(w->map, c, cx, cz, lx, y, lz);
        if (block_emits_light(before) || block_emits_light(block)) /* cav- group: lava; blk-: lanterns */
            w->torch_edits++;
        if (w->watch && w->watch->set)
            w->watch->set(w->watch->ctx, w, x, y, z);
    }
}

int world_hung(const World *w, int x, int y, int z)
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int i, hung = 0;

    for (i = 0; i < 4; i++) {
        int f = k_sides[i];

        int b = world_get(w, x + block_face_dx(f), y, z + block_face_dz(f));

        if (block_ladder_face(b) == f)
            hung |= 1 << f;
        if (block_cocoa_face(b) == f) { /* dye- */
            hung |= 1 << (f + WORLD_HUNG_COCOA);
            if (block_cocoa_stage(b) == COCOA_RIPE) /* cocoa-: only a ripe one gives several beans */
                hung |= 1 << (f + WORLD_HUNG_RIPE);
        }
    }
    return hung;
}

bool world_break(World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), hung = world_hung(w, x, y, z), f;

    if (y <= 0 || b == BLOCK_AIR || block_is_water(b))
        return false;
    world_set(w, x, y, z, BLOCK_AIR);
    for (f = 0; f < FACE_COUNT; f++) /* row 5-10: its ladders fall (dye-: and its cocoa pods) */
        if (hung & ((1 | 1 << WORLD_HUNG_COCOA) << f))
            world_set(w, x + block_face_dx(f), y, z + block_face_dz(f), BLOCK_AIR);
    if (block_is_door(b)) { /* row 5-10: a door's other half goes with it */
        int oy = block_door_upper(b) ? y - 1 : y + 1;

        if (world_get(w, x, oy, z) == block_door_other(b))
            world_set(w, x, oy, z, BLOCK_AIR);
    }
    if (block_is_bed(b)) { /* and a bed's */
        int f = block_bed_face(b), ox = x + block_face_dx(f), oz = z + block_face_dz(f);

        if (world_get(w, ox, y, oz) == block_bed_other(b))
            world_set(w, ox, y, oz, BLOCK_AIR);
    }
    b = world_get(w, x, y + 1, z);
    if (b == BLOCK_TORCH || b == BLOCK_LANTERN || block_is_plant(b) || block_is_rail(b) || /* what stood on it (plants: row 4-03, rails: 6-06) */
        block_is_circ_part(b)) /* circ- */
        world_set(w, x, y + 1, z, BLOCK_AIR);
    else if (block_is_door(b) && !block_door_upper(b)) /* a door stood on it: both halves */
        world_break(w, x, y + 1, z);
    for (f = y + 2; b == BLOCK_SUGAR_CANE && f < WORLD_HEIGHT && world_get(w, x, f, z) == b; f++)
        world_set(w, x, f, z, BLOCK_AIR); /* itm-: and the cane over that */
    return true;
}

static int add_chunk(const World *w, int out[WORLD_TOUCHED_MAX][2], int n, int cx, int cz)
{
    if (!world_chunk(w, cx, cz))
        return n;
    out[n][0] = cx;
    out[n][1] = cz;
    return n + 1;
}

int world_touched_chunks(const World *w, int x, int z, int out[WORLD_TOUCHED_MAX][2])
{
    int cx = block_to_chunk(x), cz = block_to_chunk(z);
    int lx = block_to_local(x), lz = block_to_local(z);
    int dx = lx == 0 ? -1 : lx == CHUNK_SIZE - 1 ? 1 : 0;
    int dz = lz == 0 ? -1 : lz == CHUNK_SIZE - 1 ? 1 : 0;
    int n;

    if (!world_chunk(w, cx, cz))
        return 0;
    n = add_chunk(w, out, 0, cx, cz);
    if (dx != 0)
        n = add_chunk(w, out, n, cx + dx, cz);
    if (dz != 0)
        n = add_chunk(w, out, n, cx, cz + dz);
    if (dx != 0 && dz != 0)
        n = add_chunk(w, out, n, cx + dx, cz + dz);
    return n;
}

void world_neighbours(const World *w, int cx, int cz, const Chunk *nb[NB_COUNT])
{
    nb[NB_POS_X] = world_chunk(w, cx + 1, cz);
    nb[NB_NEG_X] = world_chunk(w, cx - 1, cz);
    nb[NB_POS_Z] = world_chunk(w, cx, cz + 1);
    nb[NB_NEG_Z] = world_chunk(w, cx, cz - 1);
    nb[NB_POS_X_POS_Z] = world_chunk(w, cx + 1, cz + 1);
    nb[NB_NEG_X_POS_Z] = world_chunk(w, cx - 1, cz + 1);
    nb[NB_POS_X_NEG_Z] = world_chunk(w, cx + 1, cz - 1);
    nb[NB_NEG_X_NEG_Z] = world_chunk(w, cx - 1, cz - 1);
}
