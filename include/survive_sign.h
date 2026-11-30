#ifndef SURVIVE_SIGN_H
#define SURVIVE_SIGN_H

#include "mat4.h"
#include "survive.h"

/* Signs in the game (roadmap row 7-10, sign.h): the 3DS glue, split from
 * survive.c (400-line rule). 3DS only. */

/* The 3DS keyboard for the sign at (x, y, z), its words in it now: OK keeps
 * what was typed (sign_write(); all blank leaves the sign blank), Cancel
 * changes nothing. Called on placing a sign and on L at one. */
void survive_sign_edit(const SurviveParts *sp, int x, int y, int z);

/* Draw the words on the signs near the camera (as survive_draw()). */
void survive_sign_draw(const SurviveParts *sp, const Mat4 *mvp);

/* Free the words' vertices. */
void survive_sign_exit(void);

#endif
