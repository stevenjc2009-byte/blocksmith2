#ifndef FIGURE_H
#define FIGURE_H

#include <stdbool.h>

#include "itemmodel.h"
#include "mesh.h"
#include "skin.h"

/* Row 7-08: the player as others would see them, drawn in the third
 * person views (camview.h). Six boxes in the proportions of the classic
 * block games, 32 "pixels" of FIGURE_PX blocks tall (1.8 blocks, the
 * body's own height, player.h): a head 8 across, a body 8 by 12 by 4, two
 * arms and two legs 4 by 12 by 4. Each face takes its part of the skin
 * tiles (skin_face_uv()), shaded by the way it faces in the figure's own
 * frame as a creature's are, with the light at the eye.
 *
 * The figure faces the way the camera does (yaw); its head tips with the
 * look up and down (pitch); its arms and legs swing as it walks
 * (FigureWalk), the right arm and left leg together; the right arm also
 * swings when a block is hit or placed (hit, the held block's swing).
 * Sneaking leans the top half forward from the hips; riding a boat or a
 * cart sits it down, legs out in front and arms a little forward.
 *
 * Built into a buffer made once each frame from these few numbers: no
 * allocation. Pure C, no 3DS calls, so the PC tests run it. */

#define FIGURE_PARTS SKIN_PARTS
#define FIGURE_VERTS (FIGURE_PARTS * MESH_BLOCK_VERTS)
#define FIGURE_PX (1.8f / 32.0f) /* one skin pixel, in blocks */
#define FIGURE_SWING_MAX 0.9f    /* radians a limb swings at full walk */
#define FIGURE_STRIDE 2.5f       /* blocks walked for one whole swing back and forth */
#define FIGURE_WALK_FULL 3.0f    /* blocks a second for a full swing */
#define FIGURE_EASE 8.0f         /* how fast the swing grows and dies away */
#define FIGURE_HIT 1.3f          /* radians the right arm rises at a hit's height */
#define FIGURE_LEAN 0.5f         /* radians forward when sneaking */
#define FIGURE_SIT_ARMS 0.6f     /* radians the arms go forward when sitting */
#define FIGURE_HELD_PX 5.0f      /* the held block's size, in skin pixels */
#define FIGURE_ITEM_PX 9.0f      /* a flat item's size (itemmodel.h), in skin pixels */
#define FIGURE_ITEM_FWD 2.0f     /* and how far in front of the held block's place its middle is */
#define FIGURE_TOOL_PX 13.0f     /* a tool's length (itemmodel.h), in skin pixels */
#define FIGURE_TOOL_GRIP 0.38f   /* its handle end's distance in from the tile's corner (tile units) */

typedef struct {
    float x, y, z;  /* the feet's middle (the player's feet) */
    float yaw;      /* the way it faces, as a camera's (camera.h) */
    float pitch;    /* the head tipped up (more) or down */
    float head;     /* row 9-16: the head turned right of the body, radians (another player's look) */
    float swing;    /* radians: the right leg forward, the left back */
    float hit;      /* the right arm's hit swing, 0..1 (held_dip()) */
    bool lean;      /* sneaking: the top half leans forward */
    bool sit;       /* riding: sat down */
    float t;        /* torch light at the eye, 0..1 (MeshVertex.t) */
    int skin;       /* whose look: 0 the player's own tiles, n the n-th other player's (skin_first_tile()) */
} FigurePose;

/* How the walk swing goes: where in the swing, and how much. */
typedef struct {
    float phase; /* radians */
    float amp;   /* 0..1 */
} FigureWalk;

void figure_walk_init(FigureWalk *w);

/* The feet moved `moved` blocks across in dt seconds; riding stops the
 * swing (the vehicle moves, not the legs). Longer than a block in one
 * frame counts as a block: a respawn does not spin the legs. */
void figure_walk(FigureWalk *w, float moved, float dt, bool riding);

/* The swing angle for FigurePose.swing. */
float figure_swing(const FigureWalk *w);

/* The six boxes at pose: FIGURE_VERTS vertices, every face wound
 * counter-clockwise seen from outside. Returns FIGURE_VERTS. */
int figure_build(MeshVertex out[FIGURE_VERTS], const FigurePose *pose);

/* The held block (held_build(): n vertices of a unit block round the
 * origin, n at most MESH_ITEM_VERTS) shrunk into the right hand at pose,
 * swinging with the arm. Returns n. */
int figure_held(MeshVertex *out, const MeshVertex *block, int n, const FigurePose *pose);

/* Row 9-05: the same for a flat item's model (held_build() of an item,
 * n at most ITEMMODEL_MAX_VERTS): FIGURE_ITEM_PX across, its plane
 * turned to run forward and up from the fist, so a tool's tip points out
 * in front. Swings with the arm. Returns n. */
int figure_held_item(MeshVertex *out, const MeshVertex *model, int n, const FigurePose *pose);

/* hold-: a tool (the same model) gripped by its handle end, which is in the
 * fist, the head up and out in front, FIGURE_TOOL_PX long. Swings with the arm. */
int figure_held_tool(MeshVertex *out, const MeshVertex *model, int n, const FigurePose *pose);

#endif
