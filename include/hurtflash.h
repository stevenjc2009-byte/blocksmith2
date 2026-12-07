#ifndef HURTFLASH_H
#define HURTFLASH_H

#include <stdbool.h>

/* v0.4.0 looks (LIGHT-19): when the player loses health the edge of the
 * picture turns red for HURTFLASH_S seconds, fading out.
 * Plain C, no 3DS calls: view.c steps it each frame and frame.c's
 * frame_hurt() lays it over the top screen's picture (as frame_banner()
 * lays the achievement banner), only while it shows. */
#define HURTFLASH_S 0.3f

typedef struct {
    int last;    /* the health seen last frame (0 before the first: a first sight never flashes) */
    float left;  /* seconds of flash left */
} HurtFlash;

/* This frame's health and the seconds since the last. A fall in health
 * starts the flash over; a rise (a heal, a respawn) does not. Start it zeroed. */
void hurtflash_step(HurtFlash *f, int health, float dt);

/* How strong the flash is now, 0 (none) .. 1 (just hurt). LIGHT-19's
 * second half: at HURTFLASH_LOW_HALVES health or less (two hearts), alive,
 * never under HURTFLASH_LOW_LEVEL, so a dim red edge stays until healed. */
#define HURTFLASH_LOW_HALVES 4
#define HURTFLASH_LOW_LEVEL 0.35f
float hurtflash_level(const HurtFlash *f);

/* Lay the flash of strength `level` over the w x h BGR8 picture (400 x 240,
 * kept as framebuffer.h describes): a band HURTFLASH_BAND pixels wide round
 * the edge is mixed towards red, at most HURTFLASH_EDGE_PCT percent at the
 * very edge and none at the band's inside, all times level. The middle is
 * not touched (a third of the pixels, so a hit costs little). level 0
 * changes nothing. */
#define HURTFLASH_EDGE_PCT 70
#define HURTFLASH_BAND 30
void hurtflash_draw_bgr8(unsigned char *buf, int w, int h, float level);

#endif
