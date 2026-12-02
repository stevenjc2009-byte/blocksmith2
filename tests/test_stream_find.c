#include <stdlib.h>
#include <string.h>

#include "stream.h"
#include "test.h"
#include "test_stream_harness.h"
#include "world.h"

/* OPT-18: stream_next() walks each ring's edge only. It must pick the same
 * chunk as the search over the whole square it replaced, which is kept here
 * as the reference. */

static bool ref_loaded(const World *w, int cx, int cz)
{
    return world_chunk(w, cx, cz) != NULL;
}

static bool ref_meshable(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int cx, int cz)
{
    return ref_loaded(w, cx, cz) && !meshed[world_slot(cz)][world_slot(cx)];
}

static bool ref_find(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                     int d, bool load, int *cx, int *cz)
{
    int dx, dz, best = -1;

    for (dz = -d; dz <= d; dz++)
        for (dx = -d; dx <= d; dx++) {
            int x = pcx + dx, z = pcz + dz, r2 = dx * dx + dz * dz;

            if (dx != -d && dx != d && dz != -d && dz != d)
                continue;
            if (load ? ref_loaded(w, x, z) : !ref_meshable(w, meshed, x, z))
                continue;
            if (best < 0 || r2 < best) {
                best = r2;
                *cx = x;
                *cz = z;
            }
        }
    return best >= 0;
}

static bool ref_next(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                     int view, StreamJob *job)
{
    int d, keep = stream_view(view) + 1;

    for (d = 0; d <= keep; d++) {
        if (ref_find(w, meshed, pcx, pcz, d, true, &job->cx, &job->cz)) {
            job->kind = STREAM_LOAD;
            return true;
        }
        if (d >= 1 && ref_find(w, meshed, pcx, pcz, d - 1, false, &job->cx, &job->cz)) {
            job->kind = STREAM_MESH;
            return true;
        }
    }
    job->kind = STREAM_NONE;
    return false;
}

/* A world where chunk (cx, cz) counts as loaded without generating it. */
static void fake_load(int cx, int cz)
{
    WorldSlot *s = &s_w.slots[world_slot(cz)][world_slot(cx)];

    s->loaded = true;
    s->cx = cx;
    s->cz = cz;
    s->chunk = &s_w.pool[0];
}

void test_stream_find(void)
{
    int trial, differ = 0, jobs = 0, loads = 0, meshes = 0;

    srand(18u);
    for (trial = 0; trial < 600; trial++) {
        int view = 1 + trial % 8, keep = stream_view(view) + 1;
        int pcx = rand() % 2000 - 1000, pcz = rand() % 2000 - 1000;
        int dx, dz, step, pct = 20 + (trial / 8) % 4 * 25;
        StreamJob a, b;

        fresh(7u, view);
        for (dz = -keep; dz <= keep; dz++)
            for (dx = -keep; dx <= keep; dx++)
                if (rand() % 100 < pct) {
                    fake_load(pcx + dx, pcz + dz);
                    s_meshed[world_slot(pcz + dz)][world_slot(pcx + dx)] = rand() % 2;
                }
        for (step = 0; step < 6; step++) {
            bool ra = ref_next(&s_w, s_meshed, pcx, pcz, view, &a);
            bool rb = stream_next(&s_w, s_meshed, pcx, pcz, view, &b);

            jobs++;
            differ += ra != rb || a.kind != b.kind || (ra && (a.cx != b.cx || a.cz != b.cz));
            if (!ra)
                break;
            if (a.kind == STREAM_LOAD) {
                fake_load(a.cx, a.cz);
                s_meshed[world_slot(a.cz)][world_slot(a.cx)] = false;
                loads++;
            } else {
                s_meshed[world_slot(a.cz)][world_slot(a.cx)] = true;
                meshes++;
            }
        }
    }
    CHECK_EQ_INT(differ, 0);
    CHECK_EQ_INT(jobs > 1000, 1);
    CHECK_EQ_INT(loads > 300, 1);
    CHECK_EQ_INT(meshes > 300, 1);
}
