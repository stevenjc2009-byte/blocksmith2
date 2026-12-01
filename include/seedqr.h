#ifndef SEEDQR_H
#define SEEDQR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "seed.h"

/* Share a world's seed by QR code (roadmap row 9-13). The world list's QR
 * button (or the D-pad's right) shows the chosen world's seed as a QR code
 * on the bottom screen, with the seed written under it, for a phone's
 * camera or another 3DS; the new-world screen's SCAN QR button (or the
 * D-pad's right) opens the outer camera and fills in the seed from a code
 * it sees (camscan.h). The code's text is "BS2SEED:" and the seed as
 * seed_to_text() writes it, "BS2SEED:-1234": the seed is all of what makes
 * a world (terrain.h; the game mode and death rule do not change the
 * ground), so nothing else goes in. Pure C, no 3DS calls, so the PC tests
 * can run it.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

#define SEEDQR_PREFIX "BS2SEED:"
#define SEEDQR_PAYLOAD_SIZE 24 /* the prefix, the longest seed and the end */

/* The world list's QR button: "RIGHT QR" in the title row, small words. */
#define SEEDQR_SHOW_X 160
#define SEEDQR_SHOW_Y 6
#define SEEDQR_SHOW_W 56
#define SEEDQR_SHOW_H 20

/* The new-world screen's SCAN QR button, right of the "SEED" label. */
#define SEEDQR_SCAN_X 222
#define SEEDQR_SCAN_Y 54
#define SEEDQR_SCAN_W 94
#define SEEDQR_SCAN_H 22

/* The code screen: the code drawn SEEDQR_SCALE_MAX screen pixels a module
 * (less if it would not fit), light all round it for SEEDQR_QUIET modules,
 * its top SEEDQR_TOP_Y down; the seed in gold, twice the font's size,
 * SEEDQR_TEXT_Y down; "B  BACK" in grey at the top right (the FPS box takes the top left). */
#define SEEDQR_SCALE_MAX 6
#define SEEDQR_QUIET 4
#define SEEDQR_TOP_Y 2
#define SEEDQR_TEXT_Y 210
#define SEEDQR_BACK_RIGHT 4 /* gap from the right edge */
#define SEEDQR_BACK_Y 4

/* What reading a camera picture found. */
typedef enum {
    SEEDQR_NOTHING, /* no QR code that reads */
    SEEDQR_FOREIGN, /* one that reads, but it is not a Blocksmith seed */
    SEEDQR_SEED     /* a seed code: its seed is in *seed */
} SeedQrRead;

/* The text a seed's code holds. */
void seedqr_payload(uint32_t seed, char text[SEEDQR_PAYLOAD_SIZE]);

/* A code's text (len bytes, no end needed) as a seed. Only exactly
 * "BS2SEED:" and a whole number as seed_to_text() writes it (no spaces, no
 * plus sign, no leading zeros, in int32_t's range) counts; anything else
 * leaves *seed alone and is false. */
bool seedqr_parse(const char *text, size_t len, uint32_t *seed);

/* Is (x, y) on the world list's QR button? On the new-world screen's? */
bool seedqr_show_button_at(int x, int y);
bool seedqr_scan_button_at(int x, int y);

/* Draw the world list's QR button, or the new-world screen's SCAN QR, over
 * the picture already there (BGR8, w x h seen: 320 x 240, kept the way
 * fb_put_bgr8() describes); only its box is touched. */
void seedqr_show_button_draw_bgr8(unsigned char *buf, int w, int h);
void seedqr_scan_button_draw_bgr8(unsigned char *buf, int w, int h);

/* Draw the code screen for the seed over the whole picture. */
void seedqr_draw_bgr8(unsigned char *buf, int w, int h, uint32_t seed);

/* Look for a code in a grey picture (w x h bytes, 0 black to 255 white,
 * row by row) and read a seed from it. The reader keeps its memory
 * between calls (for a new picture size it makes it again); seedqr_read_end()
 * gives it back. */
SeedQrRead seedqr_read_gray(const uint8_t *gray, int w, int h, uint32_t *seed);
void seedqr_read_end(void);

#endif
