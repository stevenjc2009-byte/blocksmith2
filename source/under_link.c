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
#define UNDER_VERSION 1u

static UnderLink s_link;
static bool s_used;      /* under.dat read, or the world has been below */
static SaveWorld s_under; /* the underworld's folder, open while below */
static SaveWorld *s_top;  /* the world's own, from under_open() */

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

void under_link_pack(const UnderLink *l, uint8_t out[UNDER_DAT_SIZE])
{
    put32(out + 8, (uint32_t)l->dim);
    put32(out + 12, l->linked ? 1u : 0u);
    put_gate(out + 16, &l->over);
    put_gate(out + 32, &l->below);
    seal_as(out, UNDER_DAT_SIZE, UNDER_MARK, UNDER_VERSION);
}

bool under_link_unpack(const uint8_t *buf, long n, UnderLink *l)
{
    UnderLink got;

    if (n != UNDER_DAT_SIZE || !sealed_as(buf, UNDER_DAT_SIZE, UNDER_MARK, UNDER_VERSION))
        return false;
    got.dim = (int32_t)get32(buf + 8);
    got.linked = get32(buf + 12) != 0u;
    get_gate(buf + 16, &got.over);
    get_gate(buf + 32, &got.below);
    if ((got.dim != UNDER_OVER && got.dim != UNDER_BELOW) || (got.over.axis & ~1) || (got.below.axis & ~1))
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
    s_link.dim = UNDER_OVER;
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

/* sw's underworld folder opened as its chunks' (made if make). */
static bool open_below(SaveWorld *sw, bool make)
{
    char dir[SAVE_PATH_MAX];

    if (s_under.dir[0] != '\0' && sw->chunks == &s_under)
        return true;
    if (!save_join(dir, sw->dir, "under") || !save_world_open_dir(&s_under, dir, sw->id, make)) {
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
    light_sky_open(dim == UNDER_BELOW);
}

bool under_open(World *w, SaveWorld *sw)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[UNDER_DAT_SIZE];
    bool ok = true;

    under_reset();
    s_top = sw;
    sw->chunks = NULL;
    if (save_join(path, sw->dir, "under.dat") &&
        save_read_file(path, buf, sizeof buf, file_ok, NULL) == UNDER_DAT_SIZE) {
        under_link_unpack(buf, UNDER_DAT_SIZE, &s_link);
        s_used = true;
    }
    if (s_link.dim == UNDER_BELOW && !open_below(sw, false)) {
        s_link.dim = UNDER_OVER;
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

bool under_switch(World *w, SaveWorld *sw)
{
    int dim = w->dim == UNDER_BELOW ? UNDER_OVER : UNDER_BELOW, i, k;

    if (sw != NULL && dim == UNDER_BELOW && !open_below(sw, true))
        return false;
    /* Put away through the store of the world being left. */
    for (k = 0; k < WORLD_SLOTS; k++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *s = &w->slots[k][i];

            if (s->loaded)
                world_unload(w, s->cx, s->cz);
        }
    if (sw != NULL) {
        if (dim == UNDER_OVER) {
            sw->chunks = NULL;
            save_world_close(&s_under);
        }
        world_set_store(w, &save_here(sw)->store);
    }
    s_used = true;
    set_dim(w, dim);
    return true;
}

static bool same_gate(const UnderGate *a, const UnderGate *b)
{
    return a->at[0] == b->at[0] && a->at[1] == b->at[1] && a->at[2] == b->at[2] && a->axis == b->axis;
}

/* The height for a new gate at column (x, z): below, the first cavern floor
 * over the lava sea (or a fixed height in rock); above, on the ground. */
static int gate_y(const World *w, int x, int z)
{
    int y;

    if (w->dim == UNDER_BELOW) {
        for (y = UNDER_LAVA_Y + 3; y < UNDER_CEIL_BOTTOM - UNDER_GATE_H - 4; y++)
            if (world_get(w, x, y, z) == BLOCK_AIR && block_solid(world_get(w, x, y - 1, z)))
                return y;
        return UNDER_LAVA_Y + 6;
    }
    for (y = WORLD_HEIGHT - UNDER_GATE_H - 3; y > 1; y--)
        if (block_solid(world_get(w, x, y - 1, z)))
            return y;
    return WORLD_HEIGHT / 2;
}

/* A new gate at column (x, z): a pocket carved round it (three deep, its
 * floor obsidian), then the gate built in it. */
static void gate_new(World *w, int x, int z, int axis, UnderGate *g)
{
    int u, v, d, c[3];

    g->axis = axis;
    g->at[0] = x;
    g->at[1] = gate_y(w, x, z);
    g->at[2] = z;
    for (d = -1; d <= 1; d++)
        for (u = -2; u <= UNDER_GATE_W + 1; u++)
            for (v = -1; v <= UNDER_GATE_H; v++) {
                int o = axis == 0 ? 2 : 0;

                under_gate_cell(g, u, v, c);
                c[o] += d;
                world_set(w, c[0], c[1], c[2], v < 0 ? BLOCK_OBSIDIAN : BLOCK_AIR);
            }
    under_gate_build(w, g);
}

/* g's gate whole and lit, built again if it is not. */
static void gate_mend(World *w, const UnderGate *g)
{
    UnderGate found;

    if (under_gate_find(w, g->at[0], g->at[1], g->at[2], &found) && same_gate(&found, g))
        under_gate_fill(w, g, BLOCK_RIFT);
    else
        under_gate_build(w, g);
}

void under_arrive(World *w, const UnderGate *from, float pos[3])
{
    under_arrive_link(w, &s_link, from, pos);
}

void under_arrive_link(World *w, UnderLink *link, const UnderGate *from, float pos[3])
{
    UnderGate to;
    int cx = block_to_chunk(from->at[0]), cz = block_to_chunk(from->at[2]), i, k;

    if (w->dim == UNDER_BELOW) {
        if (link->linked && same_gate(&link->over, from)) {
            to = link->below;
        } else {
            to.axis = -1; /* a new one, below the rift left */
            link->over = *from;
        }
    } else if (link->linked) {
        to = link->over; /* home: always the rift the player went down by */
    } else {
        to.axis = -1;
        link->below = *from;
    }
    if (to.axis >= 0) {
        cx = block_to_chunk(to.at[0]);
        cz = block_to_chunk(to.at[2]);
    }
    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(w, cx + i, cz + k);
    if (to.axis >= 0) {
        gate_mend(w, &to);
    } else {
        gate_new(w, from->at[0], from->at[2], from->axis, &to);
        if (w->dim == UNDER_BELOW)
            link->below = to;
        else
            link->over = to;
        link->linked = true;
    }
    pos[0] = (float)to.at[0] + (to.axis == 0 ? 1.0f : 0.5f);
    pos[1] = (float)to.at[1];
    pos[2] = (float)to.at[2] + (to.axis == 1 ? 1.0f : 0.5f);
}
