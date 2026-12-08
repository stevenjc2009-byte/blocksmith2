#ifndef DIM_BANNER_H
#define DIM_BANNER_H

#include <stdbool.h>

/* DIM-18: the dimension's name on the top screen for a moment when the
 * player arrives in another one (a rift, a respawn, or a world opened
 * away from home), a box under the achievement banner's place. Pure C,
 * no 3DS calls, so the PC tests run it; frame.c draws it, view.c tells it
 * which dimension the player is in, each frame. */

#define DIM_BANNER_FRAMES 90 /* 3 s at 30 FPS */
#define DIM_BANNER_Y 70      /* the box's top on the top screen */
#define DIM_BANNER_PAD 8     /* box edge to its words */
#define DIM_BANNER_TEXT 24   /* a name's room, its end included */
#define DIM_BANNER_CLUE_FRAMES 150 /* DIM-12: 5 s for a clue (dim_story.h) */
#define DIM_BANNER_CLUE_TEXT 48    /* a clue's room, its end included */

typedef struct {
    int seen; /* the dimension it last saw the player in */
    int left; /* frames the box still shows; 0: none */
    int clue, clue_left; /* DIM-12: the row whose clue shows after the name, and its frames; -1, 0: none */
} DimBanner;

/* Seen home, nothing showing: a world opened at home shows no box. */
void dim_banner_init(DimBanner *b);

/* The player is in dim this frame: a new one starts the box. True if it
 * started. */
bool dim_banner_see(DimBanner *b, int dim);

/* DIM-12: dim's clue (its row's), shown once the name has gone, small. */
void dim_banner_clue(DimBanner *b, int dim);

/* A frame went by: one less to show (the name's first, then the clue's). */
void dim_banner_tick(DimBanner *b);

bool dim_banner_on(const DimBanner *b);

/* The name drawn: the row's name in capitals (the font has no others). */
void dim_banner_text(int dim, char out[DIM_BANNER_TEXT]);

/* The box, if it shows, into the top screen's w x h BGR8 picture (as
 * fb_put_bgr8() keeps it); nothing touched if not. */
void dim_banner_draw_bgr8(unsigned char *buf, int w, int h, const DimBanner *b);

/* The one the game draws (frame.c) and feeds (view.c). */
DimBanner *dim_banner_live(void);

#endif
