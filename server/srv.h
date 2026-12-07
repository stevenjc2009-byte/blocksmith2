#ifndef SRV_H
#define SRV_H

#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "dropped.h"
#include "farm.h"
#include "gamemode.h"
#include "mech_rules.h"
#include "monster.h"
#include "net_frame.h"
#include "net_list.h"
#include "net_msg.h"
#include "circuit.h" /* circ-; and water_flow.h */
#include "srv_more.h" /* the v0.4.0 server picks */
#include "under.h" /* und- */
#include "under_link.h"
#include "under_portal.h"
#include "knock.h"
#include "player.h"
#include "vehicle.h"
#include "walk.h"
#include "weather.h"
#include "world.h"

/* mp-: the dedicated server (docs/multiplayer.md). This part is pure C
 * with no sockets and no clock: server_main.c owns the sockets and hands
 * every connection's bytes in (srv_input()), sends what srv_output()
 * gives, and calls srv_tick() with the time. So the PC tests run a whole
 * server in one process with clients joined by plain byte copies.
 *
 * The server owns the world: blocks (kept as edits on top of the land the
 * seed makes; clients make that land themselves), chests and furnaces,
 * signs, drops, creatures, time of day and weather. Each player gets only
 * what is near it, and only what changed.
 *
 * und-: it keeps two worlds, the one above and the underworld (under.h),
 * each with its own chunks, edits, boxes, signs, creatures, drops, water
 * and circuits (SrvDim). A player is in one at a time (SrvConn.dim) and is
 * told only of its own; chat and the time go to all. Standing in a lit
 * rift UNDER_PORTAL_TIME seconds takes a player across (srv_under.c). */

#define SRV_CONNS 40           /* connections at once, joined or joining */
#define SRV_OUT_CAP (256 * 1024) /* a connection that falls this far behind is dropped */
#define SRV_TICK 0.05f         /* seconds a world step (20 a second) */
#define SRV_SEND_EVERY 0.1f    /* players and things lists, 10 a second */
#define SRV_PING_EVERY 1.0f
#define SRV_TIME_EVERY 10.0f
#define SRV_SAVE_EVERY 120.0f  /* autosave */
#define SRV_HELLO_WAIT 10.0f   /* seconds a new connection has to say hello */
#define SRV_QUIET_WAIT 30.0f   /* seconds with no pong before a player is dropped */
#define SRV_PER_IP 8           /* connections from one address (never counted for 127.x: see srv_loopback) */
#define SRV_PROXY_MAX 232      /* bytes of a PROXY header read before giving up (v2: 16 + 216) */
#define SRV_SIM 2              /* chunks round each player the world runs (5 x 5) */
#define SRV_PLAYER_RANGE 96.0f /* blocks across the ground other players are seen */
#define SRV_THING_RANGE 48.0f  /* and creatures and drops */
#define SRV_THING_NEAR 32.0f   /* creatures past this go every other send (5 Hz) */
#define SRV_REACH 8.0f         /* blocks from the eye to a cell's middle a player may touch */
#define SRV_EDIT_RATE 40.0f    /* cells a second a player may change, */
#define SRV_EDIT_BURST 120.0f  /* this many at once */
/* How fast a player may move before the server puts it back (on_state()):
 * a limit for each way of moving, sideways, up and down apart, each from
 * the game's own speeds with some to spare. Each is a bucket: a move puts
 * its distance in, the bucket drains at the limit a second (so a player
 * that stood still or lagged for a while has moved no more than that
 * says), and it overflows at SRV_MOVE_LAG seconds of the limit and
 * SRV_MOVE_SLACK blocks (a late packet that comes bunched with the next):
 * a burst is no trouble, a speed held over the limit for longer is. */
