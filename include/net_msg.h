#ifndef NET_MSG_H
#define NET_MSG_H

#include <stdbool.h>
#include <stdint.h>

#include "net_buf.h"

/* mp-: the multiplayer messages (roadmap L-3 / P-10; docs/multiplayer.md
 * has the table). Pure C, no sockets: the 3DS, the dedicated server and
 * the PC tests all build them.
 *
 * On the wire every message is a frame: a u16 length (1 to NET_FRAME_MAX)
 * then that many bytes, the first the message type (NET_C_* from a client,
 * NET_S_* from the server). All numbers little-endian. Positions are fixed
 * point, NET_POS_ONE to a block; angles a byte (yaw: 256 to a turn, pitch:
 * 127 to a quarter turn up).
 *
 * net_put_*() writes a whole frame into a NetW (false, and w->err, if it
 * did not fit or a field is out of range); net_get_*() reads one from a
 * frame's payload (the bytes after the length), checking every field, and
 * gives false for anything wrong. Nothing a peer sends is trusted. */

#define NET_MAGIC 0x4D325342u /* "BS2M" */
#define NET_VERSION 10 /* 10: DIM-5 the Glasswild (dimension 2), DIM-17 ember seeds and wheat; 9: MP-1 C_PVP, UI-1 C_MARK and S_MARK; 8: WORLD-4 vaults in the underworld land (and world1 after it); 7: the build picks' blocks (block_build_ids.h); 6: the v0.4.0 blocks (block_more_ids.h); mp-: 2 added USE, TRADE, PET and TRADED; 3 NET_T_STEP; 4 the underworld (DIM),
                       * a player's short step; 5 the stems (ids 202 up) and the
                       * pumpkin patches in the land: an older game would draw other land */
#define NET_PORT 25570
#define NET_FRAME_MAX 4096 /* payload bytes */
#define NET_NAME_MAX 16
#define NET_CHAT_MAX 80
#define NET_REASON_MAX 63
#define NET_MOTD_MAX 32
#define NET_SIGN_MAX 63
#define NET_POS_ONE 32
#define NET_SLOTS 32      /* players at once; slot numbers 0 .. 31 */
#define NET_FROM_SERVER 255
#define NET_OUTFIT 7      /* OUTFIT_PARTS (outfit.h) */
#define NET_INV_SLOTS 36  /* HOTBAR_SLOTS + BAG_SLOTS */
#define NET_BOX_SLOTS 27  /* BOX_SLOTS (box.h) */
#define NET_ID_BYTES 8    /* a client's lasting id */
#define NET_EDIT_UP_MAX 32
#define NET_EDIT_DOWN_MAX 1000
#define NET_THING_MAX 200 /* creatures or drops in one message */
#define NET_ITEM_MAX 1023 /* ids sent are 0 .. this (item.h: blocks then items) */
#define NET_COUNT_MAX 4095 /* a stack's count, or a tool's uses left */

enum {
    NET_C_HELLO = 1,
    NET_C_STATE,
    NET_C_EDIT,
    NET_C_CHAT,
    NET_C_PONG,
    NET_C_BOX_OPEN,
    NET_C_BOX_SLOT,
    NET_C_BOX_CLOSE,
    NET_C_HIT,
    NET_C_INV,
    NET_C_DROP,
    NET_C_SIGN,
    NET_C_BYE,
    NET_C_USE,   /* mp-: L on a pet or villager (NetMob) */
    NET_C_TRADE, /* mp-: an offer tapped on a villager's panel */
    NET_C_DIM,   /* und-: took S_DIM (its dim), or dead below: up to respawn (UNDER_OVER) */
    NET_C_PVP,   /* MP-1: R on another player (its slot) */
    NET_C_MARK,  /* UI-1: one of our waypoints set or gone (NetMark) */
    NET_S_WELCOME = 64,
    NET_S_REJECT,
    NET_S_ROSTER,
    NET_S_PLAYERS,
    NET_S_EDITS,
    NET_S_FORGET,
    NET_S_CHAT,
    NET_S_PING,
    NET_S_KICK,
    NET_S_CREATURES,
    NET_S_TIME,
    NET_S_BOX,
    NET_S_BOX_SLOT,
    NET_S_DROPS,
    NET_S_GIVE,
    NET_S_HURT,
    NET_S_TELEPORT,
    NET_S_SIGN,
    NET_S_PET,    /* mp-: what a USE on a pet did */
    NET_S_TRADED, /* mp-: what a TRADE did */
    NET_S_DIM,    /* und-: the server took you to world dim (under.h), feet at pos */
    NET_S_MARK,   /* UI-1: a waypoint: ours (on joining) or one another player shares */
    NET_S_LAST
};

/* Why a join was turned away (NetReject.code). */
enum { NET_REJ_VERSION = 1, NET_REJ_BANNED, NET_REJ_FULL, NET_REJ_BAD };

