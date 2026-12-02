#ifndef NETMOBS_H
#define NETMOBS_H

#include <stdbool.h>

#include "bag.h"
#include "creature.h"
#include "hotbar.h"
#include "netclient.h"
#include "trade_ui.h"

/* mp-: pets and villagers in a game on a server (game_net.c), whose are
 * they: L on one asks the server (NET_C_USE), a tap on an offer of the
 * trade panel too (NET_C_TRADE, trade_ui_net()), and what it answers is
 * done here: the bone or fish spent, the trade made in the bag. The
 * server's animals come into the game's (game_net_mirror.c) with their
 * collars, jobs and pet bits; a pet of ours has owner NETMOBS_ME (as the
 * one player alone, survive_pet.c), another's NETMOBS_OTHER. Pure C, so
 * the PC tests run it. */

#define NETMOBS_ME 0
#define NETMOBS_OTHER 1

/* L on animal (an index into cs, -1 none) with held in the hand: a bone
 * or fish on a wild pet, or an empty hand on a pet of ours, asks the
 * server. True if it did (L is used). */
bool netmobs_pet_use(NetClient *nc, const Creatures *cs, int held, int animal);

/* One of id spent: the chosen hotbar slot's, else the first held. */
void netmobs_spend(Hotbar *hb, Bag *bag, int id);

/* Each frame: the trade panel shuts once the player at (px, pz) walked
 * off or the villager went (the server stops his trading itself). */
void netmobs_frame(const Creatures *cs, TradeUi *t, float px, float pz);

/* The server's answer. NETC_EV_PET: a bone or fish tried is spent
 * (survival), and true: a burst to show, *tamed or smoke. NETC_EV_TRADED:
 * a trade it made is made here too, and the panel, open on that
 * villager, shows how it went. False for anything else. */
bool netmobs_event(const NetEvent *ev, Hotbar *hb, Bag *bag, TradeUi *t, bool survival, bool *tamed);

#endif
