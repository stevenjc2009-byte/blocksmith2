#ifndef MECH_RULES_H
#define MECH_RULES_H

#include <stdbool.h>

#include "gamemode.h"
#include "weather.h"
#include "world.h"

/* MECH-1 and MECH-27: a world's difficulty and its game rules, kept apart
 * from GameRules (gamemode.h: two fields, set in dozens of places). One
 * world is played at a time (the 3DS) or served (the server), so they are
 * one pair of values, set when a world starts: mech_rules_reset() first,
 * then the new-world screen (start.c) or a saved world (world.dat, save.h:
 * version 12) or server.cfg sets them. A game on a server is NORMAL, all
 * rules on: the server's own are what it plays by, and nothing on the wire
 * names them.
 *
 * Difficulty: PEACEFUL has no monsters. EASY: monsters hit for half (a
 * half heart at least), and no more than half as many about. NORMAL is the
 * game as it was. HARD: hits half as much again (up to the next half
 * heart), and the body tires half as fast again.
 * Rules (each can be switched off): MONSTERS, WEATHER (always clear),
 * DAYCYCLE (the time of day stands still; a bed still skips a night). */

typedef enum { MECH_PEACEFUL, MECH_EASY, MECH_NORMAL, MECH_HARD, MECH_DIFF_COUNT } MechDiff;

#define MECH_RULE_MONSTERS 1u
#define MECH_RULE_WEATHER 2u
#define MECH_RULE_DAYCYCLE 4u
#define MECH_RULES_ALL 7u /* the bits of mech_rules_off() that mean something */

/* The difficulty; NORMAL at first. mech_set_diff() ignores a value out of range. */
MechDiff mech_diff(void);
void mech_set_diff(MechDiff d);
void mech_diff_next(void); /* PEACEFUL .. HARD, and round to the start */
const char *mech_diff_word(MechDiff d);
/* The difficulty named by a server.cfg word ("peaceful", "easy", "normal",
 * "hard"; anything else NORMAL). */
MechDiff mech_diff_parse(const char *word);

/* Which rules are switched off (the bits above); none at first. */
unsigned mech_rules_off(void);
void mech_set_rules_off(unsigned off);
bool mech_rule_on(unsigned rule);
void mech_rule_set(unsigned rule, bool on);
/* The next of the eight sets of rules (everything on first), round to the start. */
void mech_rules_next(void);
/* Three letters for the new-world screen: M, W, D, each a "-" when off. */
void mech_rules_code(char out[4]);

/* off with the rule named by a server.cfg key ("monsters", "weather", "daycycle") set from
 * its value: "off" switches it off, anything else on. Another key: off as it was. */
unsigned mech_rule_cfg(unsigned off, const char *key, const char *value);

void mech_rules_reset(void); /* NORMAL, every rule on */
/* gamerules_settle(r), and a world that is not survival has no difficulty or rules (the new-world
 * screen shows them for survival only): mech_rules_reset(). Called as the new-world screen ends. */
void mech_rules_settle(GameRules *r);

/* MECH-8: no monster is made within MECH_BED_SAFE blocks (across) and MECH_BED_SAFE_UP above or
 * below of a bed, either half. (A lit torch keeps them off already: monster_dark().) */
#define MECH_BED_SAFE 5
#define MECH_BED_SAFE_UP 2
bool mech_near_bed(const World *w, int x, int y, int z);

/* Are monsters about at all: not PEACEFUL and the MONSTERS rule on. */
bool mech_monsters_on(void);
/* A monster's hit of halves half hearts, as this difficulty has it. */
int mech_scale_hit(int halves);
/* The monster cap cap, as this difficulty has it (0 when none). */
int mech_monster_cap(int cap);
/* Seconds of tiredness to add each second (survival_tire): 0, or 0.5 on HARD. */
float mech_hunger_extra(void);
/* dt seconds of the day, or 0 with DAYCYCLE off. */
float mech_time(float dt);
/* weather_step(), or with WEATHER off: dry at once. */
void mech_weather(Weather *w, float dt);

#endif
