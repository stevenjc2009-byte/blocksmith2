#ifndef SIGN_MESH_H
#define SIGN_MESH_H

#include "mesh.h"
#include "sign.h"
#include "world.h"

/* The words on the signs, drawn on their boards in the world (roadmap row
 * 7-10). Pure C, so the PC tests run it; survive_sign.c draws what it
 * builds.
 *
 * Each letter is a small square of its own, a little out from the board so
 * it is never lost in it, showing the letter's picture from the block
 * picture (blocktex_glyph_uv()): ink where the letter is (drawn black), clear round it
 * (the alpha test drops that), so the board shows between the strokes. A
 * font pixel is 1/SIGN_MESH_PIXELS of a block: a full line of SIGN_LINE_MAX
 * letters is a little narrower than the board. Each line is centred, the
 * SIGN_LINES lines together in the middle of the board, top to bottom. Its
 * squares face the way the board does, so from behind (back faces are
 * culled) nothing shows. */

#define SIGN_MESH_PIXELS 80
#define SIGN_MESH_LIFT (1.0f / 128.0f) /* how far out from the board */
#define SIGN_MESH_LINE 9               /* font pixels from one line's top to the next's */
#define SIGN_MESH_ONE (SIGN_LINES * SIGN_LINE_MAX * MESH_FACE_VERTS) /* one sign at most */
/* Only the nearest signs this far away are drawn, and no more than
 * SIGN_MESH_SIGNS of them: the letters are too small to read past that. */
#define SIGN_MESH_REACH 16
#define SIGN_MESH_SIGNS 12
#define SIGN_MESH_VERTS (SIGN_MESH_SIGNS * SIGN_MESH_ONE)

/* s's letters on the side `face` (FACE_*, a side) of the block at s's
 * place into out (SIGN_MESH_ONE at most): six vertices a letter, none for
 * a space. Returns how many vertices. */
int sign_mesh_letters(const Sign *s, int face, MeshVertex *out);

/* The letters of the signs within SIGN_MESH_REACH blocks of (px, py, pz)
 * (the nearest SIGN_MESH_SIGNS of them) into out (SIGN_MESH_VERTS at
 * most), each on the board of the sign block w has at its place; words
 * where w has no sign (not loaded, or gone) are left out. Returns how many
 * vertices. */
int sign_mesh_build(Signs *ss, const World *w, float px, float py, float pz, MeshVertex *out);

#endif
