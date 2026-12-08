#ifndef WORLDTHUMB_H
#define WORLDTHUMB_H

#include <stdbool.h>
#include <stdint.h>

/* FEAT-6: a small picture of each world. When a single-player world is
 * left, the middle square of the last picture on the top screen, shrunk to
 * WORLDTHUMB_SIZE square (each pixel the mean of the pixels it covers; the
 * crosshair's box is filled from the rows over it), is
 * kept in the world's folder as WORLDTHUMB_FILE, a PNG (png.h). On the
 * world list the chosen world's picture shows on the top screen, over the
 * turning title world: WORLDTHUMB_SCALE times its size with a white frame
 * WORLDTHUMB_FRAME wide, right of middle under the game's name. A world
 * with no picture (saved before, or its file damaged) shows none, as
 * before. world.dat is not changed; a backup does not copy the picture.
 * Pure C, no 3DS calls, so the PC tests run it; game.c takes the picture,
 * title.c shows it. */

#define WORLDTHUMB_SIZE 64
#define WORLDTHUMB_PX (WORLDTHUMB_SIZE * WORLDTHUMB_SIZE)
#define WORLDTHUMB_FILE "thumb.png"
#define WORLDTHUMB_SCALE 2
#define WORLDTHUMB_FRAME 2
#define WORLDTHUMB_X 264 /* the picture's left edge on the top screen (400 wide) */
#define WORLDTHUMB_Y 84  /* its top: under the name (title_view.h), over the update hint */
#define WORLDTHUMB_ROWS 4 /* as WORLDLIST_ROWS: the pictures kept at once */

/* The picture: fb as a screen's is kept (w x h seen, standing on its
 * side, BGR8: fb_put_bgr8()), its middle h x h square shrunk into px
 * (0xRRGGBBAA, row by row from the top, as png.h's). */
void worldthumb_make(const uint8_t *fb, int w, int h, uint32_t px[WORLDTHUMB_PX]);

/* px as dir/WORLDTHUMB_FILE (by way of a .tmp file). */
bool worldthumb_save(const char *dir, const uint32_t px[WORLDTHUMB_PX]);

/* dir/WORLDTHUMB_FILE into px; false if there is none, or it is not a PNG
 * of WORLDTHUMB_SIZE square that reads. */
bool worldthumb_load(const char *dir, uint32_t px[WORLDTHUMB_PX]);

/* px framed, at WORLDTHUMB_X, WORLDTHUMB_Y, into a w x h picture kept as
 * fb_put_bgr8() describes. */
void worldthumb_draw_bgr8(unsigned char *buf, int w, int h, const uint32_t px[WORLDTHUMB_PX]);

/* The pictures of the world list's rows, read when the rows' worlds
 * change (a scroll, a delete), not when the cursor moves. */
typedef struct {
    int id[WORLDTHUMB_ROWS]; /* the world each was read for; 0 none */
    bool ok[WORLDTHUMB_ROWS];
    uint32_t px[WORLDTHUMB_ROWS][WORLDTHUMB_PX];
} WorldThumbs;

/* Forget them all (a world was played: its picture is new). */
void worldthumbs_forget(WorldThumbs *t);

/* The chosen world's picture, or NULL if it has none: ids are the list's
 * worlds (count of them), top the one in its first row, sel the chosen.
 * Reads from root's worlds (save.h) the rows whose world is not the one
 * read before. */
const uint32_t *worldthumbs_chosen(WorldThumbs *t, const char *root, const int *ids, int count,
                                   int top, int sel);

#endif