#define SRV_FOOT_MAX (WALK_SPEED + KNOCK_SPEED + PLAYER_CURRENT + 1.0f) /* on foot, a hit's push on top: 9.6 */
#define SRV_RIDE_MAX (VEHICLE_CART_SPEED * 1.5f)  /* riding a boat (6) or cart (8): 12; NET_F_RIDE */
#define SRV_FALL_MAX (PLAYER_FALL_MAX * 1.25f)    /* down: a fall's top speed is 40: 50 */
#define SRV_RISE_MAX (PLAYER_SWIM_KICK + 2.0f)    /* up: a hop is 8.4, the kick out of water 12: 14 */
#define SRV_MOVE_LAG 0.25f
#define SRV_MOVE_SLACK 1.0f
#define SRV_DIRTY_MAX 4096     /* cells changed in a step, waiting to go out */
#define SRV_BANS_MAX 256
#define SRV_LOG_LINES 8
#define SRV_LOG_LEN 72
#define SRV_HIDE_MAX 256
#define SRV_BOXES 2            /* mp-: boxes a player has open: a chest and a double chest's other half */
#define SRV_BOX_TICK 2.0       /* mp-: seconds between a furnace's progress-only resends (the client runs it between) */

enum { SRV_FREE, SRV_HELLO, SRV_PLAYING };

typedef struct SrvConfig {
    int port;
    uint32_t seed;
    bool seed_set;   /* server.cfg named it (else srv_seed.c keeps it there) */
    GameRules rules;
    int max_players; /* 1 .. NET_SLOTS */
    int view;        /* chunks either way edits are sent (1 .. 16) */
    char motd[NET_MOTD_MAX + 1];
    char dir[200];   /* the world's folder */
    bool proxy_protocol; /* connections from 127.x start with a PROXY header (playit.gg tunnel) */
    uint8_t diff, rules_off; /* MECH-1/27: server.cfg difficulty and the rules switched off (mech_rules.h) */
    bool pvp; /* MP-1: server.cfg "pvp = on" (srv_more.h) */
    uint8_t sleep; /* MP-3: server.cfg "sleep": the percent of players in bed that sleeps the night */
} SrvConfig;

/* What one player has been sent of another player, creature or drop. */
typedef struct {
    bool seen;
    NetPos pos;
    uint8_t yaw, flags, hits, health;
    int8_t pitch;
    uint16_t held;
} SrvSentP;

typedef struct {
    bool seen;
    uint16_t kind;
    uint8_t yaw, flags, count; /* mp-: count: a drop's, or a pet's collar / a villager's job */
    NetPos pos;
} SrvSentT;

typedef struct { /* mp-: a box a player has open, and what it was last sent of it */
    bool open;
    int x, y, z;
    NetBox sent;
    double sent_at;
} SrvBox;

typedef struct SrvConn {
    int phase; /* SRV_* */
    uint32_t ip;
    double since; /* when it connected */
    NetRx rx;
    uint8_t *out; /* SRV_OUT_CAP bytes, malloc()ed */
    int out_n;
    bool proxy; /* a PROXY header is still due: nothing else is read first */
    uint8_t phead[SRV_PROXY_MAX];
    int phead_n;
    bool close; /* close once the output is sent */
    bool broken; /* its output filled up: dropped at the next tick */
    unsigned long bytes_in, bytes_out;
    /* the player */
    int slot;
    NetHello hello;
    char name[NET_NAME_MAX + 1];
    double joined;
    NetState st;
    double st_at; /* when st came */
    float x, y, z;
    bool dead;
    NetSlot inv[NET_INV_SLOTS];
    float tokens;   /* edits it may still make (SRV_EDIT_RATE) */
    unsigned refused; /* edits turned away */
    bool tele;      /* sent a teleport: moves wait until one comes near it */
    float tele_x, tele_y, tele_z;
    double tele_at;
    float spent[3]; /* blocks moved over the limit so far: sideways, up, down (SRV_FOOT_MAX..) */
    /* ping */
    uint32_t ping_token;
    double ping_at, pong_at;
    unsigned rtt_ms;
    /* edits sent: the square of chunks round (scx, scz) */
    bool sub;
    int scx, scz;
    /* what it was sent of others */
    SrvSentP sp[NET_SLOTS];
    SrvSentT sc[CREATURE_MAX];
    SrvSentT sd[DROPPED_MAX];
    uint16_t tick;
    /* mp-: an open chest or furnace, and a double chest's other half */
    SrvBox box[SRV_BOXES];
    /* its own monsters and crops */
    Monsters mon;
    FarmClock farm;
    int foe;     /* mp-: the monster (index + 1) that last hit it, for its wolves; 0 none */
    int trading; /* mp-: the villager (index + 1) it trades with; 0 none */
    /* und-: its world, and its time in a rift */
    int dim;       /* UNDER_OVER or UNDER_BELOW */
    bool crossing; /* sent NET_S_DIM, not yet told it was taken: what it says is for the world it left */
    UnderTimer rift;
    SrvConnEx ex; /* the v0.4.0 picks' (srv_more.h) */
} SrvConn;

