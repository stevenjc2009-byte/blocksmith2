#include <stdio.h>
#include <string.h>

#include "dim.h"
#include "srvbots.h"
#include "test.h"
#include "test_dim1.h"
#include "under.h"
#include "under_link.h"
#include "under_portal.h"

/* DIM-1: the table's own parts. under.dat v2 keeps a pair of rifts per
 * dimension and still reads a v1 file; a server's under/world.dat written
 * before DIM-1 ("BS2D", a 52-byte link) loads, and saves again as the new
 * one. */

static bool same(const UnderGate *a, const UnderGate *b)
{
    return a->at[0] == b->at[0] && a->at[1] == b->at[1] && a->at[2] == b->at[2] && a->axis == b->axis;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

static void rows(void)
{
    CHECK_EQ_INT((int)DIM_HOME == (int)UNDER_OVER && (int)DIM_UNDER == (int)UNDER_BELOW, 1);
    CHECK_EQ_INT(dim_ok(DIM_HOME) && dim_ok(DIM_UNDER), 1);
    CHECK_EQ_INT(dim_ok(-1) || dim_ok(DIM_COUNT), 0);
    CHECK_EQ_INT(dim_info(DIM_HOME)->gen == NULL && dim_info(DIM_HOME)->sky_light && dim_info(DIM_HOME)->day, 1);
    CHECK_EQ_INT(dim_info(DIM_UNDER)->gen == under_gen_chunk && !dim_info(DIM_UNDER)->sky_light, 1);
    CHECK_EQ_INT(strcmp(dim_info(DIM_UNDER)->folder, "under"), 0); /* old saves' folder */
    CHECK_EQ_INT(dim_info(DIM_COUNT) == dim_info(DIM_HOME) && dim_info(-5) == dim_info(DIM_HOME), 1);
}

/* v2 round trip; a v1 under.dat (test_dim1.c's) repacks as v2, the same. */
static void link_v2(const uint8_t *v1, long n1)
{
    UnderLink a, b;
    uint8_t buf[UNDER_DAT_SIZE];

    memset(&a, 0, sizeof a);
    CHECK_EQ_INT(under_link_unpack(v1, n1, &a), 1);
    under_link_pack(&a, buf);
    CHECK_EQ_INT(buf[4], 2); /* version 2 */
    memset(&b, 0, sizeof b);
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE, &b), 1);
    CHECK_EQ_INT(b.dim == a.dim && b.pair[DIM_UNDER].linked, 1);
    CHECK_EQ_INT(same(&a.pair[DIM_UNDER].over, &b.pair[DIM_UNDER].over), 1);
    CHECK_EQ_INT(same(&a.pair[DIM_UNDER].below, &b.pair[DIM_UNDER].below), 1);
    CHECK_EQ_INT(b.pair[DIM_UNDER].over.at[0], -300);
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE - 4, &b), 0); /* cut short */
    put32(buf + 12, DIM_COUNT); /* more pairs than dimensions */
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE, &b), 0);
}

/* Left from nowhere (not a dimension): a new rift, no pair touched. */
static void arrive_bad(void)
{
    static World w;
    UnderLink l;
    UnderGate g = { { 0, 70, 0 }, 0 };
    float pos[3];
    int i, k;

    memset(&l, 0, sizeof l);
    world_init(&w, 2026);
    for (k = -1; k <= 1; k++)
        for (i = -1; i <= 1; i++)
            world_load(&w, i, k);
    under_arrive_link(&w, &l, 9, &g, pos);
    CHECK_EQ_INT(l.pair[DIM_UNDER].linked, 0);
    CHECK_EQ_INT(under_switch(&w, NULL, DIM_COUNT), 0); /* no such world: stays */
    CHECK_EQ_INT(w.dim, DIM_HOME);
    under_reset();
    world_release(&w);
}

/* A new rift below stands on the first floor up from the lava sea's top
 * (UNDER_LAVA_Y + 3, as before the table); with no floor there, in rock
 * at UNDER_LAVA_Y + 6. Above, on the ground from the top down. */
