#ifndef SFX_H
#define SFX_H

#include <stdint.h>

/* Row 6-04: the sound effects, made in code (kickoff answers F-7/F-8:
 * made by Claude). Each is a short mono 16-bit clip built at start-up from
 * noise and a swept tone, shaped by an envelope, so the ROM carries no
 * sound files. Pure C, no 3DS calls, so the PC tests run it; sound.c plays
 * them on the 3DS. */

#define SFX_RATE 22050 /* samples a second */

enum {
    SFX_BREAK_STONE, /* a block broken, by what it is made of (sfx_material()) */
    SFX_BREAK_WOOD,
    SFX_BREAK_SOFT,
    SFX_PLACE,       /* a block put down */
    SFX_STEP_STONE,  /* a footstep, by the block walked on */
    SFX_STEP_WOOD,
    SFX_STEP_SOFT,
    SFX_HURT,        /* the player hurt */
    SFX_EAT,         /* food eaten: three crunches */
    SFX_HIT,         /* an animal or monster hit */
    SFX_SPLASH,      /* into water */
    SFX_DOOR,        /* a door opened or shut */
    SFX_POP,         /* something picked up */
    SFX_GROWL,       /* a monster close by */
    SFX_SQUID_HURT,  /* a squid hit: soft, a short bubbly squeak */
    SFX_SQUID_DIE,   /* a squid killed: a longer soft sigh downwards */
    SFX_NOTE,        /* BUILD-6: a note block's pluck, F sharp (sound_play_rate() for the others) */
    SFX_THUNDER,     /* LIGHT-5: thunder after lightning: a long low rumble */
    SFX_DRIP,        /* FEAT-9 (ambient.h): a drop falling in a cave, a falling plink */
    SFX_WIND,        /* FEAT-9: a slow low rush of wind */
    SFX_BIRD,        /* FEAT-9: three rising chirps */
    SFX_CRICKET,     /* FEAT-9: six short high trills */
    SFX_COUNT
};

/* What a block sounds like broken or walked on. */
#define SFX_STONE 0
#define SFX_WOOD 1
#define SFX_SOFT 2 /* earth, sand, leaves, plants, snow: dull */

int sfx_material(int block);

/* Clip id's length in samples, at SFX_RATE: above 0, under a second. */
int sfx_length(int id);

/* Fill out (sfx_length(id) samples) with clip id. The same every time. */
void sfx_render(int id, int16_t *out);

#endif
