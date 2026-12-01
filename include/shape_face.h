#ifndef SHAPE_FACE_H
#define SHAPE_FACE_H

#include <stdbool.h>

/* fxs-: does shaped block (shape.h) block in state fill the whole of its
 * cell's face f (FACE_*), so nothing behind it shows: a slab's bottom or
 * top, a stair's back, a shut trapdoor's floor? Fences, gates and panes
 * never do, nor does anything not shaped. Water (water_mesh.c) draws its
 * face against a shaped block only where this says no. Pure C. */
bool shape_face_full(int block, int state, int f);

/* fxs-: how high (0 to 1 up its cell) something standing on the middle of
 * block in state rests: the top of its drawn boxes (shape_parts()) over
 * the cell's middle (a bottom slab 0.5, a shut lower trapdoor 3/16); 1
 * where none is, or for anything not shaped. */
float shape_rest_top(int block, int state);

#endif