/* A player's flags (NetState.flags). */
#define NET_F_WALK 0x01
#define NET_F_SNEAK 0x02
#define NET_F_RIDE 0x04
#define NET_F_SLEEP 0x08
#define NET_F_GROUND 0x10
#define NET_F_WATER 0x20
#define NET_F_DEAD 0x40
#define NET_F_RESPAWN 0x80 /* this move is a respawn: any distance */

typedef struct {
    int32_t x, y, z; /* NET_POS_ONE to a block */
} NetPos;

typedef struct {
    uint16_t id;    /* block or item id (item.h), 0 empty */
    uint16_t count; /* or a tool's uses left */
} NetSlot;

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t id[NET_ID_BYTES];
    char name[NET_NAME_MAX + 1];
    uint8_t outfit[NET_OUTFIT];
} NetHello;

/* What a player sends of itself, and what drives its figure (figure.h). */
typedef struct {
    uint16_t seq;
    NetPos pos;     /* feet */
    uint8_t yaw;    /* 256 to a turn */
    int8_t pitch;   /* 127 to a quarter turn up */
    uint8_t flags;  /* NET_F_* */
    uint8_t hits;   /* goes up by one for each swing of the arm */
    uint16_t held;  /* id in the hand */
    uint8_t health; /* half hearts */
} NetState;

typedef struct {
    int32_t x;
    uint8_t y;
    int32_t z;
    uint8_t block, state; /* BLOCK_*, chunk_state.h */
} NetCell;

typedef struct {
    uint8_t slot;
    char name[NET_NAME_MAX + 1];
    uint32_t seed;
    uint8_t mode, death; /* GameRules (gamemode.h) */
    uint8_t view;        /* chunks either way the server sends edits for */
    uint32_t daytime;    /* sky.h's time, 65536 to a day */
    uint8_t raining, strength; /* Weather (weather.h), strength 0 .. 255 */
    NetPos pos;
    uint8_t yaw;
    uint32_t gen_crc;    /* net_gen_crc() of the seed: the same land? */
    uint8_t has_inv;
    NetSlot inv[NET_INV_SLOTS];
    char motd[NET_MOTD_MAX + 1];
    uint8_t dim;         /* und-: the world it is in: UNDER_OVER or UNDER_BELOW (under.h) */
} NetWelcome;

typedef struct {
    uint8_t code;
    char reason[NET_REASON_MAX + 1];
} NetReject;

typedef struct {
    uint8_t slot, present;
    char name[NET_NAME_MAX + 1];
    uint8_t outfit[NET_OUTFIT];
} NetRoster;

typedef struct {
    uint8_t from; /* a slot, or NET_FROM_SERVER */
    char text[NET_CHAT_MAX + 1];
} NetChat;

typedef struct {
    int32_t x;
    uint8_t y;
    int32_t z;
} NetAt;

typedef struct {
    NetAt at;
    uint8_t slot;
    NetSlot item;
} NetBoxSlot;

typedef struct {
    NetAt at;
    NetSlot slot[NET_BOX_SLOTS];
    int32_t burn, burn_max, cook; /* a furnace's (box.h) */
} NetBox;

typedef struct {
    NetAt at;
    char text[NET_SIGN_MAX + 1];
} NetSign;

typedef struct {
    uint16_t item;
    uint8_t count;
    NetPos pos;
} NetDrop;

typedef struct {
    uint8_t damage; /* half hearts */
    int8_t kx, kz;  /* knocked this way, NET_POS_ONE to a block a second / 4 */
} NetHurt;

/* mp-: a pet or villager used, a trade asked and what each did (C_USE,
 * C_TRADE, S_PET, S_TRADED; all the fields go each time). A USE of
 * NET_MOB_NONE: trading is over. */
#define NET_MOB_NONE 0xFFFFu
typedef struct {
    uint16_t creature; /* its index, both sides the same */
    uint16_t held;     /* USE, PET: the id in the hand */
    uint8_t job, offer; /* TRADE, TRADED: the villager's job, the offer (0 .. 15) */
    uint8_t result;     /* PET: PET_USE_*; TRADED: TRADE_* (0 .. 15) */
} NetMob;

/* und-: S_DIM: the world the player is in now (0 above, 1 below) and its
 * feet there; C_DIM: dim alone (pos not sent). */
typedef struct {
    uint8_t dim;
    NetPos pos;
} NetDim;

/* UI-1: a waypoint (net_msg3.c). C_MARK: ours, index 0 .. NET_MARK_MAX - 1
 * (owner not sent); S_MARK: owner is whose. flags 0: it is gone. */
#define NET_MARK_MAX 8
#define NET_MARK_NAME 12
#define NET_MARK_LIVE 0x01
#define NET_MARK_SHARED 0x02 /* the other players see it */
#define NET_MARK_COLORS 8
typedef struct {
    uint8_t index, flags, color, dim;
    int32_t x, z; /* the block column */
    char owner[NET_NAME_MAX + 1];
    char name[NET_MARK_NAME + 1];
} NetMark;
bool net_put_pvp(NetW *w, unsigned slot); /* MP-1: C_PVP */
bool net_get_pvp(const uint8_t *p, int n, unsigned *slot);
bool net_put_mark(NetW *w, int type, const NetMark *m); /* C_ or S_MARK */
bool net_get_mark(const uint8_t *p, int n, int type, NetMark *m);

