#include <stdio.h>
#include <string.h>

#include "block.h"
#include "dim.h"
#include "gamemode.h"
#include "glass_gen.h"
#include "save.h"
#include "save_io.h"
#include "save_job.h"
#include "test.h"
#include "test_backup_files.h"
#include "test_dim1.h"
#include "under.h"
#include "under_link.h"
#include "under_portal.h"
#include "weather.h"

/* DIM-5: across to the Glasswild by a rift keyed with emberglow, and home
 * again: the far rift stands on the sand, never in the air or on a spire;
 * the way back is the same rift; the trip saves in glass/ and reopens. */

#define ROOT "build-host/saveglass2"
#define W1 ROOT "/worlds/1"

static World s_w;
static SaveWorld s_sw;
static SaveJob s_job;
static Chunk s_c;

static bool same(const UnderGate *a, const UnderGate *b)
{
    return a->at[0] == b->at[0] && a->at[1] == b->at[1] && a->at[2] == b->at[2] && a->axis == b->axis;
}

static void load_round(World *w, int x, int z)
{
    int i, k, cx = x >> 4, cz = z >> 4;

    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(w, cx + i, cz + k);
}

/* From home rift g: there, standing in the far rift's bottom row on its
 * frame, the frame on the sand (no drop under it), then back to g. */
static int trip(const UnderGate *g, int *spire)
{
    UnderGate far;
    float pos[3], back[3];
    int bad = 0, x, z, y, gx, gz, k;
    bool tip;

    under_reset();
    world_release(&s_w);
    world_init(&s_w, 2026u);
    load_round(&s_w, g->at[0], g->at[2]);
    under_gate_build_key(&s_w, g, DIM_GLASS);
    bad += under_gate_to(&s_w, g) != DIM_GLASS;
    bad += !under_switch(&s_w, NULL, DIM_GLASS);
    under_arrive(&s_w, g, pos);
    bad += s_w.dim != DIM_GLASS || !under_link()->pair[DIM_GLASS].linked;
    bad += under_link()->pair[DIM_UNDER].linked; /* the underworld's pair untouched */
    far = under_link()->pair[DIM_GLASS].below;
    bad += !under_gate_at(&s_w, pos[0], pos[1], pos[2], &far);
    x = (int)pos[0];
    z = (int)pos[2];
    y = (int)pos[1];
    bad += !block_solid(world_get(&s_w, x, y - 1, z)); /* the frame's foot */
    gx = far.at[0];
    gz = far.at[2];
    bad += far.at[1] != glass_ground(2026u, gx, gz) + 1; /* on the sand: no drop, never up a spire */
    for (k = far.at[1]; k < far.at[1] + 24; k++) /* no glass left over the doorway */
        bad += world_get(&s_w, x, k, z) == BLOCK_GLASS;
    *spire += glass_spire_top(2026u, gx, gz, &tip) >= 0 || glass_spire_top(2026u, gx + 1, gz, &tip) >= 0;
    /* Home: by the same rift. */
    bad += under_gate_to(&s_w, &far) != DIM_HOME;
    bad += !under_switch(&s_w, NULL, DIM_HOME);
    under_arrive(&s_w, &far, back);
    bad += s_w.dim != DIM_HOME;
    bad += (int)back[0] < g->at[0] - 1 || (int)back[0] > g->at[0] + 2 || (int)back[2] < g->at[2] - 1 ||
           (int)back[2] > g->at[2] + 2;
    return bad;
}

static void arrive(void)
{
    int k, bad = 0, spire = 0;

    for (k = 0; k < 24; k++) {
        UnderGate g = { { -180 + k * 17, 75, 40 - k * 11 }, k & 1 };

        bad += trip(&g, &spire);
    }
#ifdef DIM5_CROSS_PRINT
    printf("DIM5CROSS bad %d spire %d\n", bad, spire);
#endif
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(spire >= 1, 1); /* one arrives where a spire stood */
    under_reset();
    world_release(&s_w);
}

static void info_write(void)
{
    SaveInfo info;

    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
}

/* Saved in the Glasswild: its chunks in glass/, under.dat holds its pair,
 * and the world reopens there. */
static void saving(void)
{
    UnderGate home = { { 0, 70, 0 }, 0 }, g;
    float pos[3];
    int bx, by, bz;

    wipe(ROOT);
    under_reset();
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    world_release(&s_w);
    world_init(&s_w, 11u);
    CHECK_EQ_INT(under_open(&s_w, &s_sw), 1);
    world_set_store(&s_w, &s_sw.store);
    load_round(&s_w, 0, 0);
    under_gate_build_key(&s_w, &home, DIM_GLASS);
    info_write();
    CHECK_EQ_INT(under_gate_at(&s_w, 1.0f, 70.0f, 0.5f, &g), 1);
    CHECK_EQ_INT(under_switch(&s_w, &s_sw, under_gate_to(&s_w, &g)), 1);
    CHECK_EQ_INT(s_w.dim == DIM_GLASS && s_sw.chunks != NULL && is_dir(W1 "/glass"), 1);
    CHECK_EQ_INT(is_dir(W1 "/under"), 0);
    under_arrive(&s_w, &g, pos);
    bx = (int)pos[0] + 3;
    by = 100;
    bz = (int)pos[2];
    world_set(&s_w, bx, by, bz, BLOCK_EMBERGLOW);
    CHECK_EQ_INT(world_save_changed(&s_w), 0);
    s_job.n = 0;
    s_job.failed = 0;
    CHECK_EQ_INT(under_job_add(&s_job, &s_sw) && s_job.n == 1, 1);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    save_job_end(&s_job, &s_w);
    save_world_close(&s_sw);
    /* Reopened: in the Glasswild, its pair kept, its chunk from glass/. */
    under_reset();
    world_release(&s_w);
    world_init(&s_w, 11u);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(under_open(&s_w, &s_sw), 1);
    CHECK_EQ_INT(s_w.dim == DIM_GLASS && s_sw.chunks != NULL, 1);
    CHECK_EQ_INT(under_link()->pair[DIM_GLASS].linked && same(&under_link()->pair[DIM_GLASS].over, &home), 1);
    CHECK_EQ_INT(under_link()->pair[DIM_UNDER].linked, 0);
    CHECK_EQ_INT(save_chunk_read(s_sw.chunks, &s_c, bx >> 4, bz >> 4), 1);
    CHECK_EQ_INT(s_c.blocks[by][bz & 15][bx & 15], BLOCK_EMBERGLOW);
    save_world_close(&s_sw);
    under_reset();
    world_release(&s_w);
    wipe(ROOT);
}

void test_dim_glass_cross(void)
{
    arrive();
    saving();
}
