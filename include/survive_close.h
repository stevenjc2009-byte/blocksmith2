#ifndef SURVIVE_CLOSE_H
#define SURVIVE_CLOSE_H

#include "survive.h"

/* Once a frame: close a crafting table, chest or furnace the player walked
 * away from or that broke (row 5-09), or whose double-chest twin broke
 * (sto-), and give the experience for things taken out of a furnace.
 * Split from survive_step() (survive.c, 400-line rule). 3DS only. */
void survive_close_far(const SurviveParts *sp);

#endif
