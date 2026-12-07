#ifndef SRV_MORE_H
#define SRV_MORE_H

#include <stdbool.h>
#include <stdint.h>

#include "net_msg.h"

/* The v0.4.0 server picks (srv.h holds one SrvExtra in Server and one
 * SrvConnEx in each SrvConn):
 *  MP-1 fighting other players (srv_pvp.c): server.cfg "pvp = on" (off by
 *   default; an admin's !PVP ON/OFF turns it for the run). R on a player
 *   (NET_C_PVP) in reach, both alive and in one world, hurts them as R on
 *   a monster would hurt it (creature_damage() of what is held), pushed
 *   away (NET_S_HURT; their armor takes its share on their side); a death
 *   within SRV_PVP_KILL_SECS of such a hit is told to all in chat. */

#define SRV_PVP_EVERY 0.4f    /* seconds between one player's hits on players */
#define SRV_PVP_KILL_SECS 8.0 /* a death this soon after a player's hit is theirs */

typedef struct {
    bool pvp; /* MP-1: players may hurt each other now */
} SrvExtra;

typedef struct {
    double pvp_at;     /* MP-1: when it last hit a player */
    int pvp_by;        /* the slot + 1 of the player that last hit it, 0 none */
    double pvp_by_at;  /* and when */
    bool was_dead;     /* dead at the last step (its death told once) */
} SrvConnEx;

struct Server;
struct SrvConn;
/* srv_cfg.c: "on", "yes", "true" or "1"; server.cfg keys srv_config_read()
 * does not know (MP-1 pvp). */
bool srv_cfg_on(const char *value);
struct SrvConfig;
void srv_config_more(struct SrvConfig *cfg, const char *key, const char *value);
/* srv_play.c: chat from `from` (a slot or NET_FROM_SERVER) to every player,
 * or to one. */
void srv_chat_all(struct Server *s, int from, const char *text);
void srv_chat_to(struct SrvConn *c, const char *text);
/* srv_pvp.c: NET_C_PVP; each tick: deaths told. */
bool srv_pvp_msg(struct Server *s, struct SrvConn *c, const uint8_t *p, int n);
void srv_more_step(struct Server *s);

#endif
