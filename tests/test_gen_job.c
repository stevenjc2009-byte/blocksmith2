#include <string.h>

#include "chunk_state.h"
#include "gen_job.h"
#include "ruins.h"
#include "seed.h"
#include "stream_work.h"
#include "structure.h"
#include "test.h"
#include "village_site.h"
#include "world.h"
#include "worldgen.h"

/* hitch- group: a new chunk's village and ruin plans made a piece at a time
 * over frames (gen_job.h) before its load. A plan made inside a load cost
 * that frame 66 ms in Azahar. Made in pieces, every plan and every chunk
 * must come out exactly as made at once, and the load must plan nothing. */

#define MOST_PIECES 200000 /* far more than any chunk needs */

static Chunk s_a, s_b;
static World s_w;

/* Pieces until chunk (cx, cz) needs nothing more; *made the plans
 * village_get() and ruin_get() made meanwhile. other: plan that village
 * region at once between pieces, as a load elsewhere might. */
static int prep(uint32_t seed, int cx, int cz, const int *other, int *made)
{
    int n = 0, m0 = village_cache_made() + ruin_cache_made();
    VillagePlan tmp;

    while (!gen_job_prep(seed, cx, cz) && n < MOST_PIECES) {
        n++;
        if (other != NULL)
            village_plan(seed, other[0], other[1], &tmp);
    }
    *made = village_cache_made() + ruin_cache_made() - m0;
    return n;
}

static void gen(Chunk *c, uint32_t seed, int cx, int cz)
{
    memset(c, 0, sizeof *c);
    chunk_state_clear(c);
    world_gen_chunk(c, seed, cx, cz);
}

/* Chunk (cx, cz) made after its plans in pieces (caches cold) is the chunk
 * made at once; its load plans nothing. Returns the pieces. */
static int same_chunk(uint32_t seed, int cx, int cz, const int *other)
{
    int n, made;

    structure_cache_clear();
    gen(&s_a, seed, cx, cz);
    structure_cache_clear();
    gen_job_reset();
    n = prep(seed, cx, cz, other, &made);
    CHECK_EQ_INT(n < MOST_PIECES, 1);
    CHECK_EQ_INT(made, 0); /* the job planned it all, not village_get() / ruin_get() */
    made = village_cache_made() + ruin_cache_made();
    gen(&s_b, seed, cx, cz);
    CHECK_EQ_INT(village_cache_made() + ruin_cache_made() - made, 0); /* the load planned nothing */
    CHECK_EQ_INT(memcmp(&s_a, &s_b, sizeof s_a), 0);
    return n;
}

/* Chunks on and round the region borders (villages 24 chunks, ruins 12),
 * and the two whose plans cost seed 2026's longest loads on a PC. */
static void gj_chunks(uint32_t seed)
{
    static const int k_at[] = { -25, -24, -23, -13, -12, -1, 0, 1, 11, 12, 23, 24 };
    static const int k_hot[][2] = { { -24, -9 }, { -48, -9 } };
    int i, j, most = 0, n;

    for (j = 0; j < 12; j++)
        for (i = 0; i < 12; i++) {
            n = same_chunk(seed, k_at[i], k_at[j], NULL);
            most = n > most ? n : most;
        }
    for (i = 0; i < 2; i++)
        same_chunk(seed, k_hot[i][0], k_hot[i][1], NULL);
    CHECK_EQ_INT(most > 40, 1); /* cold plans do take many pieces */
}

/* A village region from (rx, rz) north to south that has a village, in
 * at[]; its plan in *p. */
static void with_village(uint32_t seed, int rx, int rz, int at[2], VillagePlan *p)
{
    at[0] = rx;
    at[1] = rz;
    while (!village_plan(seed, at[0], at[1], p) && at[1] < rz + 6)
        at[1]++;
    CHECK_EQ_INT(p->valid, 1);
}

/* Another village planned at once between every two pieces (taking the
 * site grid the job is filling, and the plaza and paths it marks): still
 * the same, for a chunk whose own village is built (its paths and
 * buildings look at what is marked) and for others. */
static void gj_interleaved(uint32_t seed)
{
    int k_other[2], k_own[2];
    VillagePlan p, q;

    with_village(seed, 3, -3, k_other, &p);
    with_village(seed, -3, -3, k_own, &q);
    same_chunk(seed, structure_floor_div(q.cx, CHUNK_SIZE), structure_floor_div(q.cz, CHUNK_SIZE),
               k_other);
    same_chunk(seed, -24, -9, k_other);
    same_chunk(seed, 30, 30, k_other);
}

/* The site grid the job filled in pieces for a village's last try is the
 * grid site_load() fills at once, all of it, corners too. */
static void gj_grid(uint32_t seed)
{
    static uint8_t s_h[SITE_SIZE][SITE_SIZE], s_l[SITE_SIZE][SITE_SIZE];
    int at[2], x, z, made, bad = 0;
    VillagePlan q;

    with_village(seed, -3, -3, at, &q);
    structure_cache_clear();
    gen_job_reset();
    prep(seed, structure_floor_div(q.cx, CHUNK_SIZE), structure_floor_div(q.cz, CHUNK_SIZE), NULL,
         &made);
    for (z = 0; z < SITE_SIZE; z++)
        for (x = 0; x < SITE_SIZE; x++) {
            s_h[z][x] = (uint8_t)site_height(q.cx - SITE_HALF + x, q.cz - SITE_HALF + z);
            s_l[z][x] = site_land(q.cx - SITE_HALF + x, q.cz - SITE_HALF + z);
        }
    site_load(seed, q.cx, q.cz);
    for (z = 0; z < SITE_SIZE; z++)
        for (x = 0; x < SITE_SIZE; x++)
            bad += s_h[z][x] != (uint8_t)site_height(q.cx - SITE_HALF + x, q.cz - SITE_HALF + z) ||
                   s_l[z][x] != site_land(q.cx - SITE_HALF + x, q.cz - SITE_HALF + z);
    CHECK_EQ_INT(bad, 0);
}

