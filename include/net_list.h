#ifndef NET_LIST_H
#define NET_LIST_H

#include <stdbool.h>
#include <stdint.h>

#include "net_msg.h"

/* mp-: the server's list messages (net_msg.h): the players in range
 * (NET_S_PLAYERS), the creatures and drops in range (NET_S_CREATURES,
 * NET_S_DROPS, both "things") and a chunk's block edits (NET_S_EDITS).
 *
 * The players and things lists send only what changed since the last
 * list to that same player: TCP keeps every byte in order, so a position
 * goes as a small step (NET_P_POS) from the one sent before, and someone
 * standing still costs nothing. Each entry has a mask of the fields that
 * follow. A list is built with net_list_begin(), entries while
 * net_list_room() says they fit, then net_list_end(). */

#define NET_P_POS 0x01    /* i16 x3: the step from the last position sent */
#define NET_P_LOOK 0x02   /* u8 yaw, i8 pitch */
#define NET_P_FLAGS 0x04  /* u8 NET_F_* */
#define NET_P_HITS 0x08   /* u8 swing count */
#define NET_P_HELD 0x10   /* u16 id */
#define NET_P_HEALTH 0x20 /* u8 half hearts */
#define NET_P_ABS 0x40    /* i32 x3: a whole position (first sight, or a jump) */
#define NET_P_GONE 0x80   /* out of range or gone: nothing follows */
#define NET_P_ENTRY_MAX 27
#define NET_P_STEP 0x80   /* und-: on the slot byte: NET_P_POS's step as i8 x3 (wire only, read back as NET_P_POS) */

#define NET_T_POS 0x01   /* i16 x3 step */
#define NET_T_STEP 0x08  /* mp-: i8 x3 step instead, on the wire only (read back as NET_T_POS) */
#define NET_T_YAW 0x02   /* u8 */
#define NET_T_FLAGS 0x04 /* u8 NET_T_WALK .. */
#define NET_T_NEW 0x40   /* u16 kind (creature kind or item id), u8 count, i32 x3 */
#define NET_T_GONE 0x80
#define NET_T_ENTRY_MAX 26
#define NET_T_ID_MAX 1023

#define NET_T_WALK 0x01   /* a creature's flags */
#define NET_T_HURT 0x02
#define NET_T_AFLOAT 0x04
#define NET_T_TAMED 0x08 /* mp-: a pet tamed; count: its collar (a villager's: its job) */
#define NET_T_SIT 0x10
#define NET_T_MINE 0x20  /* ... and its owner is the player told */

#define NET_E_CLEAR 0x01 /* NET_S_EDITS: forget the chunk's edits first */
#define NET_E_ENTRY 4
#define NET_CELLS (16 * 16 * 128) /* cells in a chunk: x + z * 16 + y * 256 */

typedef struct {
    uint8_t slot, mask;
    int16_t d[3];
    NetPos abs;
    uint8_t yaw;
    int8_t pitch;
    uint8_t flags, hits;
    uint16_t held;
    uint8_t health;
} NetPEntry;

typedef struct {
    uint16_t tick;
    int n;
    NetPEntry e[NET_SLOTS];
} NetPlayers;

typedef struct {
    uint16_t id, kind;
    uint8_t mask, count;
    NetPos abs;
    int16_t d[3];
    uint8_t yaw, flags;
} NetTEntry;

typedef struct {
    uint16_t tick;
    int n;
    NetTEntry e[NET_THING_MAX];
} NetThings;

typedef struct {
    uint16_t cell;
    uint8_t block, state;
} NetCellEdit;

typedef struct {
    int32_t cx, cz;
    uint8_t flags;
    int n;
    NetCellEdit e[NET_EDIT_DOWN_MAX];
} NetEdits;

/* A players or things list (type NET_S_PLAYERS, _CREATURES or _DROPS)
 * stamped with tick; returns where it starts. */
int net_list_begin(NetW *w, int type, uint16_t tick);
/* Would `more` bytes still fit in the list that starts at start? */
bool net_list_room(const NetW *w, int start, int more);
void net_list_player(NetW *w, const NetPEntry *e);
void net_list_thing(NetW *w, const NetTEntry *e);
/* Close the list with count entries (1 .. 255). */
bool net_list_end(NetW *w, int start, int count);

bool net_get_players(const uint8_t *p, int n, NetPlayers *m);
bool net_get_things(const uint8_t *p, int n, int type, NetThings *m);

/* A chunk's edits: begin, add while net_list_room(w, start, NET_E_ENTRY)
 * and fewer than NET_EDIT_DOWN_MAX, end. */
int net_edits_begin(NetW *w, int32_t cx, int32_t cz, int flags);
void net_edits_add(NetW *w, const NetCellEdit *e);
bool net_edits_end(NetW *w, int start, int count);
bool net_get_edits(const uint8_t *p, int n, NetEdits *m);

/* A cell's number in its chunk, and back (local x, z 0 .. 15, y 0 .. 127). */
int net_cell(int lx, int y, int lz);
void net_uncell(int cell, int *lx, int *y, int *lz);

#endif
