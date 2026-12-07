#ifndef ACHIEVE_H
#define ACHIEVE_H

#include <stdbool.h>
#include <stdint.h>

#include "stats.h"

/* Achievements (roadmap row 7-07, kickoff answers P-11 and I-15): light
 * goals, each earned once in a world and kept with it (achievements.dat,
 * save_achieve.h). Only a survival world earns them, as in Minecraft on
 * consoles: a creative world has every block and no crafting, cooking,
 * eating or dying, so the goals would mean nothing there. Its page still
 * lists them, all dim.
 *
 *   GETTING WOOD        break a log (use_broke())
 *   BENCHMARK           make a crafting table (craft.c, craft_list.c)
 *   TIME TO MINE        make a pickaxe, any kind
 *   GETTING AN UPGRADE  make a stone pickaxe
 *   HOT TOPIC           make a furnace
 *   HOT STUFF           a furnace cooks something (furnace.c)
 *   LIGHT IT UP         place a torch (use_placed())
 *   A BITE TO EAT       eat food (the FOOD EATEN stat)
 *   FRESH MEAT          kill an animal (the ANIMALS KILLED stat)
 *   MONSTER HUNTER      kill a monster (the MONSTERS KILLED stat)
 *   GREEN THUMB         plant seeds (use_farm())
 *   SWEET DREAMS        sleep the night away in a bed (bed_use())
 *   SURVIVE THE NIGHT   alive from nightfall to sunrise, no death between
 *   SET SAIL            ride a boat
 *   ON A RAIL           ride a minecart
 *   SIGN HERE           write words on a sign (sign_write())
 *   LONG WALK           walk ACHIEVE_WALK_BLOCKS (the WALKED stat)
 *   DEEP DIGGER         break ACHIEVE_DIG_BLOCKS (the BLOCKS BROKEN stat)
 *   ENCHANTER           MECH-26: enchant a tool or armour (enchant_ui.c)
 *   FISHER              catch a fish (the FISH CAUGHT stat)
 *   TRADER              trade with a villager (the TRADES MADE stat)
 *   DOWN BELOW          reach the underworld (survive_play.c)
 *   MASTER COOK         cook ACHIEVE_COOK_ITEMS things in a furnace (the ITEMS COOKED stat)
 *   SURVIVOR            play through ACHIEVE_DAYS days of the sky's clock (the TIME PLAYED stat)
 *
 * The game's places that do a goal's thing call achieve_earn() (or
 * achieve_broke(), achieve_placed(), achieve_crafted()) on achieve_live();
 * achieve_step(), each frame, earns the ones the stats (stats.h), the time
 * of day and the vehicle ridden show. A goal just earned gets a banner on
 * the top screen for ACHIEVE_BANNER_SECS (achieve_draw.h), one at a time,
 * with a sound as it begins (achieve_chime()). Pure C, no 3DS calls, so
 * the PC tests run it. */

enum {
    ACHIEVE_WOOD,
    ACHIEVE_TABLE,
    ACHIEVE_PICKAXE,
    ACHIEVE_STONE_PICK,
    ACHIEVE_FURNACE,
    ACHIEVE_COOK,
    ACHIEVE_TORCH,
    ACHIEVE_EAT,
    ACHIEVE_ANIMAL,
    ACHIEVE_MONSTER,
    ACHIEVE_PLANT,
    ACHIEVE_SLEEP,
    ACHIEVE_NIGHT,
    ACHIEVE_BOAT,
    ACHIEVE_CART,
    ACHIEVE_SIGN,
    ACHIEVE_WALK,
    ACHIEVE_DIG,
    ACHIEVE_ENCHANT, /* MECH-26, from here: appended, so older achievements.dat files read on */
    ACHIEVE_FISH,
    ACHIEVE_TRADE,
    ACHIEVE_UNDER,
    ACHIEVE_COOKER,
    ACHIEVE_DAYS,
    ACHIEVE_BOSS, /* PLAY-10: appended, so files with the 24 before it read on */
    ACHIEVE_COUNT
};

