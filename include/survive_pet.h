#ifndef SURVIVE_PET_H
#define SURVIVE_PET_H

#include <stdbool.h>

#include "survive.h"

/* pets-: taming and keeping a wolf or cat in the game (pet.h): the 3DS
 * glue, split from survive.c (400-line rule). 3DS only. */

/* L on animal (an index into the world's animals, or -1 for none): a bone
 * or raw fish tries to tame it (hearts or smoke; the item is spent in a
 * survival world), an empty hand makes its owner's tamed pet sit or stand.
 * True if it did something, so L does nothing more. */
bool survive_pet_use(const SurviveParts *sp, int animal);

/* Once a frame, before the animals think: wild wolves and cats made near
 * the player, tamed ones following and biting (pets_keep(), pets_step()). */
void survive_pet_step(const SurviveParts *sp, float dt);

#endif
