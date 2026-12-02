#ifndef NETPLAY_H
#define NETPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "netclient.h"
#include "world.h"

/* Row 9-15: a game joined to a server. The client core (netclient.h) has
 * no socket and no clock; this has no socket either: the pipe moves the
 * bytes (netsock_3ds.c on the 3DS, a memcpy to the server in the tests).
 * It joins the world to the server: what the server changes is set in
 * the world, what the world changes (world_set()) goes to the server.
 * Fixed buffers only: nothing is malloc()ed a frame. Pure C. */

typedef struct {
    int (*poll)(void *ctx); /* while connecting: 1 connected, 0 not yet, -1 failed */
    int (*recv)(void *ctx, uint8_t *buf, int cap); /* bytes read, 0 none now, -1 closed */
    int (*send)(void *ctx, const uint8_t *data, int n); /* bytes taken (0 full), -1 broken */
    void (*close)(void *ctx);
    void *ctx;
} NetPipe;

enum { NP_OFF, NP_CONNECTING, NP_JOINING, NP_PLAYING, NP_ENDED };

#define NP_CONNECT_SECS 8.0f /* no connection by then: give up */
#define NP_JOIN_SECS 8.0f    /* connected but no welcome by then: give up */
#define NP_EDITS 64          /* cells the world changed, waiting to go */
#define NP_MOVE_EPS 2        /* NET_POS_ONE units (1/16 block): smaller moves wait */
#define NP_MOVE_EVERY 1.0f   /* ... at most this long */
#define NP_REASON 40

/* What the game is told (any may be NULL). */
typedef struct {
    void (*edited)(void *ctx, int x, int y, int z); /* the server set a loaded cell */
    void (*chunk)(void *ctx, int cx, int cz);       /* a loaded chunk was made again */
    void (*event)(void *ctx, const NetEvent *ev);   /* every other event */
    void *ctx;
} NetPlayHooks;

typedef struct {
    int phase;   /* NP_* */
    float clock; /* seconds in this phase */
    char reason[NP_REASON]; /* NP_ENDED: why, in capitals */
    bool gone;   /* the server closed the connection */
    NetPipe pipe;
    NetClient nc;
    World *world; /* NULL: not attached */
    WorldWatch watch;
    const WorldWatch *prev; /* the watch that was there (water flow's) */
    bool applying; /* setting a server edit: not one of ours */
    int pend[NP_EDITS][3];
    int pend_n;
    NetState moved; /* the state last given to netclient */
    bool moved_ever;
    float move_clock;
    unsigned long frames_sent; /* how many netclient_set_state() calls */
    uint8_t rx[2048];
} NetPlay;

/* Start joining over pipe (connecting) as name with lasting id and look. */
void netplay_begin(NetPlay *np, const NetPipe *pipe, const uint8_t id[NET_ID_BYTES],
                   const char *name, const uint8_t outfit[NET_OUTFIT]);
/* Join world w (made from the welcome's seed, nothing loaded yet) to the
 * server; the watch already on w is kept and still told. */
void netplay_attach(NetPlay *np, World *w);
/* dt seconds passed: connects, sends what waits, reads what came and
 * hands the events out through h (NULL: dropped). Ends the game on a
 * kick, refusal, timeout or lost connection, with the reason. */
void netplay_pump(NetPlay *np, float dt, const NetPlayHooks *h);
/* Where we are: given to netclient only when it moved more than
 * NP_MOVE_EPS, looks, does or holds something new, or NP_MOVE_EVERY
 * passed. */
void netplay_move(NetPlay *np, const NetState *s);
/* Say goodbye and close (QUIT). */
void netplay_leave(NetPlay *np);
/* End with reason why (closes the pipe). */
void netplay_end(NetPlay *np, const char *why);
/* Let go of everything (after the game left). */
void netplay_free(NetPlay *np);

#endif
