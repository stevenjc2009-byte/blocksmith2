#ifndef NETCLIENT_H
#define NETCLIENT_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"
#include "net_frame.h"
#include "net_list.h"
#include "net_msg.h"

/* mp-: the multiplayer client core (docs/multiplayer.md), shared by the
 * 3DS and the PC test bots (server/bsbot.c). Pure C with no sockets and
 * no clock of its own: the platform hands it the bytes the socket read
 * (netclient_feed()), sends what netclient_out() gives, and calls
 * netclient_tick() each frame. Everything the server says lands here:
 * the other players (interpolated, ready for figure.h), the creatures and
 * drops near by, the block edits of the chunks round the player (kept,
 * so a chunk loaded later gets them, netclient_apply()), chat, boxes,
 * time and weather; the rest comes out as events (netclient_event()).
 *
 * Nothing it is sent is trusted: a broken message makes netclient_feed()
 * return false and the connection should close. */

#define NETC_OUT_CAP 32768
#define NETC_EVENTS 512
#define NETC_BOX_RING 4 /* mp-: boxes kept for their events (a double chest's two, again) */
#define NETC_MARK_RING 64 /* UI-1: waypoints kept for their events (all told on joining fit) */
#define NETC_CHUNKS 512      /* chunks whose edits are kept (a hash) */
#define NETC_CREATURES 512
#define NETC_DROPS 128
#define NETC_SEND_EVERY 0.1f /* seconds between state messages (10 a second) */
#define NETC_INV_EVERY 1.0f  /* the bag goes to the server at most this often */
#define NETC_LERP 0.1f       /* least seconds a remote takes to reach a new position, */
#define NETC_LERP_MAX 0.25f  /* most: in between, the real time since its last update */

enum { NETC_IDLE, NETC_JOINING, NETC_PLAYING, NETC_CLOSED };

enum {
    NETC_EV_WELCOME = 1, /* joined: NetClient.welcome */
    NETC_EV_REJECTED,    /* text: why (NetClient.reject_code too) */
    NETC_EV_KICKED,      /* text: why */
    NETC_EV_ROSTER,      /* slot: a player came or went (NetClient.remote[slot].present) */
    NETC_EV_EDIT,        /* x, y, z, block, state: set this cell if its chunk is loaded */
    NETC_EV_CHUNK,       /* cx, cz: the chunk's edits changed as a whole: apply them again */
    NETC_EV_FORGET,      /* cx, cz: out of range; its edits are forgotten */
    NETC_EV_CHAT,        /* slot (or NET_FROM_SERVER), text */
    NETC_EV_BOX,         /* a box opened or sent again: NetClient.box_ring[slot] (box the last) */
    NETC_EV_BOX_SLOT,    /* box_slot: one slot of an open box changed */
    NETC_EV_GIVE,        /* item: picked up, put it in the bag */
    NETC_EV_HURT,        /* hurt: a monster hit you */
    NETC_EV_TELEPORT,    /* pos: the server put you here */
    NETC_EV_SIGN,        /* sign: a sign's words */
    NETC_EV_TIME,        /* NetClient.daytime / raining / strength changed */
    NETC_EV_PET,         /* mob: what our USE on a pet did (mp-) */
    NETC_EV_TRADED,      /* mob: what our TRADE did (mp-) */
    NETC_EV_DIM,         /* slot: the world we are in now (under.h), pos: our feet there (und-) */
    NETC_EV_MARK         /* slot: a waypoint told (UI-1): NetClient.mark_ring[slot] */
};

typedef struct {
    int type;
    int slot;
    int x, y, z, block, state; /* NETC_EV_EDIT; cx = x, cz = z for CHUNK/FORGET */
    char text[NET_CHAT_MAX + 1];
    NetBoxSlot box_slot;
    NetSlot item;
    NetHurt hurt;
    NetPos pos;
    NetSign sign;
    NetMob mob;
} NetEvent;