/* Frames that carry one simple field. */
bool net_put_simple(NetW *w, int type);                 /* BOX_CLOSE, BYE */
bool net_put_u32(NetW *w, int type, uint32_t v);        /* PONG */
bool net_put_ping(NetW *w, uint32_t token, unsigned rtt_ms);
bool net_get_ping(const uint8_t *p, int n, uint32_t *token, unsigned *rtt_ms);
bool net_get_u32(const uint8_t *p, int n, int type, uint32_t *v);
bool net_put_text(NetW *w, int type, const char *text, int max); /* KICK */
bool net_get_text(const uint8_t *p, int n, int type, char *text, int max);

bool net_put_hello(NetW *w, const NetHello *m);
bool net_get_hello(const uint8_t *p, int n, NetHello *m);
bool net_put_state(NetW *w, const NetState *m);
bool net_get_state(const uint8_t *p, int n, NetState *m);
bool net_put_edit(NetW *w, const NetCell *cells, int count);
bool net_get_edit(const uint8_t *p, int n, NetCell cells[NET_EDIT_UP_MAX], int *count);
bool net_put_chat(NetW *w, int type, const NetChat *m); /* NET_C_CHAT or NET_S_CHAT */
bool net_get_chat(const uint8_t *p, int n, int type, NetChat *m);
bool net_put_welcome(NetW *w, const NetWelcome *m);
bool net_get_welcome(const uint8_t *p, int n, NetWelcome *m);
bool net_put_reject(NetW *w, const NetReject *m);
bool net_get_reject(const uint8_t *p, int n, NetReject *m);
bool net_put_roster(NetW *w, const NetRoster *m);
bool net_get_roster(const uint8_t *p, int n, NetRoster *m);
bool net_put_at(NetW *w, int type, const NetAt *at);   /* BOX_OPEN */
bool net_get_at(const uint8_t *p, int n, int type, NetAt *at);
bool net_put_box_slot(NetW *w, int type, const NetBoxSlot *m); /* C_ or S_BOX_SLOT */
bool net_get_box_slot(const uint8_t *p, int n, int type, NetBoxSlot *m);
bool net_put_box(NetW *w, const NetBox *m);
bool net_get_box(const uint8_t *p, int n, NetBox *m);
bool net_put_inv(NetW *w, const NetSlot inv[NET_INV_SLOTS]);
bool net_get_inv(const uint8_t *p, int n, NetSlot inv[NET_INV_SLOTS]);
bool net_put_hit(NetW *w, unsigned creature);
bool net_get_hit(const uint8_t *p, int n, unsigned *creature);
bool net_put_drop(NetW *w, const NetDrop *m);
bool net_get_drop(const uint8_t *p, int n, NetDrop *m);
bool net_put_sign(NetW *w, int type, const NetSign *m); /* C_ or S_SIGN */
bool net_get_sign(const uint8_t *p, int n, int type, NetSign *m);
bool net_put_time(NetW *w, uint32_t daytime, unsigned raining, unsigned strength);
bool net_get_time(const uint8_t *p, int n, uint32_t *daytime, unsigned *raining, unsigned *strength);
bool net_put_give(NetW *w, const NetSlot *s);
bool net_get_give(const uint8_t *p, int n, NetSlot *s);
bool net_put_hurt(NetW *w, const NetHurt *m);
bool net_get_hurt(const uint8_t *p, int n, NetHurt *m);
bool net_put_pos(NetW *w, int type, const NetPos *pos); /* TELEPORT */
bool net_get_pos(const uint8_t *p, int n, int type, NetPos *pos);
bool net_put_forget(NetW *w, int32_t cx, int32_t cz);
bool net_get_forget(const uint8_t *p, int n, int32_t *cx, int32_t *cz);
bool net_put_mob(NetW *w, int type, const NetMob *m); /* USE, TRADE, PET, TRADED */
bool net_get_mob(const uint8_t *p, int n, int type, NetMob *m);
bool net_put_dim(NetW *w, int type, const NetDim *m); /* C_ or S_DIM */
bool net_get_dim(const uint8_t *p, int n, int type, NetDim *m);

/* Frame plumbing (net_msg.c): start a frame of type (returns where it
 * starts), then end it (writes its length; false if it grew past
 * NET_FRAME_MAX or did not fit). */
int net_frame_begin(NetW *w, int type);
bool net_frame_end(NetW *w, int start);

/* Fixed point and angles. */
int32_t net_fix(float v);
float net_unfix(int32_t v);
uint8_t net_yaw(float radians);
float net_unyaw(uint8_t v);
int8_t net_pitch(float radians);
float net_unpitch(int8_t v);

/* Is id one a slot may send (0 .. NET_ITEM_MAX) with count in range? */
bool net_slot_ok(const NetSlot *s);

#endif