/* Every plan the job puts in the caches is the plan made at once. */
static void gj_plans(uint32_t seed)
{
    int rx, rz, made, m0;

    for (rz = -3; rz <= 3; rz++)
        for (rx = -3; rx <= 3; rx++) {
            const int vs = VILLAGE_REGION_CHUNKS, rs = RUIN_REGION_CHUNKS;
            VillagePlan v;
            RuinPlan r;
            const VillagePlan *vg;
            const RuinPlan *rg;

            structure_cache_clear();
            gen_job_reset();
            prep(seed, rx * vs + vs / 2, rz * vs + vs / 2, NULL, &made);
            prep(seed, rx * rs + rs / 2, rz * rs + rs / 2, NULL, &made);
            m0 = village_cache_made() + ruin_cache_made();
            vg = village_get(seed, rx, rz);
            rg = ruin_get(seed, rx, rz);
            CHECK_EQ_INT(village_cache_made() + ruin_cache_made() - m0, 0);
            CHECK_EQ_INT(village_plan(seed, rx, rz, &v) == (vg != NULL), 1);
            CHECK_EQ_INT(ruin_plan(seed, rx, rz, &r) == (rg != NULL), 1);
            CHECK_EQ_INT(vg == NULL || memcmp(vg, &v, sizeof v) == 0, 1);
            CHECK_EQ_INT(rg == NULL || memcmp(rg, &r, sizeof r) == 0, 1);
        }
}

/* A walk with warm caches (cleared only at its start): each chunk the same
 * as made at once from cold caches. */
static void gj_walk(uint32_t seed)
{
    uint32_t want[80];
    int k, made, i;

    for (k = 0; k < 80; k++) {
        structure_cache_clear();
        gen(&s_a, seed, -60 + k, -9 + (k % 3));
        want[k] = 2166136261u;
        for (i = 0; i < (int)sizeof s_a; i++)
            want[k] = (want[k] ^ ((const uint8_t *)&s_a)[i]) * 16777619u;
    }
    structure_cache_clear();
    gen_job_reset();
    for (k = 0; k < 80; k++) {
        uint32_t h = 2166136261u;

        prep(seed, -60 + k, -9 + (k % 3), NULL, &made);
        CHECK_EQ_INT(made, 0);
        made = village_cache_made() + ruin_cache_made();
        gen(&s_b, seed, -60 + k, -9 + (k % 3));
        CHECK_EQ_INT(village_cache_made() + ruin_cache_made() - made, 0);
        for (i = 0; i < (int)sizeof s_b; i++)
            h = (h ^ ((const uint8_t *)&s_b)[i]) * 16777619u;
        CHECK_EQ_INT(h == want[k], 1);
    }
}

/* ---- the stream: a load waits for its prep ---- */

typedef struct {
    int preps, loads, wait; /* wait: preps a chunk takes */
} Ops;

static uint64_t o_now(void *ctx) { (void)ctx; return 0; }
static bool o_busy(void *ctx) { (void)ctx; return false; }
static void o_begin(void *ctx, int cx, int cz) { (void)ctx; (void)cx; (void)cz; }
static bool o_piece(void *ctx) { (void)ctx; return true; }

static void o_load(void *ctx, int cx, int cz)
{
    Ops *o = ctx;

    o->loads++;
    o->preps = 0;
    world_load(&s_w, cx, cz);
}

static bool o_prep(void *ctx, int cx, int cz)
{
    Ops *o = ctx;

    (void)cx;
    (void)cz;
    return o->preps++ >= o->wait;
}

static void gj_stream(void)
{
    StreamWorkOps ops = { o_now, o_busy, o_load, o_begin, o_piece, NULL };
    bool meshed[WORLD_SLOTS][WORLD_SLOTS];
    StreamBudget b;
    Ops o = { 0, 0, 3 };
    int f;

    memset(meshed, 1, sizeof meshed);
    world_init(&s_w, 7);
    ops.ctx = &o;
    for (f = 0; f < 4; f++) { /* one piece a frame: three preps, then the load */
        stream_budget_start(&b, 0, 0, 1);
        CHECK_EQ_INT(stream_work_prep(&s_w, meshed, 0, 0, STREAM_VIEW_DEFAULT, &b, &ops, o_prep), 1);
        CHECK_EQ_INT(b.done, 1);
        CHECK_EQ_INT(o.loads, f == 3);
    }
    stream_budget_start(&b, 0, 0, 8); /* eight pieces: preps count as pieces */
    stream_work_prep(&s_w, meshed, 0, 0, STREAM_VIEW_DEFAULT, &b, &ops, o_prep);
    CHECK_EQ_INT(o.loads, 3);
    world_release(&s_w);
}

void test_gen_job(void)
{
    uint32_t seed;

    seed_from_text("2026", &seed);
    gj_chunks(seed);
    gj_interleaved(seed);
    gj_grid(seed);
    gj_plans(seed);
    gj_walk(seed);
    gj_chunks(12345u);
    gj_stream();
    structure_cache_clear();
    gen_job_reset();
}
