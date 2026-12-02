#ifndef NETBOX_H
#define NETBOX_H

#include <stdbool.h>

#include "box.h"
#include "chest.h"
#include "netclient.h"

/* mp-: the chest, barrel or furnace open on a server, kept in step with
 * the server's (game_net.c, row 9-15), both halves of a double chest. A
 * box opened is asked for (netclient_box_open(), the other half after);
 * till its slots come (NETC_EV_BOX, netbox_take()) the chest's screen
 * takes no taps (netbox_waiting(), BottomParts.box_wait), so nothing
 * moved is lost under them; after, a slot the player changed goes to the
 * server. A furnace cooks on between the server's messages (it sends its
 * progress alone only every SRV_BOX_TICK): netbox_step() runs a copy and
 * takes only its fire and progress, the slots stay the server's. Pure C,
 * so the PC tests run it. */

#define NETBOX_HALVES 2 /* the box open, and a double chest's other half */

typedef struct {
    bool open;  /* asked the server for */
    bool have;  /* its slots came */
    bool oven;  /* a furnace's */
    int at[3];
    NetSlot sent[NET_BOX_SLOTS]; /* the slots as the server last knew them */
} NetBoxHalf;

typedef struct {
    NetBoxHalf h[NETBOX_HALVES];
} NetBoxSync;

/* Nothing open (a new game). */
void netbox_reset(NetBoxSync *s);

/* Each frame: ch's box (and its other half) open on the server while open
 * here (not an enchanting table's), shut when shut or another opens; a
 * slot changed here since (bs) goes to the server. */
void netbox_sync(NetBoxSync *s, NetClient *nc, const Chest *ch, Boxes *bs);

/* NETC_EV_BOX: nb's slots, fire and progress into bs, if it is one open. */
void netbox_take(NetBoxSync *s, const NetBox *nb, Boxes *bs);

/* NETC_EV_BOX_SLOT: one slot, if its box is one open and came. */
void netbox_take_slot(NetBoxSync *s, const NetBoxSlot *m, Boxes *bs);

/* Is ch open (not a table) with a half whose slots have not come yet? */
bool netbox_waiting(const NetBoxSync *s, const Chest *ch);

/* dt seconds of an open furnace that came: its fire and progress run on
 * (furnace_step() of a copy), its slots left as the server sent them. */
void netbox_step(NetBoxSync *s, Boxes *bs, float dt);

#endif
