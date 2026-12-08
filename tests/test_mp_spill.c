#include <string.h>

#include "block.h"
#include "loot.h"
#include "netclient.h"
#include "shape_world.h"
#include "srvbots.h"
#include "test.h"
#include "test_mp.h"

/* hunt: what a player held when they died on a server lands on the
 * server's ground. The game sends it (game_net_spill()) on RESPAWN, while
 * its last state still says dead: the server must take it then. */

static int lying(int id)
{
    const SrvDim *d = &g_srv->dim[0];
    int i, n = 0;

    for (i = 0; i < DROPPED_MAX; i++)
        n += d->drops.d[i].live && d->drops.d[i].id == id ? d->drops.d[i].count : 0;
    return n;
}

/* hunt: a chest or barrel broken on a server drops itself, as in
 * single play (use_mined()), not only what it held. */
static void box_self(float x, float y, float z)
{
    const int kinds[] = {BLOCK_CHEST, BLOCK_BARREL, BLOCK_DIRT};
    int cx = (int)x + 3, cy = (int)y, cz = (int)z, k;

    for (k = 0; k < (int)(sizeof kinds / sizeof kinds[0]); k++) {
        int before = lying(kinds[k]);

        netclient_edit(&g_bot[0].nc, cx, cy, cz, kinds[k], 0);
        bots_run(0.5);
        CHECK_EQ_INT(world_get(&g_srv->dim[0].world, cx, cy, cz), kinds[k]);
        netclient_edit(&g_bot[0].nc, cx, cy, cz, BLOCK_AIR, 0);
        bots_run(0.1);
        CHECK_EQ_INT(world_get(&g_srv->dim[0].world, cx, cy, cz), BLOCK_AIR);
        CHECK_EQ_INT(lying(kinds[k]) - before, 1);
    }
}

static int all_lying(void)
{
    const SrvDim *d = &g_srv->dim[0];
    int i, n = 0;

    for (i = 0; i < DROPPED_MAX; i++)
        n += d->drops.d[i].live ? d->drops.d[i].count : 0;
    return n;
}

static int box_total(const Box *b)
{
    int s, n = 0;

    for (s = 0; b != NULL && s < BOX_SLOTS; s++)
        n += b->count[s];
    return n;
}

/* A chest the world made with treasure (loot.h) is filled by the server
 * too, whether a player opens it or breaks it shut. */
static void box_loot(float x, float y, float z)
{
    World *w = &g_srv->dim[0].world;
    int cx = (int)x + 2, cy = (int)y, cz = (int)z, before;
    Box want;

    CHECK_EQ_INT(world_set_shape(w, cx, cy, cz, BLOCK_CHEST, LOOT_MARK | LOOT_DUNGEON), 1);
    loot_fill(&want, LOOT_DUNGEON, w->seed, cx, cy, cz);
    CHECK_EQ_INT(box_total(&want) > 0, 1);
    netclient_box_open(&g_bot[0].nc, cx, cy, cz);
    bots_run(0.3);
    CHECK_EQ_INT(box_total(box_at(&w->boxes, cx, cy, cz)), box_total(&want));
    CHECK_EQ_INT(loot_marked(world_shape_state(w, cx, cy, cz)), 0);
    netclient_box_close(&g_bot[0].nc);
    cz += 1; /* a second one, broken without being opened */
    CHECK_EQ_INT(world_set_shape(w, cx, cy, cz, BLOCK_CHEST, LOOT_MARK | LOOT_DUNGEON), 1);
    loot_fill(&want, LOOT_DUNGEON, w->seed, cx, cy, cz);
    before = all_lying();
    netclient_edit(&g_bot[0].nc, cx, cy, cz, BLOCK_AIR, 0);
    bots_run(0.1);
    CHECK_EQ_INT(all_lying() - before, box_total(&want) + 1);
}

void test_mp_spill(void)
{
    float x, y, z;

    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.rules.mode = GAMEMODE_SURVIVAL;
    CHECK_EQ_INT(bots_connect(0, 0x7F000061u, "ALICE", 61), 1);
    x = net_unfix(g_bot[0].nc.welcome.pos.x);
    y = net_unfix(g_bot[0].nc.welcome.pos.y);
    z = net_unfix(g_bot[0].nc.welcome.pos.z);
    bots_move(0, x, y, z);
    bots_run(0.5);
    /* alive: a drop lands (out of pickup reach) */
    netclient_drop(&g_bot[0].nc, BLOCK_DIRT, 3, x + 3.0f, y + 0.5f, z);
    bots_run(0.2);
    CHECK_EQ_INT(lying(BLOCK_DIRT), 3);
    /* dead, RESPAWN tapped: the spill goes before the state that says alive */
    bots_move_flags(0, x, y, z, NET_F_DEAD);
    bots_run(1.0);
    netclient_drop(&g_bot[0].nc, BLOCK_STONE, 5, x + 3.0f, y + 0.5f, z);
    netclient_drop(&g_bot[0].nc, BLOCK_COBBLESTONE, 2, x + 3.0f, y + 0.5f, z);
    bots_move(0, x, y, z);
    bots_run(0.2);
    CHECK_EQ_INT(lying(BLOCK_STONE), 5);
    CHECK_EQ_INT(lying(BLOCK_COBBLESTONE), 2);
    /* still within reach only: one far off is not taken */
    netclient_drop(&g_bot[0].nc, BLOCK_SAND, 1, x + 40.0f, y + 0.5f, z);
    bots_run(0.2);
    CHECK_EQ_INT(lying(BLOCK_SAND), 0);
    box_self(x, y, z);
    box_loot(x, y, z);
    bots_server_stop();
}
