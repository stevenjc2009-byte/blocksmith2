#ifndef CONTROLS_H
#define CONTROLS_H

#include <3ds.h>

#include "camera.h"
#include "look.h"
#include "player.h"
#include "settings.h"
#include "world.h"

/* Reading the Circle Pad, the look keys and the C-stick while playing. 3DS
 * calls, so not in the PC tests; what they turn into is worked out in
 * walk.c and look.c, which are. */

/* Walking speed from the Circle Pad, by where the camera faces, for a
 * step of dt seconds by player p in w. D-pad Down turns *sneak on and off
 * (row 5-11); while it is on the speed is sneak_walk()'s (sneak.h). */
void read_walk(const Camera *cam, const Player *p, const World *w, float dt, bool *sneak,
               float *vx, float *vz);

/* The look keys held, leaving out those in ignore. */
void read_look(LookInput *in, u32 ignore);

/* Row 7-02: the settings screen's keys and touches (settings.h) while it
 * is open: a touch beginning, the D-pad, A and B; then the volumes go to
 * the sound (sound_volume()). */
void read_settings(Settings *s);

#endif
