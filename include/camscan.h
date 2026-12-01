#ifndef CAMSCAN_H
#define CAMSCAN_H

#include <stdbool.h>
#include <stdint.h>

/* The 3DS's outer camera, for scanning a seed's QR code (roadmap row
 * 9-13, seedqr.h). 3DS calls, so not in the PC tests, and not testable in
 * the emulator either (it has no camera): kept small, every CAMU call's
 * result checked, the camera let go on camscan_close().
 *
 * Pictures are CAMSCAN_PIC_W x CAMSCAN_PIC_H, the bottom screen's own size, in the
 * camera's RGB565. */

#define CAMSCAN_PIC_W 320
#define CAMSCAN_PIC_H 240

/* Start the outer camera. False, with the camera left as it was, if any
 * step fails (no camera, or another app has it). */
bool camscan_open(void);

/* Wait for the next picture (up to a second): a pointer to CAMSCAN_PIC_W *
 * CAMSCAN_PIC_H RGB565 pixels, row by row from the top left, good until the
 * next call; NULL if none came. */
const uint16_t *camscan_frame(void);

/* Stop the camera and give its memory back. Safe if it was not open. */
void camscan_close(void);

/* One RGB565 picture as grey bytes (0 black .. 255 white), n pixels. */
void camscan_grey(const uint16_t *rgb, uint8_t *grey, int n);

#endif
