#ifndef SRVBOTS_H
#define SRVBOTS_H

#include <stdbool.h>

#include "netclient.h"
#include "srv.h"

/* mp-: a server and bots in one test, joined by copying bytes in place of
 * sockets (tests/srvbots.c): what the server and the clients do is the
 * real code, only the wire is a memcpy. */

#define BOTS 4
#define BOTS_ROOT "build-host/srvtest"

typedef struct {
    NetClient nc;
    int id;     /* the server's connection number */
    bool open;  /* the "socket" is open */
    bool closed_by_server;
    uint32_t ip;
    uint8_t pre[64]; /* a PROXY header still to go in front of its first bytes (bots_connect_pre) */
    int pre_n;
    /* what it was told since bots_clear(): events by type, the edits */
    int count[32];
    int edit[256][4]; /* x, y, z, block */
    int edit_n;
    char last_text[NET_CHAT_MAX + 1];
} Bot;

extern Server *g_srv;
extern Bot g_bot[BOTS];
extern double g_now;
extern int g_chest[3]; /* where test_server() left a chest of 5 dirt */
/* mp-: each event a bot is told goes here too, if set (NULL after). */
extern void (*g_bots_event)(int b, const NetEvent *ev);

/* A fresh world folder (wipe) or the one there, and the server on it. */
bool bots_server(bool wipe);
/* Save, stop and free the server (the bots' sockets close). */
void bots_server_stop(void);
/* Bot b connects from ip and says hello as name; false if the server
 * would not take the connection at all. */
bool bots_connect(int b, uint32_t ip, const char *name, uint8_t id0);
/* The same, with a PROXY header (n <= 64 bytes) sent first: a byte at a
 * time (split), or joined to the front of the hello (not split). */
bool bots_connect_pre(int b, uint32_t ip, const uint8_t *pre, int n, bool split, const char *name, uint8_t id0);
/* Bytes go both ways until nothing moves. */
void bots_pump(void);
/* secs of time pass, in server ticks, with the bots' ticks and the pump. */
void bots_run(double secs);
/* Bot b says where it is (feet), facing yaw. */
void bots_move(int b, float x, float y, float z);
/* The same with NET_F_* flags (NET_F_RIDE: in a cart or boat). */
void bots_move_flags(int b, float x, float y, float z, uint8_t flags);
/* Forget what bot b was told; how many events of type it was told; the
 * block of its last edit at (x, y, z) (-1: none). */
void bots_clear(int b);
int bots_events(int b, int type);
int bots_edit_at(int b, int x, int y, int z);
/* Remove the folder's files (world.dat, bans.txt, regions). */
void bots_wipe(void);

#endif
