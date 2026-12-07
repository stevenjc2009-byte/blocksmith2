#ifndef CREATURE_MESH_H
#define CREATURE_MESH_H

#include <stdbool.h>

#include "block.h"
#include "camera.h"
#include "creature.h"
#include "mesh.h"

/* What an animal or monster looks like (row 6-01, 6-02): boxes, each face a whole tile of
 * its own (blocktex_animals.c), shaded by the way it faces in the animal's
 * own frame as a block's faces are, all with its cell's torch light.
 *
 * A pig, front along +x before it is turned by its yaw, its feet's middle
 * at the origin: a body, a head in front with the face tile on its front,
 * a snout on that, and four legs. CREATURE_PIG_PARTS boxes.
 *
 * A cow (row 6-01f): a bigger body high on four long legs, a head in
 * front with its face, two horns on the head. CREATURE_COW_PARTS boxes.
 *
 * A sheep (row 6-01g): a thick woolly body on four thin legs, a head in
 * front with its face. CREATURE_SHEEP_PARTS boxes.
 *
 * A chicken (row 6-01h): a small body with a wing on each side, a head
 * with its face, a beak and a wattle in front, two thin legs.
 * CREATURE_CHICKEN_PARTS boxes.
 *
 * A ghoul (row 6-02): two legs in a torn tunic, a body, a head with its
 * face, two arms held out in front. CREATURE_GHOUL_PARTS boxes.
 *
 * A crawler (row 6-02): a low shell body, a head with its face, three
 * legs down each side. CREATURE_CRAWLER_PARTS boxes.
 *
 * A squid (sq-): a tall body with eight tentacles hanging under it in a
 * ring, every box clay's tile darkened to Minecraft's dark blue-grey by
 * its tint (creature_mesh.c, mesh_part_box_tint()). CREATURE_SQUID_PARTS boxes. */

/* One box of an animal (or a vehicle, vehicle_mesh.h), in blocks, front
 * along +x, its feet's middle at the origin: low and high corners, and the
 * tile on each face (FACE_*). */
typedef struct {
    float lo[3], hi[3];
    unsigned short tile[FACE_COUNT]; /* pets-: wide enough for page 2 */
} MeshPart;

/* Box p turned by (cs, sn) (the cosine and sine of the yaw that turns +x
 * to the way it faces) about its feet's middle put at (x, y, z), with torch
 * light t, red when hurt. Returns MESH_BLOCK_VERTS. */
int mesh_part_box(MeshVertex *out, const MeshPart *p, float x, float y, float z, float cs, float sn, float t,
                  bool hurt);

/* sq-: the same, its colour multiplied by tint (red, green, blue; NULL
 * leaves it as mesh_part_box()). */
int mesh_part_box_tint(MeshVertex *out, const MeshPart *p, float x, float y, float z, float cs, float sn,
                       float t, bool hurt, const float *tint);

#define CREATURE_PIG_PARTS 7
#define CREATURE_COW_PARTS 8
#define CREATURE_SHEEP_PARTS 6
#define CREATURE_CHICKEN_PARTS 8
#define CREATURE_GHOUL_PARTS 6
#define CREATURE_CRAWLER_PARTS 8
#define CREATURE_SQUID_PARTS 9 /* sq-: a body and eight tentacles */
#define CREATURE_WOLF_PARTS 9 /* pets-: body, head, two ears, four legs, a tail; a collar more when tamed */
#define CREATURE_CAT_PARTS 9
#define CREATURE_VILLAGER_PARTS 9 /* vil-: robe, sleeves, belt, hat brim and top, head, nose, hands */
#define CREATURE_HORSE_PARTS 7  /* WORLD-5: body, neck, head, four legs */
#define CREATURE_SADDLE_PARTS 3 /* its seat and two straps: a saddled horse is 10 */
#define CREATURE_RABBIT_PARTS 5 /* body, head, two ears, tail */
#define CREATURE_FISH_PARTS 3   /* body, tail fin, top fin */
#define CREATURE_PARTS_MAX 10 /* the most boxes any animal or monster has (pets-: a collared one; was 9) */
#define CREATURE_VERTS_MAX (CREATURE_PARTS_MAX * MESH_BLOCK_VERTS) /* the most one animal needs */

/* Only the CREATURE_DRAWN_MAX nearest to the camera are drawn, within
 * CREATURE_DRAW_RANGE blocks of it and not more than CREATURE_DRAW_BEHIND
 * blocks behind it. */
#define CREATURE_DRAWN_MAX 24
#define CREATURE_DRAW_RANGE 40.0f
#define CREATURE_DRAW_BEHIND 2.0f
#define CREATURES_VERTS_MAX (CREATURE_DRAWN_MAX * CREATURE_VERTS_MAX)

/* OPT-5 (12-02): the boxes a kind or pose is drawn with, each made into a
 * model once (creature_model.h). Up to the squid, the kind's own number. */
enum {
    CREATURE_MODEL_WOLF = CREATURE_WOLF, CREATURE_MODEL_WOLF_SIT, CREATURE_MODEL_CAT, CREATURE_MODEL_CAT_SIT,
    CREATURE_MODEL_COLLAR, /* a wolf's, a sitting one's, a cat's, a sitting one's */
    CREATURE_MODEL_ROBE = CREATURE_MODEL_COLLAR + 4, CREATURE_MODEL_DARK, CREATURE_MODEL_BARE, /* a villager's */
    CREATURE_MODEL_HORSE, CREATURE_MODEL_SADDLE, CREATURE_MODEL_RABBIT, CREATURE_MODEL_FISH, /* WORLD-5 */
    CREATURE_MODELS
};

/* A model's boxes, and how many. */
const MeshPart *creature_model_parts(int model, int *n);
const MeshPart *creature_model_parts_pet(int model, int *n);  /* creature_mesh_pet.c's */
const MeshPart *creature_model_parts_vill(int model, int *n); /* creature_mesh_vill.c's */
const MeshPart *creature_model_parts_wild(int model, int *n); /* creature_mesh_wild.c's (WORLD-5) */

/* One model of an animal and its colour (red, green, blue), hurt or not. */
typedef struct {
    int model;
    float tint[3];
} CreaturePiece;
#define CREATURE_PIECES_MAX 3 /* a villager's */

/* The models an animal is drawn with (pets-: a wolf's or cat's sitting if
 * it sits, with a collar if tamed; vil-: a villager's, its outfit in its
 * job's colour): how many, 0 for a kind with no look. */
int creature_pieces(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX]);
int creature_pieces_pet(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX]);
int creature_pieces_vill(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX]);
int creature_pieces_wild(const Creature *c, CreaturePiece out[CREATURE_PIECES_MAX]); /* WORLD-5: a horse (saddled: and its saddle), rabbit, fish */

/* One animal's boxes, turned by its yaw, at its place. Returns the number
 * of vertices written (its kind's boxes * MESH_BLOCK_VERTS),
 * 0 for a kind with no look. OPT-5: what the models are to look like, for
 * the tests; the game draws those. */
int creature_mesh(MeshVertex out[CREATURE_VERTS_MAX], const Creature *c);

/* The animals to draw (see above), nearest first: their numbers in cs.
 * Returns how many. */
int creatures_pick(const Creatures *cs, const Camera *cam, int pick[CREATURE_DRAWN_MAX]);

/* Their boxes (creature_mesh()). Returns the number of vertices written. */
int creatures_build(const Creatures *cs, const Camera *cam, MeshVertex out[CREATURES_VERTS_MAX]);

#endif
