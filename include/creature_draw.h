#ifndef CREATURE_DRAW_H
#define CREATURE_DRAW_H

#include "camera.h"
#include "creature.h"
#include "mat4.h"

/* OPT-5 (12-02): draws the animals and monsters (creature_model.h). 3DS
 * only. Their models are made in linear memory on first use; with no
 * memory nothing is drawn. */
void creature_draw(const Creatures *cs, const Camera *cam, const Mat4 *mvp);

void creature_draw_exit(void);

#endif
