#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "cocoa.h"
#include "dropped.h"
#include "dye.h"
#include "farm.h"
#include "gamemode.h"
#include "item.h"
#include "mesh.h"
#include "save.h"
#include "test.h"
#include "use.h"
#include "world.h"

/* cocoa- group: a pod grows small, medium, ripe on the random tick
 * (farm_grow() picks it), each stage its own size and tile; only a ripe pod
 * drops several beans (a young one, 1), broken or fallen with its log; the
 * stage is the block id, so a chunk file keeps it. Planting: test_dye_use.c. */

#define L 64
#define FRAME (1.0f / 30.0f)

static World s_w;
static Chunk s_a, s_b;
static uint8_t s_buf[SAVE_CHUNK_FILE_MAX];
static MeshVertex s_v[MESH_COCOA_VERTS];
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };

static void ids(void)
{
    int k, s, ok = 1;

    for (k = 0; k < 4; k++) {
        int small = BLOCK_COCOA_SMALL + k, mid = BLOCK_COCOA_MID + k, ripe = BLOCK_COCOA + k;

        ok &= block_cocoa_stage(small) == COCOA_SMALL && block_cocoa_stage(mid) == COCOA_MID &&
              block_cocoa_stage(ripe) == COCOA_RIPE;
        ok &= block_cocoa_next(small) == mid && block_cocoa_next(mid) == ripe && block_cocoa_next(ripe) == BLOCK_AIR;
        ok &= block_cocoa_face(small) == block_cocoa_face(ripe) && block_cocoa_face(mid) == block_cocoa_face(ripe);
        ok &= block_is_cocoa(small) && block_is_cocoa(mid) && block_is_cocoa(ripe);
        for (s = 0; s < 3; s++) {
            int f = block_cocoa_face(ripe), b = block_cocoa_facing_stage(f, s);

            ok &= block_cocoa_stage(b) == s && block_cocoa_face(b) == f;
        }
        ok &= item_drop_of(small) == ITEM_COCOA_BEANS && item_drop_of(mid) == ITEM_COCOA_BEANS;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(block_cocoa_stage(BLOCK_LAPIS_ORE), -1);
    CHECK_EQ_INT(block_cocoa_next(BLOCK_LAPIS_ORE), BLOCK_AIR);
    CHECK_EQ_INT(block_cocoa_facing_stage(FACE_POS_Y, COCOA_SMALL), BLOCK_AIR);
    CHECK_EQ_INT(block_cocoa_facing_stage(FACE_POS_X, 3), BLOCK_AIR);
}

/* Each stage is wider than the one before and has its own tile. */
static void looks(void)
{
    float width[3];
    int s, k, ok = 1;
    static const int k_tile[3] = { TILE_COCOA_SMALL, TILE_COCOA_MID, TILE_COCOA };

    for (s = 0; s < 3; s++) {
        int b = block_cocoa_facing_stage(FACE_POS_X, s);
        float lo = 99.0f, hi = -99.0f;

        ok &= mesh_cocoa(s_v, 0.0f, 0.0f, 0.0f, b, true, 0.0f) == MESH_COCOA_VERTS;
        for (k = 0; k < MESH_COCOA_VERTS; k++) {
            lo = s_v[k].z < lo ? s_v[k].z : lo;
            hi = s_v[k].z > hi ? s_v[k].z : hi;
        }
        width[s] = hi - lo;
        ok &= block_face_tile(b, FACE_POS_X) == k_tile[s];
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(width[0] < width[1] && width[1] < width[2], 1);
    CHECK_NEAR(width[2], 8.0f / 16.0f, 0.001f);
    CHECK_NEAR(width[0], 4.0f / 16.0f, 0.001f);
}

/* The young tiles are drawn (not the slate spare square) and the box's
 * part of each is all pod. */
static void art(void)
{
    int s, x, y, bad = 0, solid = 0;
    static const int k_tile[2] = { TILE_COCOA_SMALL, TILE_COCOA_MID };
    static const int k_lo[2] = { 6, 5 }, k_hi[2] = { 10, 11 }, k_bot[2] = { 8, 10 };
    uint32_t first[2];

    blocktex_build(s_atlas);
    for (s = 0; s < 2; s++) {
        int tx = (k_tile[s] % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (k_tile[s] / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

        first[s] = 0;
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
                int inside = x >= k_lo[s] && x < k_hi[s] && y >= 3 && y < k_bot[s];

                solid += (c & 0xFF) == 0xFF;
                bad += inside && (c & 0xFF) != 0xFF;
                first[s] = first[s] * 31u + c;
            }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(solid > 40, 1);
    CHECK_EQ_INT(first[0] != first[1], 1);
}

/* Breaking a pod at (x, L, 0): how many beans, 1000 for anything else. */
static int beans(int block, int x)
{
    Dropped d;
    int k, n = 0;

    dropped_init(&d);
    use_broke(&d, &k_survival, 2026u, x, L, 0, block, BLOCK_AIR, BLOCK_AIR);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live)
            n += d.d[k].id == ITEM_COCOA_BEANS ? d.d[k].count : 1000;
    return n;
}

static void drops(void)
{
    int k, ok = 1;

    for (k = 0; k < 4; k++)
        ok &= beans(BLOCK_COCOA_SMALL + k, k) == 1 && beans(BLOCK_COCOA_MID + k, k) == 1 &&
              beans(BLOCK_COCOA + k, k) == DYE_COCOA_BEANS;
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(dye_drop_count(1u, 0, 0, 0, BLOCK_COCOA_MID_WEST), 1);
    CHECK_EQ_INT(dye_drop_count(1u, 0, 0, 0, BLOCK_COCOA_WEST), DYE_COCOA_BEANS);
}

static int fallen(int hung)
{
    Dropped d;
    int k, n = 0;

    dropped_init(&d);
    use_hung(&d, &k_survival, 0, L, 0, hung);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live)
            n += d.d[k].id == ITEM_COCOA_BEANS ? d.d[k].count : 1000;
    return n;
}

/* Pods that fall with their log give the same: a young one 1, a ripe one 3. */
static void falling(void)
{
    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_JUNGLE_LOG);
    world_set(&s_w, 1, L, 0, block_cocoa_facing_stage(FACE_POS_X, COCOA_SMALL));
    world_set(&s_w, -1, L, 0, block_cocoa_facing_stage(FACE_NEG_X, COCOA_MID));
    CHECK_EQ_INT(fallen(world_hung(&s_w, 0, L, 0)), 2); /* one bean each */
    world_set(&s_w, 0, L, 1, block_cocoa_facing_stage(FACE_POS_Z, COCOA_RIPE));
    CHECK_EQ_INT(fallen(world_hung(&s_w, 0, L, 0)), 2 + DYE_COCOA_BEANS);
}

/* cocoa_grow(): one stage on, only against its jungle log. */
static void grow_one(void)
{
    int at[3] = { 0 }, small = block_cocoa_facing_stage(FACE_POS_X, COCOA_SMALL);

    test_world_cleared(&s_w);
    world_set(&s_w, 1, L, 0, small);
    CHECK_EQ_INT(cocoa_grow(&s_w, 1, L, 0, at), 0); /* no log behind it */
    CHECK_EQ_INT(world_get(&s_w, 1, L, 0), small);
    world_set(&s_w, 0, L, 0, BLOCK_JUNGLE_LOG);
    CHECK_EQ_INT(cocoa_grow(&s_w, 1, L, 0, at), 1);
    CHECK_EQ_INT(at[0] == 1 && at[1] == L && at[2] == 0, 1);
    CHECK_EQ_INT(block_cocoa_stage(world_get(&s_w, 1, L, 0)), COCOA_MID);
    CHECK_EQ_INT(cocoa_grow(&s_w, 1, L, 0, at), 1);
    CHECK_EQ_INT(world_get(&s_w, 1, L, 0), block_cocoa_facing(FACE_POS_X));
    CHECK_EQ_INT(cocoa_grow(&s_w, 1, L, 0, at), 0); /* ripe stays ripe */
    CHECK_EQ_INT(cocoa_grow(&s_w, 5, L, 5, at), 0); /* not a pod */
}

/* The random tick grows pods small -> medium -> ripe, one stage at a time,
 * none past ripe, and every one gets there. */
static void grows_on_the_tick(void)
{
    FarmClock fc;
    int log, i, k, at[3], bad = 0, ripe = 0, saw_mid = 0, steps = 0, prev[16];

    test_world_cleared(&s_w);
    farm_clock_init(&fc, 4242);
    for (log = 0; log < 4; log++) {
        world_set(&s_w, log * 4, L, 0, BLOCK_JUNGLE_LOG);
        for (i = 0; i < 4; i++) {
            int f = k_sides[i];

            prev[log * 4 + i] = block_cocoa_facing_stage(f, COCOA_SMALL);
            world_set(&s_w, log * 4 + block_face_dx(f), L, block_face_dz(f), prev[log * 4 + i]);
        }
    }
    for (k = 0; k < 6000 * 30; k++) {
        if (!farm_grow(&fc, &s_w, 0, 0, FRAME, at))
            continue;
        steps++;
        for (log = 0; log < 4; log++)
            for (i = 0; i < 4; i++) {
                int x = log * 4 + block_face_dx(k_sides[i]), z = block_face_dz(k_sides[i]);
                int now = world_get(&s_w, x, L, z), *p = &prev[log * 4 + i];

                if (now != *p) {
                    bad += now != block_cocoa_next(*p) || at[0] != x || at[2] != z; /* one stage, where it said */
                    saw_mid |= block_cocoa_stage(now) == COCOA_MID;
                    *p = now;
                }
            }
    }
    for (i = 0; i < 16; i++)
        ripe += block_cocoa_stage(prev[i]) == COCOA_RIPE;
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(saw_mid, 1);
    CHECK_EQ_INT(steps, 32); /* 16 pods, two stages each, nothing after */
    CHECK_EQ_INT(ripe, 16);
}

/* A chunk file keeps every stage and facing. */
static void saves(void)
{
    int s, k, ok = 1;
    long n;

    memset(&s_a, 0, sizeof s_a);
    for (s = 0; s < 3; s++)
        for (k = 0; k < 4; k++)
            s_a.blocks[L][s * 2][k] = (uint8_t)block_cocoa_facing_stage(k_sides[k], s);
    n = (long)save_chunk_pack(&s_a, 1, -1, s_buf);
    memset(&s_b, 0x55, sizeof s_b);
    CHECK_EQ_INT(save_chunk_unpack(s_buf, n, 1, -1, &s_b), 1);
    CHECK_EQ_INT(memcmp(s_a.blocks, s_b.blocks, sizeof s_a.blocks), 0);
    for (s = 0; s < 3; s++)
        for (k = 0; k < 4; k++)
            ok &= block_cocoa_stage(s_b.blocks[L][s * 2][k]) == s &&
                  block_cocoa_face(s_b.blocks[L][s * 2][k]) == k_sides[k];
    CHECK_EQ_INT(ok, 1);
}

void test_cocoa(void)
{
    ids();
    looks();
    art();
    drops();
    falling();
    grow_one();
    grows_on_the_tick();
    saves();
}