/* A cell changed this step, to go to the players whose square holds it. */
typedef struct {
    int32_t cx, cz;
    NetCellEdit e;
    int8_t from; /* the connection that said so (it has it already), -1 none */
    int8_t dim;  /* und-: the world it is in */
} SrvDirty;

typedef struct {
    int32_t cx, cz;
    int n, cap;
    NetCellEdit *e; /* sorted by cell */
    bool dirty;     /* not saved yet */
} SrvChunk;

/* Every edit ever made, a chunk at a time, in a growing hash. Kept in
 * region files of 32 x 32 chunks, read when first wanted. */
typedef struct {
    SrvChunk *c;
    int cap, used;
    int32_t *regions; /* rx, rz pairs read (or found missing) so far */
    int regions_n, regions_cap;
    char dir[220];
    unsigned long cells; /* edits held */
    bool failed;         /* a region file could not be written */
} SrvEdits;

typedef struct {
    uint8_t id[NET_ID_BYTES];
    uint32_t ip;
    char name[NET_NAME_MAX + 1];
} SrvBan;

/* Where a player was, and what it held, by its lasting id. */
typedef struct {
    uint8_t id[NET_ID_BYTES];
    char name[NET_NAME_MAX + 1];
    float x, y, z;
    uint8_t yaw;
    NetSlot inv[NET_INV_SLOTS];
    uint8_t dim; /* und-: the world it was in (srv_under.c saves it) */
} SrvSeen;

/* und-: one of the server's worlds and all that lives in it. */
typedef struct SrvDim {
    struct Server *s;
    int dim; /* UNDER_OVER or UNDER_BELOW: its index in Server.dim */
    World world;
    WaterFlow flow;
    WorldStore store;
    WorldWatch watch;
    Circuits circ; /* circ-: chained after watch (srv_sim_attach()) */
    Creatures cs;
    Dropped drops;
    SrvEdits edits; /* the one above in dir/regions, the one below in dir/under/regions */
} SrvDim;