/* A store keeping chunk (0, 0) only (under_arrive_link() loads again). */
static Chunk s_kept;
static bool s_has;

static bool kept_load(void *ctx, Chunk *c, int cx, int cz)
{
    (void)ctx;
    if (!s_has || cx != 0 || cz != 0)
        return false;
    *c = s_kept;
    return true;
}

static bool kept_save(void *ctx, const Chunk *c, int cx, int cz)
{
    (void)ctx;
    if (cx == 0 && cz == 0) {
        s_kept = *c;
        s_has = true;
    }
    return true;
}

static void gate_floor(void)
{
    static World w;
    static const int floors[3][2] = { { DIM_UNDER, UNDER_LAVA_Y + 3 }, { DIM_UNDER, -1 }, { DIM_HOME, 40 } };
    static const int want[3] = { UNDER_LAVA_Y + 4, UNDER_LAVA_Y + 6, 41 };
    UnderLink l;
    UnderGate g = { { 4, 70, 4 }, 0 };
    float pos[3];
    int t, i, k, y;

    for (t = 0; t < 3; t++) {
        static const WorldStore store = { kept_load, kept_save, NULL };

        memset(&l, 0, sizeof l);
        s_has = false;
        world_init(&w, 2026);
        world_set_store(&w, &store);
        w.dim = floors[t][0];
        for (k = -1; k <= 1; k++)
            for (i = -1; i <= 1; i++)
                world_load(&w, i, k);
        for (y = 1; y < WORLD_HEIGHT; y++) /* the column: air but its floor */
            world_set(&w, 4, y, 4, y == floors[t][1] || (floors[t][0] == DIM_HOME && y == 20) ? BLOCK_STONE : BLOCK_AIR);
        l.pair[DIM_UNDER].below = g;
        under_arrive_link(&w, &l, DIM_UNDER, &g, pos);
        CHECK_EQ_INT(t < 2 ? l.pair[DIM_UNDER].below.at[1] : l.pair[DIM_UNDER].over.at[1], want[t]);
        world_release(&w);
    }
}

/* A server's under/world.dat as v0.4 wrote it: "BS2D", the v1 link, three
 * empty blobs, no one below, the CRC. */
static void old_server(const uint8_t *v1, long n1)
{
    uint8_t f[4 + 52 + 12 + 4 + 4], again[UNDER_DAT_SIZE], first[UNDER_DAT_SIZE];
    char path[300];
    FILE *fp;

    memset(f, 0, sizeof f);
    put32(f, 0x44325342u);
    memcpy(f + 4, v1, (size_t)n1);
    put32(f + sizeof f - 4, save_crc32(f, sizeof f - 4));
    bots_wipe();
    snprintf(path, sizeof path, "%s/under", BOTS_ROOT);
    srv_mkdir(path);
    snprintf(path, sizeof path, "%s/under/world.dat", BOTS_ROOT);
    fp = fopen(path, "wb");
    CHECK_EQ_INT(fp != NULL && fwrite(f, 1, sizeof f, fp) == sizeof f, 1);
    if (fp)
        fclose(fp);
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->link.dim == DIM_UNDER && g_srv->link.pair[DIM_UNDER].linked, 1);
    CHECK_EQ_INT(g_srv->link.pair[DIM_UNDER].over.at[0] == -300 && g_srv->link.pair[DIM_UNDER].below.at[1] == 30, 1);
    under_link_pack(&g_srv->link, first);
    bots_server_stop(); /* saved as "BS2E" */
    CHECK_EQ_INT(bots_server(false), 1);
    under_link_pack(&g_srv->link, again);
    CHECK_EQ_INT(memcmp(first, again, UNDER_DAT_SIZE), 0);
    bots_server_stop();
    bots_wipe();
}

void test_dim_parts(const uint8_t *v1, long n1)
{
    rows();
    link_v2(v1, n1);
    arrive_bad();
    gate_floor();
    old_server(v1, n1);
}
