#include "under_link.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "light_sky.h"
#include "save_internal.h"
#include "save_io.h"
#include "under.h"
#include "world_coords.h"

/* The two worlds' link and the crossing (under_link.h). */

#define UNDER_MARK "BS2U"
#define UNDER_VERSION 2u /* DIM-1: a pair per dimension */
#define UNDER_VERSION_1 1u /* before DIM-1: the underworld's pair only */

static UnderLink s_link;
static bool s_used;      /* under.dat read, or the world has been below */
static SaveWorld s_under; /* the folder of the dimension the player is in, open while not home */
static SaveWorld *s_top;  /* the world's own, from under_open() */
static int s_left;        /* the dimension under_switch() left */

static void put_gate(uint8_t *p, const UnderGate *g)
{
    put32(p, (uint32_t)g->at[0]);
    put32(p + 4, (uint32_t)g->at[1]);
    put32(p + 8, (uint32_t)g->at[2]);
    put32(p + 12, (uint32_t)g->axis);
}

static void get_gate(const uint8_t *p, UnderGate *g)
{
    g->at[0] = (int32_t)get32(p);
    g->at[1] = (int32_t)get32(p + 4);
    g->at[2] = (int32_t)get32(p + 8);
    g->axis = (int32_t)get32(p + 12);
}

static void put_pair(uint8_t *p, const UnderPair *a)
{
    put32(p, a->linked ? 1u : 0u);
    put_gate(p + 4, &a->over);
    put_gate(p + 20, &a->below);
}

/* False if its gates' axes are not 0 or 1. */
static bool get_pair(const uint8_t *p, UnderPair *a)
{
    a->linked = get32(p) != 0u;
    get_gate(p + 4, &a->over);
    get_gate(p + 20, &a->below);
    return !(a->over.axis & ~1) && !(a->below.axis & ~1);
}

void under_link_pack(const UnderLink *l, uint8_t out[UNDER_DAT_SIZE])
{
    int d;

    put32(out + 8, (uint32_t)l->dim);
    put32(out + 12, DIM_COUNT - 1);
    for (d = 1; d < DIM_COUNT; d++)
        put_pair(out + 16 + UNDER_DAT_PAIR * (d - 1), &l->pair[d]);
    seal_as(out, UNDER_DAT_SIZE, UNDER_MARK, UNDER_VERSION);
}

bool under_link_unpack(const uint8_t *buf, long n, UnderLink *l)
{
    UnderLink got;
    uint32_t pairs, d;
    bool ok = true;

    memset(&got, 0, sizeof got);
    if (n == UNDER_DAT_V1_SIZE && sealed_as(buf, UNDER_DAT_V1_SIZE, UNDER_MARK, UNDER_VERSION_1)) {
        got.dim = (int32_t)get32(buf + 8); /* v1: dim, linked, over, below */
        ok = get_pair(buf + 12, &got.pair[DIM_UNDER]);
    } else {
        if (n < 20 || !sealed_as(buf, (size_t)n, UNDER_MARK, UNDER_VERSION))
            return false;
        got.dim = (int32_t)get32(buf + 8);
        pairs = get32(buf + 12);
        if (pairs > DIM_COUNT - 1 || n != 20 + UNDER_DAT_PAIR * (long)pairs)
            return false;
        for (d = 1; d <= pairs; d++)
            ok = get_pair(buf + 16 + UNDER_DAT_PAIR * (d - 1), &got.pair[d]) && ok;
    }
    if (!ok || !dim_ok(got.dim))
        return false;
    *l = got;
    return true;
}

UnderLink *under_link(void)
{
    return &s_link;
}

SaveWorld *under_save(void)
{
    return s_top;
}

void under_reset(void)
{
    memset(&s_link, 0, sizeof s_link);
    s_link.dim = DIM_HOME;
    s_left = DIM_HOME;
    s_used = false;
    s_top = NULL;
    save_world_close(&s_under);
    light_sky_open(false);
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    UnderLink l;

    (void)arg;
    return under_link_unpack(buf, n, &l);
}

/* sw's folder for dimension dim (not home) opened as its chunks' (made if
 * make). */