/* Where something is drawn: from (at t0) easing to (at t0 + dur). dur is
 * the real time between its last two updates, held to NETC_LERP ..
 * NETC_LERP_MAX, so a creature sent 5 times a second (far ones) glides on
 * with no stop between updates. */
typedef struct {
    float from[3], to[3];
    float yaw_from, yaw_to;
    float t0;
    float dur; /* 0 (never set): NETC_LERP */
    float at;  /* when the last update came */
} NetLerp;

typedef struct {
    bool present; /* on the server */
    bool seen;    /* in range: the fields below are good */
    char name[NET_NAME_MAX + 1];
    uint8_t outfit[NET_OUTFIT];
    NetPos pos;   /* the last position sent */
    uint8_t yaw;
    int8_t pitch;
    uint8_t flags, hits, health;
    uint16_t held;
    NetLerp lerp;
    float pitch_f;
} NetRemote;

typedef struct {
    bool live;
    uint16_t kind;  /* creature kind (creature.h) or item id */
    uint8_t count;
    uint8_t yaw, flags;
    NetPos pos;
    NetLerp lerp;
} NetThing;

/* A remote player or thing where it is drawn now. */
typedef struct {
    float x, y, z, yaw, pitch;
} NetPose;

typedef struct {
    bool used;
    int32_t cx, cz;
    int n, cap;
    NetCellEdit *e; /* malloc()ed, n of them, one per cell */
} NetChunkEdits;

typedef struct {
    int phase; /* NETC_* */
    float now; /* seconds of netclient_tick() so far */
    NetHello hello;
    NetWelcome welcome;
    int dim; /* und-: the world we are in: UNDER_OVER or UNDER_BELOW (under.h) */
    int reject_code;
    unsigned rtt_ms; /* the server's last measure of our ping */
    uint32_t daytime; /* sky.h's time, 65536 to a day */
    unsigned raining, strength;
    NetRx rx;
    uint8_t out[NETC_OUT_CAP];
    int out_n;
    bool broken;      /* a bad message came, or the out buffer overflowed */
    /* what we send */
    NetState state, state_sent;
    bool state_new, state_ever;
    float state_clock;
    NetCell edits[NET_EDIT_UP_MAX];
    int edits_n;
    NetSlot inv[NET_INV_SLOTS], inv_sent[NET_INV_SLOTS];
    bool inv_new;
    float inv_clock;
    /* what we were told */
    NetRemote remote[NET_SLOTS];
    NetThing creature[NETC_CREATURES];
    NetThing drop[NETC_DROPS];
    NetChunkEdits chunks[NETC_CHUNKS];
    int chunk_count;
    NetBox box;
    bool box_open;
    NetBox box_ring[NETC_BOX_RING]; /* mp-: the last boxes sent, each NETC_EV_BOX's own */
    NetMark mark_ring[NETC_MARK_RING]; /* UI-1: the last waypoints told, each NETC_EV_MARK's own */
    int mark_next;
    int box_next;
    NetEvent ev[NETC_EVENTS];
    int ev_head, ev_n;
    unsigned ev_lost;
    /* counters, for the bots and the dashboard */
    unsigned long bytes_in, bytes_out, msgs_in;
} NetClient;

/* A client named name (cleaned by the server) with lasting id and look. */
void netclient_init(NetClient *nc, const uint8_t id[NET_ID_BYTES], const char *name,
                    const uint8_t outfit[NET_OUTFIT]);
/* Let go of the kept edits (malloc()ed). */
void netclient_free(NetClient *nc);

/* Send the hello: call once the socket is connected. */
void netclient_start(NetClient *nc);

/* Bytes the socket read; false if the server sent something broken. */
bool netclient_feed(NetClient *nc, const uint8_t *data, int n);
/* Bytes waiting to go: *data and how many; netclient_sent() takes k off. */
int netclient_out(NetClient *nc, const uint8_t **data);
void netclient_sent(NetClient *nc, int k);

