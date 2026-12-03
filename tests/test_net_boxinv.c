#include <string.h>

#include "net_msg.h"
#include "netclient.h"
#include "test.h"

/* bugs-4: a chest slot goes to the server at once, so the bag goes in the
 * same tick (a chest filled from the bag, then a crash or a leave inside
 * the second the bag waits, kept the item in both). */

static NetClient s_nc;

static void playing(void)
{
    uint8_t id[NET_ID_BYTES] = {5}, outfit[NET_OUTFIT] = {0};
    uint8_t buf[512];
    NetWelcome wm;
    NetW w;
    const uint8_t *o;

    netclient_init(&s_nc, id, "box", outfit);
    netclient_start(&s_nc);
    netclient_sent(&s_nc, netclient_out(&s_nc, &o));
    memset(&wm, 0, sizeof wm);
    strcpy(wm.name, "BOX");
    wm.slot = 3;
    wm.seed = 77;
    wm.view = 6;
    wm.daytime = 1234;
    netw_init(&w, buf, sizeof buf);
    net_put_welcome(&w, &wm);
    CHECK_EQ_INT(netclient_feed(&s_nc, w.p, w.n), 1);
    CHECK_EQ_INT(s_nc.phase, NETC_PLAYING);
    netclient_sent(&s_nc, netclient_out(&s_nc, &o)); /* nothing else waits */
}

/* The order of message types in the out buffer. */
static int types(int *t, int cap)
{
    const uint8_t *o;
    int n = netclient_out(&s_nc, &o), at = 0, k = 0;

    while (at + 3 <= n && k < cap) {
        int len = o[at] | o[at + 1] << 8;

        t[k++] = o[at + 2];
        at += 2 + len;
    }
    return k;
}

static void bag_with(NetSlot *inv, int id, int count)
{
    memset(inv, 0, NET_INV_SLOTS * sizeof *inv);
    inv[0].id = (uint16_t)id;
    inv[0].count = (uint16_t)count;
}

void test_net_boxinv(void)
{
    NetSlot inv[NET_INV_SLOTS];
    int t[8], k;

    playing();
    bag_with(inv, 0, 0); /* the item left the bag ... */
    inv[1].id = 3;
    inv[1].count = 1;
    netclient_set_inv(&s_nc, inv);
    netclient_box_slot(&s_nc, 1, 70, 1, 0, 4, 5); /* ... into the chest */
    k = types(t, 8);
    CHECK_EQ_INT(k, 2); /* the slot and the bag, this tick */
    CHECK_EQ_INT(s_nc.inv_new, 0);
    CHECK_EQ_INT(k >= 1 && t[0] == NET_C_INV, 1); /* the bag leaves first: the item is never in both */
    CHECK_EQ_INT(k >= 2 && t[1] == NET_C_BOX_SLOT, 1);

    playing(); /* leaving inside the second */
    bag_with(inv, 7, 2);
    netclient_set_inv(&s_nc, inv);
    netclient_bye(&s_nc);
    k = types(t, 8);
    CHECK_EQ_INT(k, 2);
    CHECK_EQ_INT(k >= 1 && t[0] == NET_C_INV, 1);
    CHECK_EQ_INT(k >= 2 && t[1] == NET_C_BYE, 1);

    playing(); /* the chest shut with the bag changed */
    bag_with(inv, 9, 1);
    netclient_set_inv(&s_nc, inv);
    netclient_box_close(&s_nc);
    k = types(t, 8);
    CHECK_EQ_INT(k >= 1 && t[0] == NET_C_INV, 1);

    playing(); /* nothing changed: no bag sent for a slot */
    netclient_box_slot(&s_nc, 1, 70, 1, 0, 4, 5);
    CHECK_EQ_INT(types(t, 8), 1);
    netclient_free(&s_nc);
}
