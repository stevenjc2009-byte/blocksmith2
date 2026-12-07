#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "chest_pair.h"
#include "furnace.h"
#include "invsort.h"
#include "netbox.h"
#include "srvbots.h"
#include "test.h"

/* mp-: a chest or furnace open on a server, as the game keeps it
 * (netbox.h) against the real server: both halves of a double chest come
 * and go back, nothing is taken from it before they come, and a furnace's
 * progress runs on between the server's messages, which come seldom. */

enum { A, B };

static int s_x, s_y, s_z;     /* A's feet cell */
static Boxes s_cb;            /* the client's boxes */
static NetBoxSync s_nb;
static Chest s_ch;
static int s_boxes_told;      /* NETC_EV_BOX to A */

static void on_event(int b, const NetEvent *ev)
{
    if (b != A || ev->type != NETC_EV_BOX)
        return;
    s_boxes_told++;
    netbox_take(&s_nb, &g_bot[A].nc.box_ring[ev->slot % NETC_BOX_RING], &s_cb);
}

/* secs of the game's frames: sync, the furnace's own step, the network. */
static void frames(double secs)
{
    for (; secs > 0.0; secs -= 0.05) {
        netbox_sync(&s_nb, &g_bot[A].nc, &s_ch, &s_cb);
        netbox_step(&s_nb, &s_cb, 0.05f);
        bots_run(0.05);
    }
}

static void put(int x, int y, int z, int block)
{
    netclient_edit(&g_bot[A].nc, x, y, z, block, 0);
}

static Box *srv_box(int x, int y, int z)
{
    return box_at(&g_srv->dim[0].world.boxes, x, y, z);
}

static Box *cl_box(int x, int y, int z)
{
    return box_at(&s_cb, x, y, z);
}

static void double_chest(void)
{
    int x = s_x + 1, y = s_y, z = s_z + 2, k, twin[3];
    const SrvConn *c = g_srv->player[g_bot[A].nc.welcome.slot];
    Box *sb;

    for (k = 0; k <= 3; k++) {
        put(x + k, y - 1, z, BLOCK_STONE);
        put(x + k, y, z, BLOCK_AIR);
        put(x + k, y + 1, z, BLOCK_AIR);
    }
    put(x, y, z, BLOCK_CHEST);
    put(x + 1, y, z, BLOCK_CHEST);
    bots_run(0.3);
    CHECK_EQ_INT(chest_partner(&g_srv->dim[0].world, x, y, z, twin) && twin[0] == x + 1, 1);
    sb = box_get(&g_srv->dim[0].world.boxes, x + 1, y, z); /* the other half holds 7 dirt */
    sb->block[4] = BLOCK_DIRT;
    sb->count[4] = 7;
    box_get(&s_cb, x + 1, y, z)->block[4] = BLOCK_SAND; /* what the client had: stale */
    box_get(&s_cb, x + 1, y, z)->count[4] = 1;

    memset(&s_ch, 0, sizeof s_ch);
    s_ch.open = s_ch.twin = true;
    s_ch.x = x, s_ch.y = y, s_ch.z = z;
    s_ch.tx = x + 1, s_ch.ty = y, s_ch.tz = z;
    CHECK_EQ_INT(netbox_waiting(&s_nb, &s_ch), 1); /* opened: nothing has come */
    netbox_sync(&s_nb, &g_bot[A].nc, &s_ch, &s_cb);
    CHECK_EQ_INT(netbox_waiting(&s_nb, &s_ch), 1); /* asked: still nothing */
    frames(0.5);
    CHECK_EQ_INT(netbox_waiting(&s_nb, &s_ch), 0);
    CHECK_EQ_INT(s_boxes_told, 2);
    CHECK_EQ_INT(c->box[0].open && c->box[1].open, 1);
    CHECK_EQ_INT(cl_box(x + 1, y, z)->block[4] == BLOCK_DIRT && cl_box(x + 1, y, z)->count[4] == 7, 1);

    /* moved here, in both halves: the server has it */
    cl_box(x + 1, y, z)->block[4] = BLOCK_AIR;
    cl_box(x + 1, y, z)->count[4] = 0;
    cl_box(x + 1, y, z)->block[0] = BLOCK_DIRT;
    cl_box(x + 1, y, z)->count[0] = 7;
    cl_box(x, y, z)->block[3] = BLOCK_COBBLESTONE;
    cl_box(x, y, z)->count[3] = 2;
    frames(0.3);
    CHECK_EQ_INT(sb->count[4] == 0 && sb->block[0] == BLOCK_DIRT && sb->count[0] == 7, 1);
    CHECK_EQ_INT(srv_box(x, y, z) && srv_box(x, y, z)->block[3] == BLOCK_COBBLESTONE, 1);
    CHECK_EQ_INT(srv_box(x, y, z) && srv_box(x, y, z)->count[3] == 2, 1);

    /* B opens the other half: it sees what A put there */
    netclient_box_open(&g_bot[B].nc, x + 1, y, z);
    bots_run(0.3);
    CHECK_EQ_INT(g_bot[B].nc.box.slot[0].id == BLOCK_DIRT && g_bot[B].nc.box.slot[0].count == 7, 1);
    netclient_box_close(&g_bot[B].nc);

    s_ch.open = false; /* shut: both shut on the server */
    frames(0.2);
    CHECK_EQ_INT(c->box[0].open || c->box[1].open, 0);

    /* a barrel is a box on a server too (it was never sent: it waited for ever) */
    put(x + 3, y, z, BLOCK_BARREL);
    bots_run(0.3);
    memset(&s_ch, 0, sizeof s_ch);
    s_ch.open = s_ch.barrel = true;
    s_ch.x = x + 3, s_ch.y = y, s_ch.z = z;
    frames(0.5);
    CHECK_EQ_INT(netbox_waiting(&s_nb, &s_ch), 0);
    { /* UI-4: SORT changes every slot in one frame: all of them reach the server */
        Box *cb = cl_box(x + 3, y, z), *sv = srv_box(x + 3, y, z);

        for (k = 0; k < BOX_SLOTS; k++) {
            cb->block[k] = k % 3 == 0 ? BLOCK_DIRT : k % 3 == 1 ? BLOCK_STONE : BLOCK_AIR;
            cb->count[k] = cb->block[k] == BLOCK_AIR ? 0 : 1 + k;
        }
        frames(0.3);
        inv_sort(cb->block, cb->count, BOX_SLOTS);
        CHECK_EQ_INT(cb->block[0] == BLOCK_DIRT && cb->block[BOX_SLOTS - 1] == BLOCK_AIR, 1);
        frames(0.3);
        CHECK_EQ_INT(sv != NULL && memcmp(sv->block, cb->block, sizeof cb->block) == 0 &&
                         memcmp(sv->count, cb->count, sizeof cb->count) == 0, 1);
    }
    s_ch.open = false;
    frames(0.2);
}

