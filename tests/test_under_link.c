#include <stdio.h>
#include <string.h>

#include "block.h"
#include "gamemode.h"
#include "save.h"
#include "save_io.h"
#include "save_job.h"
#include "test.h"
#include "test_backup_files.h"
#include "under.h"
#include "under_link.h"
#include "weather.h"

/* und- group (row 9-21): crossing by rift and coming home (under_link.h),
 * and the underworld saved apart from the world above, in its own folder,
 * with old saves read as they were. The file tests work in a folder of
 * their own under build-host (wiped first). */

#define ROOT "build-host/saveunder"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"

static World s_w;
static SaveWorld s_sw;
static SaveJob s_job;
static Chunk s_c;

static bool same(const UnderGate *a, const UnderGate *b)
{
    return a->at[0] == b->at[0] && a->at[1] == b->at[1] && a->at[2] == b->at[2] && a->axis == b->axis;
}

/* Across and back: down to a new rift below, home to the very rift the
 * player went down by, in the world above (never the underworld again,
 * never somewhere else). */
static void crossing(void)
{
    UnderGate home = { { 0, 70, 0 }, 0 }, g, below;
    float pos[3];
    int i, loaded = 0;

    under_reset();
    world_release(&s_w);
    test_world_cleared(&s_w);
    under_gate_build(&s_w, &home);
    CHECK_EQ_INT(under_gate_at(&s_w, 1.0f, 70.0f, 0.5f, &g) && same(&g, &home), 1);
    CHECK_EQ_INT(under_gate_at(&s_w, 5.0f, 70.0f, 0.5f, &g), 0); /* not in it */
    /* Down. */
    CHECK_EQ_INT(under_switch(&s_w, NULL, UNDER_BELOW), 1);
    CHECK_EQ_INT(s_w.dim, UNDER_BELOW);
    for (i = 0; i < WORLD_SLOTS * WORLD_SLOTS; i++)
        loaded += s_w.slots[i / WORLD_SLOTS][i % WORLD_SLOTS].loaded;
    CHECK_EQ_INT(loaded, 0); /* every chunk put away */
    under_arrive(&s_w, &home, pos);
    CHECK_EQ_INT(s_w.dim, UNDER_BELOW);
    CHECK_EQ_INT(under_link()->pair[UNDER_BELOW].linked && same(&under_link()->pair[UNDER_BELOW].over, &home), 1);
    below = under_link()->pair[UNDER_BELOW].below;
    CHECK_EQ_INT(below.at[0] == 0 && below.at[2] == 0, 1); /* under the rift left */
    CHECK_EQ_INT(below.at[1] > UNDER_LAVA_Y && below.at[1] + UNDER_GATE_H < UNDER_CEIL_BOTTOM, 1);
    CHECK_EQ_INT(under_in_rift(&s_w, pos[0], pos[1], pos[2]), 1);
    CHECK_EQ_INT(world_get(&s_w, 8, 110, 8), BLOCK_CINDERROCK); /* the underworld's ground */
    CHECK_EQ_INT(under_gate_at(&s_w, pos[0], pos[1], pos[2], &g) && same(&g, &below), 1);
    /* And home (REQUIRED: the return must land in the world above, at the
     * rift the player went down by). */
    CHECK_EQ_INT(under_switch(&s_w, NULL, UNDER_OVER), 1);
    under_arrive(&s_w, &g, pos);
    CHECK_EQ_INT(s_w.dim, UNDER_OVER);
    CHECK_EQ_INT(world_get(&s_w, 8, 110, 8), BLOCK_AIR); /* the sky, not the underworld's rock */
    CHECK_NEAR(pos[0], 1.0f, 0.001f);
    CHECK_NEAR(pos[1], 70.0f, 0.001f);
    CHECK_NEAR(pos[2], 0.5f, 0.001f);
    CHECK_EQ_INT(under_in_rift(&s_w, pos[0], pos[1], pos[2]), 1); /* rebuilt: the store kept nothing */
    /* Down by the same rift: the same one below. */
    under_switch(&s_w, NULL, UNDER_BELOW);
    under_arrive(&s_w, &home, pos);
    CHECK_EQ_INT(same(&under_link()->pair[UNDER_BELOW].below, &below), 1);
    /* Home with a rift built below elsewhere: still the one gone down by. */
    {
        UnderGate other = { { 40, 60, 40 }, 1 };

        for (i = -1; i <= 1; i++)
            world_load(&s_w, 2 + i, 2);
        under_gate_build(&s_w, &other);
        under_switch(&s_w, NULL, UNDER_OVER);
        under_arrive(&s_w, &other, pos);
        CHECK_EQ_INT(s_w.dim == UNDER_OVER && same(&under_link()->pair[UNDER_BELOW].over, &home), 1);
        CHECK_NEAR(pos[0], 1.0f, 0.001f);
        CHECK_NEAR(pos[2], 0.5f, 0.001f);
    }
    /* A rift whose frame is broken goes out. */
    world_set(&s_w, -1, 71, 0, BLOCK_AIR);
    CHECK_EQ_INT(under_gate_at(&s_w, 1.0f, 70.0f, 0.5f, &g), 0);
    CHECK_EQ_INT(world_get(&s_w, 0, 70, 0), BLOCK_AIR);
    under_reset();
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

static void load_round(int cx, int cz)
{
    int i, k;

    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(&s_w, cx + i, cz + k);
}

/* Each world's chunks in its own folder; under.dat only once the world has
 * been below; reopened below, as saved; old saves unchanged; backups and
 * deleting take under/ too. */
static void saving(void)
{
    UnderGate home = { { 0, 70, 0 }, 0 }, g;
    float pos[3];
    long got;

    wipe(ROOT);
    under_reset();
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    world_release(&s_w);
    world_init(&s_w, 11u);
    CHECK_EQ_INT(under_open(&s_w, &s_sw), 1); /* none: the world above */
    CHECK_EQ_INT(s_w.dim == UNDER_OVER && s_sw.chunks == NULL, 1);
    s_job.n = 0;
    s_job.failed = 0;
    CHECK_EQ_INT(under_job_add(&s_job, &s_sw) && s_job.n == 0, 1); /* an old save stays as it was */
    world_set_store(&s_w, &s_sw.store);
    load_round(0, 0);
    under_gate_build(&s_w, &home);
    world_set(&s_w, 3, 90, 3, BLOCK_GLASS);
    info_write();
    /* Down: the world above saved in its folder, the underworld in under/. */
    CHECK_EQ_INT(under_gate_at(&s_w, 1.0f, 70.0f, 0.5f, &g), 1);
    CHECK_EQ_INT(under_switch(&s_w, &s_sw, UNDER_BELOW), 1);
    CHECK_EQ_INT(s_sw.chunks != NULL && is_dir(W1 "/under"), 1);
    under_arrive(&s_w, &g, pos);
    world_set(&s_w, 3, 90, 3, BLOCK_EMBERGLOW);
    CHECK_EQ_INT(world_save_changed(&s_w), 0);
    CHECK_EQ_INT(save_chunk_read(&s_sw, &s_c, 0, 0) && s_c.blocks[90][3][3] == BLOCK_GLASS, 1);
    CHECK_EQ_INT(save_chunk_read(s_sw.chunks, &s_c, 0, 0) && s_c.blocks[90][3][3] == BLOCK_EMBERGLOW, 1);
    CHECK_EQ_INT(s_c.blocks[UNDER_CEIL_BOTTOM + 5][8][8], BLOCK_CINDERROCK);
    /* under.dat, below. */
    s_job.n = 0;
    CHECK_EQ_INT(under_job_add(&s_job, &s_sw) && s_job.n == 1, 1);
    CHECK_EQ_INT(strstr(s_job.file[0].path, "under.dat") != NULL && strstr(s_job.file[0].path, "/under/") == NULL, 1);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    save_job_end(&s_job, &s_w);
    save_world_close(&s_sw);
    /* Reopened: below, its chunks from under/, the pair kept. */
    under_reset();
    world_release(&s_w);
    world_init(&s_w, 11u);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    CHECK_EQ_INT(under_open(&s_w, &s_sw), 1);
    CHECK_EQ_INT(s_w.dim == UNDER_BELOW && s_sw.chunks != NULL, 1);
    CHECK_EQ_INT(under_link()->pair[UNDER_BELOW].linked && same(&under_link()->pair[UNDER_BELOW].over, &home), 1);
    world_set_store(&s_w, &save_here(&s_sw)->store);
    world_load(&s_w, 0, 0);
    CHECK_EQ_INT(world_get(&s_w, 3, 90, 3), BLOCK_EMBERGLOW);
    /* A damaged under.dat reads as none: the world above. */
    {
        uint8_t buf[UNDER_DAT_SIZE];

        CHECK_EQ_INT(file_read(W1 "/under.dat", buf, sizeof buf), UNDER_DAT_SIZE);
        buf[20] ^= 1;
        CHECK_EQ_INT(file_write(W1 "/under.dat.bad", buf, sizeof buf), 1);
        CHECK_EQ_INT(file_read(W1 "/under.dat.bad", buf, sizeof buf), UNDER_DAT_SIZE);
        {
            UnderLink l = *under_link();

            CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE, &l), 0);
        }
        remove(W1 "/under.dat.bad");
    }
    save_world_close(&s_sw);
    /* Backups copy under/ and under.dat, and put them back. */
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(is_dir(B1 "/under") && file_read(B1 "/under.dat", (uint8_t *)&s_c, UNDER_DAT_SIZE + 8) == UNDER_DAT_SIZE, 1);
    CHECK_EQ_INT(save_under_delete(W1), 1);
    CHECK_EQ_INT(is_dir(W1 "/under"), 0);
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, false), 1);
    under_reset();
    CHECK_EQ_INT(under_open(&s_w, &s_sw) && save_chunk_read(s_sw.chunks, &s_c, 0, 0), 1);
    CHECK_EQ_INT(s_c.blocks[90][3][3], BLOCK_EMBERGLOW);
    save_world_close(&s_sw);
    /* Deleting the world takes under/ with it. */
    got = save_world_delete(ROOT, 1);
    CHECK_EQ_INT(got == 1 && !is_dir(W1) && !is_dir(B1), 1);
    under_reset();
    wipe(ROOT);
}

/* under.dat packs and unpacks; only a whole one reads. */
static void packing(void)
{
    UnderLink a = { UNDER_BELOW, { [UNDER_BELOW] = { true, { { -300, 64, 12 }, 1 }, { { -301, 30, 9 }, 0 } } } }, b;
    uint8_t buf[UNDER_DAT_SIZE];

    under_link_pack(&a, buf);
    memset(&b, 0, sizeof b);
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE, &b), 1);
    CHECK_EQ_INT(b.dim == a.dim && b.pair[UNDER_BELOW].linked && same(&a.pair[UNDER_BELOW].over, &b.pair[UNDER_BELOW].over) &&
                     same(&a.pair[UNDER_BELOW].below, &b.pair[UNDER_BELOW].below),
                 1);
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE - 1, &b), 0);
    buf[8] = 7; /* a world that is not there */
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE, &b), 0);
}

void test_under_link(void)
{
    packing();
    crossing();
    saving();
}
