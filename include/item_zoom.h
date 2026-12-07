#ifndef ITEM_ZOOM_H
#define ITEM_ZOOM_H

#include <stdbool.h>

#include "mat4.h"

/* ITM-14: the zoom lens (item.h's ITEM_ZOOM_LENS), a brass spyglass: while
 * it is the item in the hand the world is seen through it, ZOOM_FACTOR times
 * nearer (the field of view narrower by that much, as tan of its half). The
 * hand itself is drawn as ever. Made of a glass block between two gold ingots
 * (recipe_item.c). Pure C: view.c asks zoom_proj() once a frame. */

#define ZOOM_FACTOR 3.0f

/* Is id the zoom lens? */
bool zoom_held(int id);

/* The projection to draw the world with when id is held: proj itself if it
 * is not the lens, else *scratch filled with proj but ZOOM_FACTOR times
 * longer on both axes (mat4_persp_tilt()'s f). */
const Mat4 *zoom_proj(Mat4 *scratch, const Mat4 *proj, int id);

#endif
