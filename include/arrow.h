#ifndef ARROW_H
#define ARROW_H

#include <stdbool.h>

#include "bag.h"
#include "camera.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "mesh.h"
#include "world.h"

/* PLAY-2: the bow and arrows. With the bow (ITEM_BOW) in the hand, L fires
 * an arrow from the eye along the crosshair (the way the camera looks: no
 * tilting, no aiming by the console's motion), at most one every
 * ARROW_COOLDOWN seconds. A survival world takes one ITEM_ARROW from the
 * hotbar or the bag and fires nothing without one; a creative world needs
 * none. The arrow flies at ARROW_SPEED, falls at ARROW_GRAVITY, and is
 * gone on the first block that stops it, on the first animal or monster
 * whose body it meets (which takes ARROW_HALF half points: 6 points, a pig
 * dies to two) or after ARROW_LIFE seconds. A kill drops as a hit's does
 * (use_shot()). Alone in a game: online the server owns the animals, and
 * there is no message to ask it to shoot, so the bow does nothing there.
 * Pure C, no 3DS calls, so the PC tests run it. */

#define ARROW_MAX 8
#define ARROW_SPEED 36.0f    /* blocks a second */
#define ARROW_GRAVITY 8.0f   /* blocks a second, each second */
#define ARROW_LIFE 6.0f      /* seconds in the air at most */
#define ARROW_COOLDOWN 0.5f  /* seconds between two shots */
#define ARROW_HALF 12        /* the damage, in half points */
#define ARROW_STEP 0.2f      /* blocks between two looks for a block in the way */
#define ARROW_SIZE 0.45f     /* the picture, each way, in flight */
/* Shot along the crosshair, an arrow is seen end on: nothing to see. So for
 * its first ARROW_HAND_S seconds it is drawn coming from the hand, the tail
 * ARROW_HAND_RIGHT and ARROW_HAND_DOWN blocks off its way and the tip less,
 * both closing in. The picture only: it flies and hits along the crosshair. */
#define ARROW_HAND_S 0.35f
#define ARROW_HAND_RIGHT 0.45f
#define ARROW_HAND_DOWN 0.3f
#define ARROW_HAND_TIP 0.35f /* the tip's share of the tail's */
#define ARROW_VERTS_MAX (ARROW_MAX * MESH_FACE_VERTS)

typedef struct {
    bool live;
    float x, y, z;
    float vx, vy, vz;
    float age;
    bool snow; /* WORLD-3: a snowball (snow.h): knocks back, harms nothing */
} Arrow;

typedef struct {
    Arrow a[ARROW_MAX];
    float cool; /* seconds till the next shot */
} Arrows;

/* None in the air, ready to shoot. */
void arrows_init(Arrows *a);

/* How many are in the air. */
int arrows_live(const Arrows *a);

/* Fire one from the eye (ex, ey, ez) the way fwd (a unit vector) points:
 * false, and nothing fired, while cooling down or with ARROW_MAX in the air. */
bool arrow_fire(Arrows *a, float ex, float ey, float ez, const float fwd[3]);

/* WORLD-3: a snowball thrown as arrow_fire() fires (the same cooldown),
 * at SNOWBALL_SPEED (snow.h): what it meets is knocked back, not harmed. */
bool arrow_throw(Arrows *a, float ex, float ey, float ez, const float fwd[3]);

/* How many arrows the hotbar and the bag hold; take one from them (the
 * hotbar's first), false if there is none. */
int arrow_have(const Hotbar *hb, const Bag *bag);
bool arrow_take(Hotbar *hb, Bag *bag);

/* dt seconds on: each arrow flies, and ends in a block, an animal or
 * monster of cs (a hit's damage, drops and counts as use_shot()'s, the
 * experience of a kill in a survival world added to *xp if it is not NULL),
 * the void or its time. Returns how many creatures were hit. cs and d may
 * be NULL: nothing is hit then. */
int arrows_step(Arrows *a, const World *w, Creatures *cs, Dropped *d, const GameRules *r, float dt, int *xp);

/* The arrows' pictures facing the camera, each along its way, t the torch
 * light (light.h). Returns the vertices written (a quad of 6 each). */
int arrows_build(const Arrows *a, const Camera *cam, float t, MeshVertex out[ARROW_VERTS_MAX]);

#endif
