#ifndef BSBOT_H
#define BSBOT_H

#include <stdbool.h>

#include "netclient.h"
#include "sock.h"

/* mp-: bsbot, PC players for testing a server over real sockets, on the
 * same client core as the 3DS (netclient.h). bsbot.c has the modes,
 * bsbot_play.c the game they play together. */

#define BSBOT_MAX 8

typedef struct {
    NetClient nc;
    Sock s;
    bool gone;      /* its socket closed */
    bool kicked, rejected;
    char why[NET_CHAT_MAX + 1];
    float x, y, z;  /* where it says it is */
    int edits_seen; /* NETC_EV_EDIT events */
    int chats_seen;
    int edit_at[4]; /* watch for an edit here (x, y, z), counted in edit_hits */
    int edit_hits;
    int edit_block; /* the last block sent there */
    int boxes_seen;
    int hurts_seen;                  /* MP-1: NETC_EV_HURT */
    char last_chat[NET_CHAT_MAX + 1]; /* MP-2: the last chat line */
    int marks_seen;                  /* UI-1: NETC_EV_MARK */
    NetMark last_mark;               /* UI-1: the last waypoint told */
} BsBot;

extern uint32_t g_bs_ip;
extern int g_bs_port;
extern uint32_t g_bs_proxy;

/* Connect bot b with lasting id id0 and name; false if no socket. */
bool bsbot_open(BsBot *b, uint8_t id0, const char *name);
void bsbot_close(BsBot *b);
/* Socket bytes both ways and the events, for secs (in 50 ms steps), for
 * all n bots. */
void bsbot_run(BsBot *bots, int n, double secs);
/* Say where it is. */
void bsbot_move(BsBot *b, float x, float y, float z, float yaw);
/* Until all n bots joined (or one was turned away), up to secs. */
bool bsbot_join_all(BsBot *bots, int n, double secs);

/* bsbot_play.c: the game; true if all it checks held. */
bool bsbot_play(int bots, double secs, bool far);

/* bsbot_rift.c (und-): light a rift and go below; join and be below. */
int bsbot_rift(uint8_t id, const char *name);
int bsbot_below(uint8_t id, const char *name);

/* bsbot_more.c (the v0.4.0 picks): two bots, one hits the other; exit 0
 * if the hit hurt exactly when want says it should (MP-1). */
int bsbot_pvp(uint8_t id, bool want);
/* MP-2: a bot types !WHO and !NIGHT: exit 0 if told who is on and, for
 * !NIGHT, made it night (op: the console made it an admin) or refused. */
int bsbot_cmd(uint8_t id, bool op);
/* MP-3: SLPA (id, an admin) makes it night; SLPA, then SLPB go to bed:
 * exit 0 if SLPB was told SLPA is in bed and then all the night slept
 * (the server's sleep = 100). */
int bsbot_sleep(uint8_t id);
/* MP-5: two bots: one claims its chunk, the other is refused there. */
int bsbot_claim(uint8_t id);
/* UI-1: MRKA saves a waypoint for everyone and one for itself only:
 * exit 0 if MRKB was told the shared one, as MRKA's, and only it. */
int bsbot_mark(uint8_t id);

#endif