typedef struct Server {
    SrvConfig cfg;
    SrvDim dim[DIM_COUNT]; /* und-: [UNDER_OVER], [UNDER_BELOW]; DIM-1: a row each (dim.h) */
    UnderLink link; /* und-: the pair of rifts joined (under_link.h), one for the server */
    Weather weather;
    float daytime;
    SrvConn conn[SRV_CONNS];
    SrvConn *player[NET_SLOTS];
    SrvDirty dirty[SRV_DIRTY_MAX];
    int dirty_n;
    int dirty_from; /* the connection whose edit is being applied, -1 none */
    SrvBan bans[SRV_BANS_MAX];
    int bans_n;
    SrvSeen *seen;
    int seen_n, seen_cap;
    uint32_t gen_crc;
    int spawn_x, spawn_z;
    Creature hide[SRV_HIDE_MAX]; /* other players' monsters, kept aside (srv_sim.c) */
    int hide_at[SRV_HIDE_MAX];
    double now, last_tick, step_left, send_left, ping_left, time_left, save_left;
    double started; /* the first tick's time, for the uptime */
    uint32_t ping_next;
    /* numbers for the dashboard */
    unsigned long bytes_in, bytes_out, edits_total, edits_refused;
    float tick_ms; /* how long the last world step took (server_main.c measures) */
    double tick_sum, tick_max; /* mp-: ms, over tick_n steps since the last T */
    unsigned long tick_n, tick_out_at;
    double tick_at;
    double rate_left;              /* a second's clock for: */
    unsigned long rate_in_at, rate_out_at;
    float rate_in, rate_out;       /* bytes a second in and out, the last second */
    char log[SRV_LOG_LINES][SRV_LOG_LEN];
    int log_n;
    bool quit;
    bool echo;          /* log lines to stdout too */
    uint32_t addrs[4];  /* this machine's addresses, for invites (server_main.c) */
    SrvExtra ex;        /* the v0.4.0 picks' (srv_more.h) */
    int addrs_n;
} Server;

/* Read cfg's world (or start it) into s, which must be malloc()ed (a
 * World is big). False if the folder cannot be made or read. */
bool srv_init(Server *s, const SrvConfig *cfg);
void srv_free(Server *s);
/* The config file (server.cfg: key = value lines) over the defaults. */
void srv_config_default(SrvConfig *cfg);
bool srv_config_read(SrvConfig *cfg, const char *path);
/* srv_seed.c: the defaults, then dir/server.cfg; with no seed there, the
 * new world's seed is fresh (a random number from the caller). */
void srv_config_load(SrvConfig *cfg, const char *dir, uint32_t fresh);
/* srv_init(): a seed server.cfg did not name (fresh, or world.dat's) is
 * added to it, so every restart makes the same land. */
bool srv_seed_keep(Server *s);

/* A connection came from ip (a.b.c.d as invite.h): its number, or -1 to
 * close it at once (banned address, too many). */
int srv_accept(Server *s, uint32_t ip, double now);
/* Bytes it sent. */
void srv_input(Server *s, int id, const uint8_t *data, int n);
/* Its socket closed. */
void srv_closed(Server *s, int id);
/* Bytes waiting for it, and how many went. */
int srv_output(Server *s, int id, const uint8_t **data);
void srv_sent(Server *s, int id, int k);
/* Should its socket close (kicked, broken, slow) once its output is out? */
bool srv_closing(const Server *s, int id);
/* Time passes: world steps, lists go out, pings, autosave. */
void srv_tick(Server *s, double now);

/* The admin's keys (srv_dash.c). slot is a player's. */
bool srv_kick(Server *s, int slot, const char *why);
bool srv_ban(Server *s, int slot);
bool srv_unban(Server *s, int index);
bool srv_save(Server *s);
void srv_log(Server *s, const char *fmt, ...);

