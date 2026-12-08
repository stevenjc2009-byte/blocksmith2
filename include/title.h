#ifndef TITLE_H
#define TITLE_H

#include "world.h"
#include "worldlist.h"

/* Row 7-01: the title screen's top screen, behind the start screens
 * (start.h): a world of its own turning slowly under the game's name
 * (title_view.h). 3DS calls, so not in the PC tests. */

/* Start it in w (the game's world, whose chunks it uses until
 * title_end()): w is emptied and given TITLE_SEED. */
void title_begin(World *w);

/* One frame of the top screen: a little more of the world made (two
 * chunks or meshes a frame, nearest first), the world drawn as the camera
 * now stands, then the name over it. In place of gpu_frame_begin() and
 * gpu_frame_end(), before frame_end(). */
void title_top(void);

/* FEAT-6: title_top(), with the chosen world's picture (worldthumb.h)
 * over it while l, the world list of the worlds ids, is up; NULL: none. */
void title_top_list(const WorldList *l, const int *ids);

/* Done: its meshes are freed. The world still holds its chunks; the game
 * empties it with world_init() for the world chosen. */
void title_end(void);

#endif