/* A furnace cooking: its progress here keeps with the server's though
 * the server sends it alone only every SRV_BOX_TICK. */
static void furnace(void)
{
    int x = s_x + 4, y = s_y, z = s_z + 2, i, told, worst = 0;
    Box *sb, *cb;

    put(x, y, z, BLOCK_FURNACE);
    bots_run(0.3);
    sb = box_get(&g_srv->dim[0].world.boxes, x, y, z);
    sb->block[FURNACE_IN] = BLOCK_COBBLESTONE;
    sb->count[FURNACE_IN] = 5;
    sb->block[FURNACE_FUEL] = BLOCK_PLANKS;
    sb->count[FURNACE_FUEL] = 4;
    memset(&s_ch, 0, sizeof s_ch);
    s_ch.open = s_ch.oven = true;
    s_ch.x = x, s_ch.y = y, s_ch.z = z;
    frames(0.5);
    CHECK_EQ_INT(netbox_waiting(&s_nb, &s_ch), 0);
    cb = cl_box(x, y, z);
    CHECK_EQ_INT(cb != NULL && cb->burn > 0, 1); /* lit */
    told = s_boxes_told;
    for (i = 0; i < 80 && cb; i++) { /* 4 s */
        frames(0.05);
        worst = abs(cb->cook - sb->cook) > worst ? abs(cb->cook - sb->cook) : worst;
    }
    CHECK_EQ_INT(worst < 250, 1);           /* within a few frames of the server's */
    CHECK_EQ_INT(s_boxes_told - told <= 3, 1); /* was 8 (twice a second) */
    CHECK_EQ_INT(cb && sb->count[FURNACE_IN] == cb->count[FURNACE_IN], 1); /* the slots: the server's */
    s_ch.open = false;
    frames(0.2);
}

void test_server_box(void)
{
    memset(&s_cb, 0, sizeof s_cb);
    netbox_reset(&s_nb);
    s_boxes_told = 0;
    g_bots_event = on_event;
    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(A, 0x7F000021u, "boxer", 21), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000022u, "looker", 22), 1);
    s_x = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.x));
    s_y = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.y));
    s_z = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.z));
    bots_move(A, (float)s_x + 0.5f, (float)s_y, (float)s_z + 0.5f);
    bots_move(B, (float)s_x + 0.5f, (float)s_y, (float)s_z - 1.5f);
    bots_run(0.5);
    double_chest();
    furnace();
    g_bots_event = NULL;
    bots_server_stop();
}