/* dt seconds passed: sends the state (10 a second when it changed), the
 * edits waiting, and the bag (at most once a second when it changed). */
void netclient_tick(NetClient *nc, float dt);

/* What we do (all queued; the edits go at the next tick or when full). */
void netclient_set_state(NetClient *nc, const NetState *s);
void netclient_edit(NetClient *nc, int x, int y, int z, int block, int state);
void netclient_chat(NetClient *nc, const char *text);
void netclient_box_open(NetClient *nc, int x, int y, int z);
void netclient_box_slot(NetClient *nc, int x, int y, int z, int slot, int id, int count);
void netclient_box_close(NetClient *nc);
void netclient_hit(NetClient *nc, int creature);
void netclient_set_inv(NetClient *nc, const NetSlot inv[NET_INV_SLOTS]);
void netclient_drop(NetClient *nc, int item, int count, float x, float y, float z);
void netclient_sign(NetClient *nc, int x, int y, int z, const char *text);
/* mp-: L on pet or villager creature with held in the hand (creature
 * NET_MOB_NONE: trading is over); an offer of the villager we trade with. */
void netclient_use(NetClient *nc, int creature, int held);
void netclient_trade(NetClient *nc, int creature, int offer);
void netclient_bye(NetClient *nc);
/* und-: dead below, the way up to respawn (dim UNDER_OVER): the server
 * answers with NETC_EV_DIM. */
void netclient_dim(NetClient *nc, int dim);
/* MP-1 (netclient_more.c): R on the player in slot; the nearest player
 * drawn (alive) whose body the ray from (ox, oy, oz) along (dx, dy, dz)
 * meets within reach: its slot, *dist the blocks to it; -1 if none. */
void netclient_pvp(NetClient *nc, int slot);
/* UI-1: one of our waypoints set, shared or not, or gone (flags 0): NET_C_MARK. */
void netclient_mark(NetClient *nc, const NetMark *m);
int netclient_player_ray(const NetClient *nc, float ox, float oy, float oz, float dx, float dy, float dz,
                         float reach, float *dist);

/* The next event (false: none). */
bool netclient_event(NetClient *nc, NetEvent *ev);

/* Where remote player slot (or creature i, drop i) is drawn now; false if
 * not in range. */
bool netclient_remote_pose(const NetClient *nc, int slot, NetPose *out);
bool netclient_thing_pose(const NetClient *nc, const NetThing *t, NetPose *out);

/* The edits kept for chunk (cx, cz): how many, the list in *e (NULL if none). */
int netclient_chunk_edits(const NetClient *nc, int cx, int cz, const NetCellEdit **e);

/* Set the kept edits of chunk (cx, cz) into c, a chunk just made from the
 * seed (worldgen.h): call it as each chunk loads. Returns how many. */
int netclient_apply(const NetClient *nc, Chunk *c, int cx, int cz);

/* Internal (netclient_recv.c, netclient_edits.c). */
bool netclient_handle(NetClient *nc, const uint8_t *p, int n);
/* netclient_dim.c: NET_S_DIM: what was kept of the world left forgotten,
 * the server told (NET_C_DIM), NETC_EV_DIM pushed. */
bool netclient_on_dim(NetClient *nc, const uint8_t *p, int n);
void netclient_push_event(NetClient *nc, const NetEvent *ev);
NetChunkEdits *netclient_chunk_find(NetClient *nc, int32_t cx, int32_t cz, bool make);
void netclient_chunk_forget(NetClient *nc, int32_t cx, int32_t cz);
bool netclient_chunk_put(NetChunkEdits *ce, const NetCellEdit *e);
void netclient_lerp_to(NetLerp *l, float now, float x, float y, float z, float yaw, bool snap);
void netclient_lerp_at(const NetLerp *l, float now, NetPose *out);

#endif
