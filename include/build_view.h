#ifndef BUILD_VIEW_H
#define BUILD_VIEW_H

#include <stdbool.h>

#include "mat4.h"
#include "survive.h"

/* Row 9-12, the build tools in the game (build.h): the 3DS glue, split
 * from survive.c (400-line rule). 3DS only. */

/* Each frame (creative or not: in survival it does nothing): do a tapped
 * button with the crosshair's block and the held block, run a batch of the
 * edit running, and rebuild the chunk meshes it touched, build_view's
 * BUILD_VIEW_CHUNKS a frame (so the frame rate holds). dt seconds passed.
 * False only if a rebuild ran out of memory. */
bool build_view_frame(const SurviveParts *sp, float dt);

/* Draw the marks' outline boxes in the world (as survive_draw()). */
void build_view_draw(const SurviveParts *sp, const Mat4 *mvp);

/* Free the outline's vertices. */
void build_view_exit(void);

#endif
