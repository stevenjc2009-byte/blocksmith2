#ifndef SURVIVE_VILL_H
#define SURVIVE_VILL_H

#include <stdbool.h>

#include "survive.h"

/* vil-: villagers and trading in the game (vill.h, trade_ui.h): the 3DS
 * glue, split from survive.c (400-line rule). 3DS only. */

/* L on animal (an index into the world's animals, or -1 for none): with
 * the trade panel open, L shuts it; on a villager, L opens its panel (the
 * bag, crafting grid and a chest shut). True if it did either, so L does
 * nothing more. */
bool survive_vill_use(const SurviveParts *sp, int animal);

/* Once a frame, before the animals think: villagers made in the villages
 * round the player and their days and nights (vills_keep(), vills_step());
 * the panel shut once the player is dead, walks off, or opens a chest. */
void survive_vill_step(const SurviveParts *sp, float dt);

#endif
