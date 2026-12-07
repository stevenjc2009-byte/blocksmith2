#ifndef CONTROLS_H
#define CONTROLS_H

#include <3ds.h>

#include "camera.h"
#include "keymap.h"
#include "look.h"
#include "player.h"
#include "gamemode.h"
#include "settings.h"
#include "survival.h"
#include "world.h"

/* Reading the Circle Pad, the look keys and the C-stick while playing. 3DS
 * calls, so not in the PC tests; what they turn into is worked out in
 * walk.c and look.c, which are. */

/* Row 7-03: the game's buttons are read through m (kept, not copied, so a
 * change on the controls page counts at once): keys_down() and keys_held()
 * are hidKeysDown() and hidKeysHeld() with each action's button where it
 * is out of the box (keymap_apply()). START, SELECT and touch are as they
 * are. Menus read the buttons themselves, as they are. */
void controls_use(const KeyMap *m);
u32 keys_down(void);
u32 keys_held(void);

/* Walking speed from the Circle Pad, by where the camera faces, for a
 * step of dt seconds by player p in w. D-pad Down turns *sneak on and off
 * (row 5-11); while it is on the speed is sneak_walk()'s (sneak.h). */
void read_walk(const Camera *cam, const Player *p, const World *w, float dt, bool *sneak,
               float *vx, float *vz);

/* PLAY-5: sprinting (sprint.h). Call after read_walk() with its *vx and
 * *vz: a double push of the Circle Pad forward, held, runs faster and
 * hungrier while can (not sneaking, not riding). True while running. */
bool read_sprint(Survival *sv, const GameRules *r, bool can, float dt, float *vx, float *vz);

/* The look keys held, leaving out those in ignore. */
void read_look(LookInput *in, u32 ignore);

/* Row 7-02: the settings screen's keys and touches (settings.h) while it
 * is open: a touch beginning, the D-pad and A; on the controls, stats or
 * textures page the buttons pressed go to settings_key() (rows 7-03, 7-06,
 * 7-12), then what the textures page asks for is done
 * (texpack_glue_poll()); otherwise settings_live() after the list's keys. */
void read_settings(Settings *s);

/* What the settings do outside the game's own reads: the volumes to the
 * sound (sound_volume()) and, row 7-13, NEW 3DS SPEED to the system
 * (settings_hardware(); the first call asks whether this is a New 3DS).
 * At start-up, once the kept settings are read, and every frame the
 * settings are open. */
void settings_live(Settings *s);

#endif
