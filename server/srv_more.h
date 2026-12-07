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
 *   within SRV_PVP_KILL_SECS of such a hit is told to all in chat.
 *  MP-2 commands in chat (srv_cmd.c): a line "!WORD [NAME]" (the game
 *   sends a typed '/' as '!') is answered to the one who typed it only.
 *   Anyone: !HELP !WHO !TIME !SPAWN !SETHOME !HOME. An admin also: !DAY
 *   !NIGHT !RAIN !CLEAR !PVP ON|OFF !KICK NAME !TP NAME. Admins are
 *   made on the server's own console only ("O NAME", srv_dash.c), by the
 *   id their 3DS says hello with (never sent to other players), kept in
 *   ops.txt; homes in homes.txt (srv_ops.c), written with the world.
 *  MP-5 land (srv_claim.c): !CLAIM takes the chunk (16 by 16, all its
 *   height) the player stands in, in that world, SRV_CLAIMS_EACH at most
 *   (an admin: any); !UNCLAIM gives it back (its owner or an admin);
 *   !LAND says whose; !TRUST NAME, !UNTRUST NAME: who else may build on
 *   all the player's claims. On another's claim, unless trusted or an
 *   admin, a cell edit is put back, a chest or furnace stays shut and a
 *   sign keeps its words. Kept in claims.txt, written with the world.
 *  UI-1 waypoints (srv_mark.c): NET_C_MARK sets, shares or removes one of
 *   the player's (NET_MARK_MAX each, by its 3DS's id); a shared one is
 *   told to the others (NET_S_MARK with the owner's name), a private one
 *   never; un-shared or removed, the others are told flags 0. On joining:
 *   its own (owner "") and up to SRV_MARKS_JOIN of the others' shared.
 *   Each costs an edit token. Kept in marks.txt, written with the world. */

#define SRV_PVP_EVERY 0.4f    /* seconds between one player's hits on players */
#define SRV_PVP_KILL_SECS 8.0 /* a death this soon after a player's hit is theirs */

#define SRV_OPS_MAX 16   /* MP-2: admins kept */
#define SRV_HOMES_MAX 64 /* and homes */

#define SRV_CLAIMS_MAX 128 /* MP-5: chunks claimed on the server */
#define SRV_CLAIMS_EACH 4  /* by one player (an admin: no limit) */
#define SRV_TRUST_MAX 64   /* owner and guest pairs */
#define SRV_CLAIM_TOLD 3.0 /* seconds between one player's "THIS LAND IS X'S" */

#define SRV_MARKS_MAX 256 /* UI-1: waypoints kept on the server */
#define SRV_MARKS_JOIN 24 /* others' shared ones told on joining, at most (the game keeps WP_OTHER) */

typedef struct {
    uint8_t id[NET_ID_BYTES]; /* whose */
    uint8_t dim;              /* UNDER_OVER or UNDER_BELOW */
    float x, y, z;            /* feet */
} SrvHome;

typedef struct {
    uint8_t owner[NET_ID_BYTES];
    char name[NET_NAME_MAX + 1]; /* the owner's, for "THIS LAND IS X'S" */
    uint8_t dim;                 /* UNDER_OVER or UNDER_BELOW */
    int32_t cx, cz;              /* the chunk */
} SrvClaim;

typedef struct {
    uint8_t owner[NET_ID_BYTES], guest[NET_ID_BYTES]; /* guest may build on all owner's claims */
    char name[NET_NAME_MAX + 1];                      /* the guest's */
} SrvTrust;

typedef struct {
    uint8_t owner[NET_ID_BYTES];
    char who[NET_NAME_MAX + 1]; /* the owner's name, for the others */
    NetMark m;                  /* m.owner unused */
} SrvMark;

typedef struct {
    bool pvp; /* MP-1: players may hurt each other now */
    uint8_t ops[SRV_OPS_MAX][NET_ID_BYTES]; /* MP-2: the admins */
    char op_name[SRV_OPS_MAX][NET_NAME_MAX + 1];
    int ops_n;
    SrvHome homes[SRV_HOMES_MAX];
    int homes_n;
    bool homes_dirty; /* homes.txt is behind */
    SrvClaim claims[SRV_CLAIMS_MAX]; /* MP-5 */
    int claims_n;
    SrvTrust trust[SRV_TRUST_MAX];
    int trust_n;
    bool claims_dirty; /* claims.txt is behind */
    SrvMark marks[SRV_MARKS_MAX]; /* UI-1 */
    int marks_n;
    bool marks_dirty; /* marks.txt is behind */
} SrvExtra;

typedef struct {
    double pvp_at;     /* MP-1: when it last hit a player */
    int pvp_by;        /* the slot + 1 of the player that last hit it, 0 none */
    double pvp_by_at;  /* and when */
    bool was_dead;     /* dead at the last step (its death told once) */
    bool in_bed;       /* MP-3: in bed at the last step (told once) */
    double claim_told; /* MP-5: when it was last told whose land it may not touch */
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
/* srv_sleep.c: each tick, MP-3: who is in bed told, the night slept. */
void srv_sleep_step(struct Server *s);
/* srv_cmd.c: true if line was a command (then answered, not chat). */
bool srv_cmd(struct Server *s, struct SrvConn *c, const char *line);
/* srv_ops.c: ops.txt and homes.txt read (none, or junk lines: passed
 * over); homes.txt written if behind (with the world); is id an admin;
 * id's home (make: a new one if there is none and room, else NULL); the
 * console's O ("": the list; else the player on by that name made one
 * or no longer, ops.txt written). */
void srv_more_read(struct Server *s);
bool srv_more_save(struct Server *s);
bool srv_is_op(const struct Server *s, const uint8_t id[NET_ID_BYTES]);
SrvHome *srv_home(struct Server *s, const uint8_t id[NET_ID_BYTES], bool make);
bool srv_op_admin(struct Server *s, const char *name, char *out, int cap);
/* srv_play.c: the player told to be at its c->x, y, z; srv_core.c: the
 * time and weather to all; srv_files.c: an id as hex and back. */
void srv_teleport(struct Server *s, struct SrvConn *c);
void srv_times(struct Server *s);
void srv_hex(const uint8_t id[NET_ID_BYTES], char out[2 * NET_ID_BYTES + 1]);
bool srv_unhex(const char *s, uint8_t id[NET_ID_BYTES]);
/* srv_claim.c (MP-5): the claim on cell column (x, z) of world dim, or
 * NULL; may c change (x, z) now (if not, told whose it is, now and then);
 * the claim commands (false: cmd is none of them); claims.txt read (none
 * or junk lines: passed over) and written if behind. */
const SrvClaim *srv_claim_at(const struct Server *s, int dim, int x, int z);
bool srv_claim_may(struct Server *s, struct SrvConn *c, int x, int z);
bool srv_claim_cmd(struct Server *s, struct SrvConn *c, const char *cmd, const char *arg);
void srv_claims_read(struct Server *s);
bool srv_claims_save(struct Server *s);
/* srv_mark.c (UI-1): NET_C_MARK (false: a bad frame); on joining, its own
 * and the others' shared ones sent; marks.txt read (none or junk lines:
 * passed over) and written if behind. */
bool srv_mark_msg(struct Server *s, struct SrvConn *c, const uint8_t *p, int n);
void srv_mark_join(struct Server *s, struct SrvConn *c);
void srv_marks_read(struct Server *s);
bool srv_marks_save(struct Server *s);

#endif
