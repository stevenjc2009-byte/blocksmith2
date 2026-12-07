#ifndef CREATURE_MODEL_H
#define CREATURE_MODEL_H

#include "camera.h"
#include "creature.h"
#include "creature_mesh.h"
#include "gpu_shade.h"
#include "mesh_pack.h"

/* OPT-5 (12-02): the animals and monsters as models made once, packed
 * (mesh_pack.h), and drawn where each one stands: the turn, the place, the
 * torch light and the tint (hurt, squid, collar, outfit) are the draw's
 * own numbers (gpu_shade.h), so no vertex is made anew in a frame. */

/* A packed place is in hundredths of a block, which every box's corner is
 * a whole number of (tests/test_creature_model.c). */
#define CREATURE_MODEL_POS 100.0f
#define CREATURE_MODEL_BOXES (CREATURE_PIG_PARTS + CREATURE_COW_PARTS + CREATURE_SHEEP_PARTS + \
                              CREATURE_CHICKEN_PARTS + CREATURE_GHOUL_PARTS + CREATURE_CRAWLER_PARTS + \
                              CREATURE_SQUID_PARTS + 2 * CREATURE_WOLF_PARTS + 2 * CREATURE_CAT_PARTS + \
                              4 + CREATURE_VILLAGER_PARTS + /* 4: the collars */ \
                              CREATURE_HORSE_PARTS + CREATURE_SADDLE_PARTS + CREATURE_RABBIT_PARTS + CREATURE_FISH_PARTS)
#define CREATURE_MODEL_VERTS (CREATURE_MODEL_BOXES * FACE_COUNT * MESH_QUAD_VERTS)

/* One draw: faces faces from face first of the models, placed, lit and
 * tinted by at. */
typedef struct {
    int first, faces;
    ShadeTurned at;
} CreatureDraw;

#define CREATURE_DRAWS_MAX (CREATURE_DRAWN_MAX * CREATURE_PIECES_MAX)

/* Every model, one after the other. Call it before the two below. */
void creature_models_build(PackedVertex out[CREATURE_MODEL_VERTS]);

/* One animal's draws; returns how many, 0 for a kind with no look. */
int creature_draws(const Creature *c, CreatureDraw out[CREATURE_PIECES_MAX]);

/* The draws of the animals creatures_pick() picks, nearest first. Returns
 * how many. */
int creatures_draw_list(const Creatures *cs, const Camera *cam, CreatureDraw out[CREATURE_DRAWS_MAX]);

#endif