/* Internal, across the server's files. */
SrvConn *srv_conn(Server *s, int id);
bool srv_send_begin(SrvConn *c, NetW *w);
void srv_send_end(SrvConn *c, const NetW *w);
void srv_drop_conn(Server *s, SrvConn *c, const char *why);
bool srv_handle(Server *s, SrvConn *c, const uint8_t *p, int n); /* srv_play.c */
void srv_join(Server *s, SrvConn *c, const NetHello *h);
void srv_leave(Server *s, SrvConn *c);
void srv_send_all(Server *s);                 /* srv_send.c */
void srv_send_square(Server *s, SrvConn *c);
void srv_flush_dirty(Server *s);
void srv_send_box(SrvBox *sb, SrvConn *c, const Box *b);
void srv_send_cell(SrvConn *c, int x, int y, int z, int block, int state);
void srv_sim_attach(SrvDim *d);               /* srv_sim.c */
void srv_sim_step(Server *s, float dt);
void srv_sim_load(SrvDim *d);
void srv_record(SrvDim *d, int x, int y, int z, int block, int state);
int srv_spawn_y(Server *s, int x, int z); /* above */
bool srv_in(const SrvConn *c, const SrvDim *d); /* und-: c a player in d's world */
bool srv_box_block(int block);
void srv_edit(Server *s, SrvConn *c, const NetCell *cells, int n); /* srv_use.c */
bool srv_use(Server *s, SrvConn *c, const uint8_t *p, int n);
void srv_sign_out(Server *s, SrvConn *c, int x, int y, int z);
bool srv_mob(Server *s, SrvConn *c, const uint8_t *p, int n); /* srv_mob.c: USE, TRADE */
void srv_mobs_step(SrvDim *d, float dt); /* squid, pets, villagers round every player in d */
uint8_t srv_mob_flags(const Creature *k, int me, int *count); /* NET_T_*, for player me */
int srv_owner(Server *s, const SrvConn *c); /* its pets' owner number, -1 none */
/* srv_dash.c: the console's screen, and an admin's typed line. */
int srv_dash_text(const Server *s, char *out, int cap);
bool srv_admin(Server *s, const char *line, char *reply, int cap);
int srv_players(const Server *s);
SrvChunk *srv_edits_find(SrvEdits *e, int32_t cx, int32_t cz, bool make); /* srv_edits.c */
bool srv_edits_init(SrvEdits *e, const char *dir);
void srv_edits_free(SrvEdits *e);
bool srv_edits_put(SrvEdits *e, int x, int y, int z, int block, int state);
void srv_edits_apply(SrvEdits *e, Chunk *c, int cx, int cz);
bool srv_edits_save(SrvEdits *e);
bool srv_bans_read(Server *s);                /* srv_files.c */
bool srv_bans_write(const Server *s);
bool srv_banned(const Server *s, const uint8_t id[NET_ID_BYTES], uint32_t ip);
/* srv_proxy.c: 127.x.x.x (a local tunnel's address: never banned or counted by address). */
bool srv_loopback(uint32_t ip);
/* A PROXY protocol header (v2 binary, or v1 text) at the start of p (n bytes):
 * bytes it takes (> 0) with *ip the client's address if it names one (left
 * as it was for LOCAL, UNKNOWN), 0 if more is needed, -1 if it is not one. */
int srv_proxy_parse(const uint8_t *p, int n, uint32_t *ip);
/* srv_input() on a connection still owed its header: false while it is not
 * whole (or bad: closed); true with data and n moved past it, c->ip the
 * player's own address, and the refusals srv_accept() could not make done. */
bool srv_proxy_take(Server *s, SrvConn *c, const uint8_t **data, int *n);
bool srv_world_read(Server *s);
bool srv_world_write(Server *s);
SrvSeen *srv_seen(Server *s, const uint8_t id[NET_ID_BYTES], bool make);
bool srv_write_file(const char *path, const void *data, long n);
void *srv_read_file(const char *path, long *n);
bool srv_mkdir(const char *path);
/* srv_under.c (und-): both worlds made, or read; the one below's own file
 * (under/world.dat: the link, its boxes, signs and creatures, and who is
 * below); a player's world; the rift step; NET_C_DIM; may a rift cell be
 * set there. */
bool srv_dims_init(Server *s);                 /* before srv_world_read() */
bool srv_dims_open(Server *s);                 /* after: false if under/world.dat is damaged */
void srv_dims_free(Server *s);
void srv_keep(Server *s, const SrvConn *c);    /* c's place, bag and world into its SrvSeen */
bool srv_under_write(Server *s);
SrvDim *srv_dim(Server *s, const SrvConn *c);
void srv_under_step(Server *s, float dt);
bool srv_under_msg(Server *s, SrvConn *c, const uint8_t *p, int n);
bool srv_rift_ok(SrvDim *d, int x, int y, int z);

#endif
