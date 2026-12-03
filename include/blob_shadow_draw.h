#ifndef BLOB_SHADOW_DRAW_H
#define BLOB_SHADOW_DRAW_H

#include "blob_shadow.h"
#include "camera.h"
#include "mat4.h"
#include "player.h"

/* LIGHT-12: draws blob_shadow.h's squares with the see-through draw: one
 * draw of at most BLOB_SHADOWS_MAX * 6 = 72 vertices for the animals, one
 * of 6 for the player. Between gpu_frame_begin() and gpu_frame_end(),
 * after the solid draws; they leave see-through off. 3DS calls, so not in
 * the PC tests. */
void blob_shadows_draw(const Creatures *cs, const World *w, const Camera *cam, const Mat4 *mvp);
void blob_shadow_player_draw(const World *w, const Player *p, const Mat4 *mvp);

void blob_shadow_draw_exit(void);

#endif
