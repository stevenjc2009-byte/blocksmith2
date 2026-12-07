#ifndef STATS_H
#define STATS_H

#include <stdbool.h>
#include <stdint.h>

/* The world's stats (roadmap row 7-06): what the player has done in this
 * world, counted while playing and kept with it (stats.dat, save_stats.h).
 * The settings screen's STATS page shows them (settings.h).
 *
 *   TIME PLAYED     seconds in the world (the settings screen open too)
 *   WALKED          blocks gone across on foot or swimming
 *   RODE            blocks gone across in a boat or a minecart
 *   BLOCKS BROKEN   blocks R broke, in either mode (use_broke())
 *   BLOCKS PLACED   blocks L put in the world (use_placed())
 *   ITEMS CRAFTED   items made, by the grid or the recipe list (craft.c)
 *   FOOD EATEN      times eaten (use_food())
 *   ANIMALS KILLED  animals R killed (use_hit())
 *   MONSTERS KILLED monsters R killed (use_hit())
 *   DEATHS          times the player's health ran out (survival.c)
 *   DEEPEST DEPTH   MECH-24: the most blocks they have been below the sea's top
 *                   (TERRAIN_SEA), 0 if never (a most, not a total: stats_height())
 *   HIGHEST POINT   MECH-24: the highest height their feet have been at
 *   JUMPS           MECH-24: times they left the ground rising (mech.c)
 *   DAMAGE TAKEN    MECH-24: half hearts lost to hurt, falls and starving (survival.c)
 *   FISH CAUGHT     MECH-24: catches reeled in (survive_fish.c)
 *   CROPS GROWN     MECH-24: wheat that ripened while the player was near (farm.c)
 *   TRADES MADE     MECH-24: trades done with a villager (trade.c)
 *   ITEMS COOKED    MECH-24: items a furnace finished (furnace.c)
 *
 * Distances are across the ground only (up and down do not count), each
 * frame's added up with what was not yet a whole block, so slow walking
 * counts too; a frame that moved the player more than STATS_JUMP_MAX
 * blocks (a respawn, a teleport) counts nothing. Each count stops at the
 * top of a uint32_t, never wrapping round. Pure C, no 3DS calls, so the PC
 * tests run it. */

enum {
    STATS_TIME,
    STATS_WALKED,
    STATS_RODE,
    STATS_BROKEN,
    STATS_PLACED,
    STATS_CRAFTED,
    STATS_EATEN,
    STATS_ANIMALS,
    STATS_MONSTERS,
    STATS_DEATHS,
    STATS_DEEPEST, /* MECH-24, from here: appended, so older stats.dat files read on */
    STATS_HIGHEST,
    STATS_JUMPS,
    STATS_DAMAGE,
    STATS_FISH,
    STATS_CROPS,
    STATS_TRADES,
    STATS_COOKED,
    STATS_COUNT
};

#define STATS_COUNT_V1 10 /* the stats before MECH-24: stats.dat saved then has this many */

#define STATS_JUMP_MAX 8.0f /* blocks in one frame: more is not walking */
#define STATS_TEXT 12       /* a value in words, with its end */

typedef struct {
    uint32_t n[STATS_COUNT];
    float secs;       /* time not yet a whole second */
    float walk, ride; /* distances not yet a whole block */
    float x, z;       /* where the player stood last frame... */
    bool placed;      /* ...once there was a last frame */
} Stats;

/* Every count 0, nothing part-way, no last frame. */
void stats_init(Stats *st);

/* Count `by` more of stat which (STATS_TIME ..), stopping at UINT32_MAX.
 * Nothing for a stat that is not one. */
void stats_add(Stats *st, int which, uint32_t by);

/* MECH-24: the player's feet are at height y: DEEPEST DEPTH and HIGHEST POINT
 * are the most seen (a most, not a count). */
void stats_height(Stats *st, float y);

/* stats_height() of the game's own. */
void stats_altitude(float y);

/* dt more seconds played. */
void stats_time(Stats *st, float dt);

/* The player now stands at (x, z), riding a boat or cart or not: the way
 * from last frame's place counts as walked or ridden. */
void stats_move(Stats *st, float x, float z, bool riding);

/* The game's own stats, the open world's (a world with no folder counts
 * too, it just is not saved): savebg.c reads them in and saves them. */
Stats *stats_live(void);

/* stats_add() to the game's own. */
void stats_bump(int which, uint32_t by);

/* A frame of play: stats_time() and stats_move() of the game's own. */
void stats_frame(float dt, float x, float z, bool riding);

/* Each stat's name on the STATS page ("TIME PLAYED"); "" for none. */
const char *stats_name(int which);

/* Seconds in words, no ':' or '.' (the font has neither): "5M 09S" under
 * an hour, "1H 05M" under 1000 hours, then "1234H". */
void stats_time_text(uint32_t secs, char text[STATS_TEXT]);

/* A count in words, 7 characters at most so it never runs into its name:
 * as it is up to 9999999, then thousands ("12345K") up to 999999999, then
 * millions ("4294M"); cut down, never rounded up. */
void stats_number_text(uint32_t n, char text[STATS_TEXT]);

/* Stat which of st as the STATS page shows it. */
void stats_value_text(const Stats *st, int which, char text[STATS_TEXT]);

#endif
