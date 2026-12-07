#ifndef POTION_H
#define POTION_H

#include <stdbool.h>

#include "gamemode.h"
#include "hotbar.h"
#include "survival.h"

/* PLAY-8: potions. A brewing stand (brew_ui.h) turns a bottle of water
 * (item.h's ITEM_WATER_BOTTLE) and one ingredient into one of three
 * potions; L drinks the one held (survive_bottle.c):
 *   - healing (a melon slice): POTION_HEAL_HALF half-hearts back at once;
 *   - swiftness (sugar cane): walking and sprinting POTION_SPEED_X as fast
 *     for POTION_SECONDS;
 *   - night sight (a carrot): the dark lit up to POTION_NIGHT_FLOOR for
 *     POTION_SECONDS, fading out over its last POTION_NIGHT_FADE_S. It only
 *     changes the picture (gpu_shade.h's night): monsters still see a dark
 *     world dark.
 * In a survival world drinking takes the potion and leaves the glass
 * bottle; in creative it stays. What is left of each effect is not saved:
 * a world loaded, or the player dying, starts with none. Pure C. */

#define POTION_HEAL_HALF 8
#define POTION_SECONDS 180.0f
#define POTION_SPEED_X 1.2f
#define POTION_NIGHT_FLOOR 0.7f
#define POTION_NIGHT_FADE_S 10.0f

typedef struct {
    float speed; /* seconds of swiftness left */
    float night; /* seconds of night sight left */
} PotionFx;

/* The game's one. */
PotionFx *potion_live(void);

/* No effects. */
void potion_clear(PotionFx *fx);

/* Is id one of the potions? */
bool potion_is(int id);

/* The potion a bottle of water and ingredient brew to, or BLOCK_AIR. */
int potion_brew(int ingredient);

/* L with the chosen slot's item: if it is a potion, it is drunk (its
 * effect on fx and s; see above) and true; else false. */
bool potion_drink(PotionFx *fx, Survival *s, Hotbar *hb, const GameRules *r);

/* Time passes. */
void potion_step(PotionFx *fx, float dt);

/* How many times as fast the player walks: POTION_SPEED_X with
 * swiftness, else 1. */
float potion_speed(const PotionFx *fx);

/* How much night sight there is: 1 while more than POTION_NIGHT_FADE_S is
 * left, down to 0 as it runs out. */
float potion_night(const PotionFx *fx);

#endif
