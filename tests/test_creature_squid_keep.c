#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "creature_squid.h"
#include "gen_job.h"
#include "stream.h"
#include "test.h"
#include "water_flow.h"
#include "world.h"
#include "world_coords.h"

/* sq-fix group: squid near the player through the game's own path (main.c
 * at a world's start: world_init(), the water flow attached, the whole
 * view loaded at once as meshes_stream(MESHES_ALL), each load's plans
 * first; then survive_step()'s creatures_watch(), creature_squids_keep(),
 * think and step each frame). Seed 2026 at (-40.5, -57.5), the sea where
 * the emulator saw none: a new world at view 3 and the Old 3DS's most
 * (STREAM_VIEW_MAX), and a world saved before squid (every loaded chunk
 * has made its animals, none of them squid). */

#define SEED 2026u
#define SPOT_X (-40.5f)
#define SPOT_Z (-57.5f)
#define SEEN 24.0f /* blocks across: a squid this near is plainly seen */

static World s_kw;
static WaterFlow s_flow;
static Creatures s_kcs;
static bool s_kmeshed[WORLD_SLOTS][WORLD_SLOTS];

/* As main.c's start: the whole view round (px, pz) loaded in stream order. */
static void start(int view, float px, float pz)
{
    int pcx = block_to_chunk((int)floorf(px)), pcz = block_to_chunk((int)floorf(pz));
    StreamJob job;

    world_release(&s_kw);
    world_init(&s_kw, SEED);
    water_flow_init(&s_flow);
    water_flow_attach(&s_flow, &s_kw);
    memset(s_kmeshed, 0, sizeof s_kmeshed);
    while (stream_next(&s_kw, s_kmeshed, pcx, pcz, view, &job)) {
        int i = world_slot(job.cx), j = world_slot(job.cz);

        if (job.kind == STREAM_LOAD) {
            while (!gen_job_prep(s_kw.seed, job.cx, job.cz))
                ;
            stream_put_away(&s_kw, pcx, pcz, view);
            world_load(&s_kw, job.cx, job.cz);
            s_kmeshed[j][i] = false;
        } else {
            s_kmeshed[j][i] = true; /* no meshes here: marked only */
        }
    }
}

/* survive_step()'s creature calls for n frames, the player at (px, pz).
 * Returns the most squid live at once. */
static int frames(int n, float px, float pz)
{
    int f, most = 0;

    for (f = 0; f < n; f++) {
        creatures_watch(&s_kcs, &s_kw);
        creature_squids_keep(&s_kcs, &s_kw, px, pz);
        creatures_think(&s_kcs, &s_kw, 1.0f / 30.0f);
        creatures_step(&s_kcs, &s_kw, 1.0f / 30.0f);
        most = creature_squids(&s_kcs) > most ? creature_squids(&s_kcs) : most;
    }
    return most;
}

/* Live squid within r blocks across of (px, pz); *dry those not wholly in water. */
static int near(float px, float pz, float r, int *dry)
{
    int k, n = 0;

    *dry = 0;
    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &s_kcs.c[k];
        float dx = c->x - px, dz = c->z - pz;

        if (!c->live || c->kind != CREATURE_SQUID)
            continue;
        *dry += !block_is_water(world_get(&s_kw, (int)floorf(c->x), (int)floorf(c->y + 0.05f), (int)floorf(c->z)));
        n += dx * dx + dz * dz <= r * r;
    }
    return n;
}

static void test_seen_at_start(void)
{
    static const int views[2] = {STREAM_VIEW_DEFAULT, STREAM_VIEW_MAX};
    int v, old, dry;

    for (v = 0; v < 2; v++)
        for (old = 0; old < 2; old++) {
            start(views[v], SPOT_X, SPOT_Z);
            creatures_init(&s_kcs);
            if (old) { /* saved before squid: every chunk made, no squid among them */
                int k;

                creatures_watch(&s_kcs, &s_kw);
                for (k = 0; k < CREATURE_MAX; k++)
                    if (s_kcs.c[k].kind == CREATURE_SQUID)
                        s_kcs.c[k].live = false;
            }
            CHECK_EQ_INT(frames(300, SPOT_X, SPOT_Z) <= CREATURE_SQUID_MAX, 1);
            CHECK_EQ_INT(near(SPOT_X, SPOT_Z, SEEN, &dry) >= CREATURE_GROUP_MIN, 1);
            CHECK_EQ_INT(dry, 0);
        }
}

/* Far squid go, near ones stay; once the first look round is done, none
 * are made under the player's nose; a walk keeps squid near. */
static void test_far_and_near(void)
{
    int k, dry, before;

    start(STREAM_VIEW_DEFAULT, SPOT_X, SPOT_Z);
    creatures_init(&s_kcs);
    frames(300, SPOT_X, SPOT_Z);
    before = near(SPOT_X, SPOT_Z, CREATURE_SQUID_FAR, &dry);
    CHECK_EQ_INT(before > 0, 1);
    for (k = 0; k < CREATURE_MAX - 1; k++)
        if (s_kcs.c[k].live && s_kcs.c[k].kind == CREATURE_SQUID) {
            s_kcs.c[CREATURE_MAX - 1] = s_kcs.c[k]; /* a copy of one squid, moved far off */
            break;
        }
    s_kcs.c[CREATURE_MAX - 1].x = SPOT_X + CREATURE_SQUID_FAR + 2.0f;
    creature_squids_keep(&s_kcs, &s_kw, SPOT_X, SPOT_Z);
    CHECK_EQ_INT(s_kcs.c[CREATURE_MAX - 1].live, 0);
    CHECK_EQ_INT(near(SPOT_X, SPOT_Z, CREATURE_SQUID_FAR, &dry), before);

    for (k = 0; k < CREATURE_MAX; k++) /* the player kills every one */
        if (s_kcs.c[k].kind == CREATURE_SQUID)
            s_kcs.c[k].live = false;
    frames(60, SPOT_X, SPOT_Z); /* the whole square looked at again; 2 s of swimming */
    CHECK_EQ_INT(near(SPOT_X, SPOT_Z, CREATURE_SQUID_NEAR - 6.0f, &dry), 0); /* a group's spread and swim */
    CHECK_EQ_INT(near(SPOT_X, SPOT_Z, CREATURE_SQUID_FAR, &dry) > 0, 1); /* farther off, back */
    CHECK_EQ_INT(dry, 0);
}

void test_creature_squid_keep(void)
{
    test_seen_at_start();
    test_far_and_near();
    world_release(&s_kw);
}
