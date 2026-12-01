#ifndef PHOTO_FILE_H
#define PHOTO_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "save.h"

/* Row 7-11: a photo's file (photo.h). The top screen's picture, as the
 * 3DS keeps it (BGR8, standing on its side: fb_put_bgr8()), turned into a
 * PNG (RGB, 8 bits, png_encode_raw()) and written as photo_NNNN.png in the
 * photos folder, NNNN the next free number. Pure C, no 3DS calls, so the
 * PC tests run it; photo_play.c hands it the framebuffer. */

#define PHOTO_W 400 /* the top screen */
#define PHOTO_H 240

/* The PNG rows of a w x h picture fb (seen sizes; pixel (x, y) at
 * fb[(x * h + h - 1 - y) * 3], blue first): each row from the top, a 0
 * filter byte then red, green, blue for each pixel left to right, into raw
 * (h * (1 + 3 * w) bytes). */
void photo_rows(const uint8_t *fb, int w, int h, uint8_t *raw);

/* Bytes photo_png() writes for a w x h picture. */
size_t photo_png_size(int w, int h);

/* fb (as photo_rows()) as a PNG into out (cap bytes), raw as working room
 * (h * (1 + 3 * w) bytes). Returns the PNG's size, or 0 if cap is short. */
size_t photo_png(const uint8_t *fb, int w, int h, uint8_t *raw, uint8_t *out, size_t cap);

/* The number of a photo's file name, "photo_0001.png" .. (four digits,
 * any case), 1 .. PHOTO_MAX; 0 for any other name. */
int photo_name_number(const char *name);

/* The number the next photo in dir takes: one past the highest there,
 * or, that being past max, the lowest one free; -1 if 1 .. max are all
 * taken (max is at most PHOTO_MAX). A missing folder has none. */
int photo_free(const char *dir, int max);

/* dir/photo_NNNN.png into out; false if it does not fit. */
bool photo_path(char out[SAVE_PATH_MAX], const char *dir, int n);

/* Save fb (w x h, as photo_rows()) in dir (made if missing) as the next
 * free photo (photo_free(dir, max)), its number into *number. Returns
 * PHOTO_MSG_SAVED, PHOTO_MSG_FULL (nothing written) or PHOTO_MSG_FAILED
 * (no folder, no memory, the file not written whole: none is left). */
int photo_save(const char *dir, int max, const uint8_t *fb, int w, int h, int *number);

#endif