static bool open_below(SaveWorld *sw, int dim, bool make)
{
    char dir[SAVE_PATH_MAX];

    if (s_under.dir[0] != '\0' && sw->chunks == &s_under && s_link.dim == dim)
        return true;
    save_world_close(&s_under);
    sw->chunks = NULL;
    if (!save_join(dir, sw->dir, dim_info(dim)->folder) || !save_world_open_dir(&s_under, dir, sw->id, make)) {
        save_world_close(&s_under);
        return false;
    }
    sw->chunks = &s_under;
    return true;
}

static void set_dim(World *w, int dim)
{
    w->dim = dim;
    s_link.dim = dim;
    light_sky_open(!dim_info(dim)->sky_light);
}

bool under_open(World *w, SaveWorld *sw)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[UNDER_DAT_SIZE + UNDER_DAT_V1_SIZE]; /* room for either version */
    long n;
    bool ok = true;

    under_reset();
    s_top = sw;
    sw->chunks = NULL;
    if (save_join(path, sw->dir, "under.dat") &&
        (n = save_read_file(path, buf, sizeof buf, file_ok, NULL)) > 0 && under_link_unpack(buf, n, &s_link))
        s_used = true;
    if (s_link.dim != DIM_HOME && !open_below(sw, s_link.dim, false)) {
        s_link.dim = DIM_HOME;
        ok = false;
    }
    set_dim(w, s_link.dim);
    return ok;
}

bool under_job_add(SaveJob *j, const SaveWorld *sw)
{
    SaveJobFile *f;

    if (!s_used || sw == NULL)
        return true;
    if (j->n >= SAVE_JOB_FILES) {
        j->failed++;
        return false;
    }
    f = &j->file[j->n];
    memset(f, 0, sizeof *f);
    f->n = UNDER_DAT_SIZE;
    if (!save_join(f->path, sw->dir, "under.dat") || (f->data = malloc(f->n)) == NULL) {
        j->failed++;
        return false;
    }
    under_link_pack(&s_link, f->data);
    j->n++;
    return true;
}

bool under_gate_at(World *w, float x, float y, float z, UnderGate *g)
{
    int bx = (int)floorf(x), by = (int)floorf(y + 0.1f), bz = (int)floorf(z), dx, dy, dz;

    if (world_get(w, bx, by, bz) != BLOCK_RIFT)
        by++;
    if (world_get(w, bx, by, bz) != BLOCK_RIFT)
        return false;
    if (under_gate_find(w, bx, by, bz, g))
        return true;
    /* The frame was broken: the rift round here goes out. */
    for (dy = -UNDER_GATE_H; dy <= UNDER_GATE_H; dy++)
        for (dz = -UNDER_GATE_W; dz <= UNDER_GATE_W; dz++)
            for (dx = -UNDER_GATE_W; dx <= UNDER_GATE_W; dx++)
                if (world_get(w, bx + dx, by + dy, bz + dz) == BLOCK_RIFT)
                    world_set(w, bx + dx, by + dy, bz + dz, BLOCK_AIR);
    return false;
}

bool under_switch(World *w, SaveWorld *sw, int dim)
{
    int i, k;

    if (!dim_ok(dim) || (sw != NULL && dim != DIM_HOME && !open_below(sw, dim, true)))
        return false;
    /* Put away through the store of the world being left. */
    for (k = 0; k < WORLD_SLOTS; k++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *s = &w->slots[k][i];

            if (s->loaded)
                world_unload(w, s->cx, s->cz);
        }
    if (sw != NULL) {
        if (dim == DIM_HOME) {
            sw->chunks = NULL;
            save_world_close(&s_under);
        }
        world_set_store(w, &save_here(sw)->store);
    }
    s_used = true;
    s_left = w->dim;
    set_dim(w, dim);
    return true;
}

static bool same_gate(const UnderGate *a, const UnderGate *b)
{
    return a->at[0] == b->at[0] && a->at[1] == b->at[1] && a->at[2] == b->at[2] && a->axis == b->axis;
}

/* The height for a new gate at column (x, z), by its dimension's row
 * (dim.h): below, the first cavern floor over the lava sea (or a fixed
 * height in rock); above, on the ground. */