#define ACHIEVE_COUNT_V1 18 /* the goals before MECH-26: achievements.dat saved then has this count */
#define ACHIEVE_COUNT_V2 24 /* the goals before PLAY-10 */
#define ACHIEVE_COOK_ITEMS 20u
#define ACHIEVE_DAYS_N 10u /* of SKY_DAY_SECONDS each */

#define ACHIEVE_NONE (-1)
#define ACHIEVE_ALL ((1u << ACHIEVE_COUNT) - 1u) /* every goal's bit */
#define ACHIEVE_WALK_BLOCKS 1000u
#define ACHIEVE_DIG_BLOCKS 1000u
#define ACHIEVE_BANNER_SECS 3.0f
#define ACHIEVE_DAY_END 0.5f /* sunset (sky.h): before it, the sun is up */
#define ACHIEVE_TEXT 12      /* "24 OF 24", with its end */

typedef struct {
    uint32_t earned;   /* bit i: goal i earned in this world (kept) */
    bool on;           /* this world earns them: a survival one */
    uint32_t waiting;  /* earned, its banner not shown yet */
    int banner;        /* the goal whose banner shows, or ACHIEVE_NONE */
    float banner_left; /* seconds it has left */
    bool chime;        /* a banner just began: its sound is due */
    bool stepped;      /* there was a last frame, at... */
    float last_time;   /* ...this time of day */
    bool watching;     /* night fell with the player alive, and... */
    uint32_t deaths;   /* ...this many deaths so far then */
    bool seed;         /* a world with no achievements.dat: its first survival frame
                          records the counts already met as earned, no banner */
} Achieve;

/* What achieve_step() looks at besides the stats, each frame. */
typedef struct {
    bool survival; /* a survival world */
    bool alive;    /* the player's health above 0 */
    float daytime; /* the time of day (sky.h) */
    int riding;    /* VEHICLE_BOAT or VEHICLE_CART ridden (vehicle.h), or -1 */
} AchieveFrame;

/* None earned or waiting, no banner, off, no last frame. */
void achieve_init(Achieve *a);

/* Goal g done: earned, its banner waiting, if a is on and it was not
 * earned before. True if it was earned now. Nothing for a goal that is
 * not one. */
bool achieve_earn(Achieve *a, int g);

/* Has goal g been earned? */
bool achieve_has(const Achieve *a, int g);

/* How many goals have been earned. */
int achieve_count(const Achieve *a);

/* The hooks' goals: R broke block (a log: GETTING WOOD); L placed block
 * (a torch: LIGHT IT UP); crafting made id (a crafting table, a furnace, a
 * pickaxe, a stone one: each its goal). */
void achieve_broke(Achieve *a, int block);
void achieve_placed(Achieve *a, int block);
void achieve_crafted(Achieve *a, int id);

/* Mark a as read from a world that has no achievements.dat (one made before
 * row 7-07): its next achieve_step() with survival on records the goals the
 * stats (eaten, kills, walked, broken) already meet as earned, with no
 * banner, once. Goals met after that show their banner as usual. */
void achieve_seed(Achieve *a);

/* A frame of dt seconds: on is f->survival; the goals st and f show are
 * earned; SURVIVE THE NIGHT watches from the frame night falls (the time
 * of day passing bed.h's BED_NIGHT_FROM) to the first with the sun up
 * (before ACHIEVE_DAY_END, sleeping too), the player alive and dying no
 * more; the banner counts down, and when none shows the waiting goal
 * first in the list gets it. */
void achieve_step(Achieve *a, const Stats *st, const AchieveFrame *f, float dt);

/* Did a banner begin since last asked? Asking clears it. */
bool achieve_chime(Achieve *a);

/* Goal g's name ("GETTING WOOD") and what earns it ("BREAK A LOG"), in
 * the font's letters; "" for none. */
const char *achieve_name(int g);
const char *achieve_how(int g);

/* "7 OF 18": how many earned, of how many. */
void achieve_count_text(const Achieve *a, char text[ACHIEVE_TEXT]);

/* The open world's achievements: savebg.c reads them in and saves them. */
Achieve *achieve_live(void);

#endif
