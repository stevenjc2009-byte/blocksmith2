#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

/* Row 6-04b: plays the sound effects (sfx.h) on the 3DS through the DSP
 * (ndsp), up to SOUND_CHANNELS at once. 3DS only.
 *
 * The DSP needs its firmware, sdmc:/3ds/dspfirm.cdc (dumped from the
 * console by the DSP1 homebrew). Without it sound_init() fails and every
 * other call does nothing: the game runs silent, never stops. */

#define SOUND_CHANNELS 8 /* for the sound effects; the music has its own */
#define SOUND_MUSIC_BUFS 4      /* row 6-05: queued music pieces... */
#define SOUND_MUSIC_SAMPLES 2048 /* ...of this many samples: 0.37 s in all */

/* Start the DSP and make every clip. False: no sound this run. */
bool sound_init(void);

/* Play clip id (SFX_*) at volume 0 .. 1. When every channel is busy, the
 * one started longest ago gives way. */
void sound_play(int id, float volume);

/* BUILD-6: the same, played rate times as fast (and so as high). */
void sound_play_rate(int id, float volume, float rate);

/* Row 7-02: the music's and the sound effects' volumes, 0 .. 1 (the
 * settings screen's). Kept from before sound_init() too. */
void sound_volume(float music, float sfx);

/* Row 6-05: keep the music (music.h) going: make the next part of it for
 * each queued piece the DSP has finished. Once a frame. */
void sound_music(void);

/* Stop the DSP and free the clips. */
void sound_exit(void);

#endif
