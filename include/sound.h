#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

/* Row 6-04b: plays the sound effects (sfx.h) on the 3DS through the DSP
 * (ndsp), up to SOUND_CHANNELS at once. 3DS only.
 *
 * The DSP needs its firmware, sdmc:/3ds/dspfirm.cdc (dumped from the
 * console by the DSP1 homebrew). Without it sound_init() fails and every
 * other call does nothing: the game runs silent, never stops. */

#define SOUND_CHANNELS 8

/* Start the DSP and make every clip. False: no sound this run. */
bool sound_init(void);

/* Play clip id (SFX_*) at volume 0 .. 1. When every channel is busy, the
 * one started longest ago gives way. */
void sound_play(int id, float volume);

/* Stop the DSP and free the clips. */
void sound_exit(void);

#endif