static int gate_y(const World *w, int x, int z)
{
    const DimInfo *d = dim_info(w->dim);
    int y;

    if (d->gate_ground != NULL) /* DIM-5 */
        return d->gate_ground(w->seed, x, z) + 1;
    if (d->gate_lo >= 0) {
        for (y = d->gate_lo; y < d->gate_hi; y++)
            if (world_get(w, x, y, z) == BLOCK_AIR && block_solid(world_get(w, x, y - 1, z)))
                return y;
        return d->gate_else;
    }
    for (y = WORLD_HEIGHT - UNDER_GATE_H - 3; y > 1; y--)
        if (block_solid(world_get(w, x, y - 1, z)))
            return y;
    return d->gate_else;
}

/* A new gate at column (x, z): a pocket carved round it (three deep, its
 * floor obsidian), then the gate built in it. */
static void gate_new(World *w, int x, int z, int axis, UnderGate *g, int key)
{
    int u, v, d, c[3], top = UNDER_GATE_H + dim_info(w->dim)->gate_clear; /* DIM-5 */

    g->axis = axis;
    g->at[0] = x;
    g->at[1] = gate_y(w, x, z);
    g->at[2] = z;
    for (d = -1; d <= 1; d++)
        for (u = -2; u <= UNDER_GATE_W + 1; u++)
            for (v = -1; v <= top; v++) {
                int o = axis == 0 ? 2 : 0;

                under_gate_cell(g, u, v, c);
                c[o] += d;
                world_set(w, c[0], c[1], c[2], v < 0 ? BLOCK_OBSIDIAN : BLOCK_AIR);
            }
    under_gate_build_key(w, g, key); /* DIM-2: home's, keyed to the dimension it leads to */
}

/* g's gate whole and lit, built again if it is not. */
static void gate_mend(World *w, const UnderGate *g, int key)
{
    UnderGate found;

    if (under_gate_find(w, g->at[0], g->at[1], g->at[2], &found) && same_gate(&found, g))
        under_gate_fill(w, g, BLOCK_RIFT);
    else
        under_gate_build_key(w, g, key);
}

int under_gate_to(const World *w, const UnderGate *g)
{
    return w->dim == DIM_HOME ? under_gate_key(w, g) : DIM_HOME;
}

void under_arrive(World *w, const UnderGate *from, float pos[3])
{
    under_arrive_link(w, &s_link, s_left, from, pos);
}

void under_arrive_link(World *w, UnderLink *link, int left, const UnderGate *from, float pos[3])
{
    static UnderPair none;
    UnderGate to;
    int cx = block_to_chunk(from->at[0]), cz = block_to_chunk(from->at[2]), i, k;
    bool home = w->dim == DIM_HOME;
    /* DIM-1: the pair of the dimension gone to, or come home from */
    UnderPair *p = home ? (left != DIM_HOME && dim_ok(left) ? &link->pair[left] : &none) : &link->pair[w->dim];

    none.linked = false;
    if (!home) {
        if (p->linked && same_gate(&p->over, from)) {
            to = p->below;
        } else {
            to.axis = -1; /* a new one, below the rift left */
            p->over = *from;
        }
    } else if (p->linked) {
        to = p->over; /* home: always the rift the player went down by */
    } else {
        to.axis = -1;
        p->below = *from;
    }
    if (to.axis >= 0) {
        cx = block_to_chunk(to.at[0]);
        cz = block_to_chunk(to.at[2]);
    }
    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(w, cx + i, cz + k);
    if (to.axis >= 0) {
        gate_mend(w, &to, home ? left : w->dim);
    } else {
        gate_new(w, from->at[0], from->at[2], from->axis, &to, home ? left : w->dim);
        if (!home)
            p->below = to;
        else
            p->over = to;
        p->linked = true;
    }
    pos[0] = (float)to.at[0] + (to.axis == 0 ? 1.0f : 0.5f);
    pos[1] = (float)to.at[1];
    pos[2] = (float)to.at[2] + (to.axis == 1 ? 1.0f : 0.5f);
}
