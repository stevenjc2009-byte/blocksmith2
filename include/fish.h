#ifndef FISH_H
#define FISH_H

#include <stdbool.h>
#include <stdint.h>

#include "camera.h"
#include "mesh.h"
#include "world.h"

/* sto-: fishing with a fishing rod (ITEM_FISHING_ROD, tool.h). L with the
 * rod casts the bobber from the eye the way the camera looks; it flies and
 * falls. Landing in water it floats on the surface and waits a random
 * FISH_WAIT_MIN .. FISH_WAIT_MAX seconds, then dips under: a bite, for
 * FISH_BITE_S seconds (survive_fish.c plays a splash). L during the bite
 * reels in a catch (fish_catch()); L at any other time reels in nothing.
 * Landing on anything else, the water going, or the player going more than
 * FISH_REACH blocks off leaves nothing to catch. Each reel-in wears the rod
 * one use in a survival world. Pure C, no 3DS calls, so the PC tests run
 * it. */

#define FISH_GRAVITY 20.0f   /* blocks a second, each second, as a drop falls */
#define FISH_SPEED 12.0f     /* the cast's speed */
#define FISH_WAIT_MIN 5.0f   /* seconds on the water before a bite */
#define FISH_WAIT_MAX 30.0f
#define FISH_BITE_S 1.0f     /* how long a bite lasts: L within it catches */
#define FISH_REACH 32.0f     /* blocks from the player before the line breaks */
#define FISH_SIZE 0.25f      /* the bobber's picture, each way */
#define FISH_DIP 0.18f       /* how far it sinks in a bite */
#define FISH_LINE_W 0.02f    /* the line's width */
/* MECH-16: the wait to a bite is multiplied by fish_bite_scale(): rain, and
 * an hour of sunrise or sunset (the time of day within FISH_EDGE of 0 or
 * 0.5, sky.h), bring it down; night (0.55 up to 0.95) lengthens it. */
#define FISH_SCALE_RAIN 0.6f
#define FISH_SCALE_EDGE 0.7f
#define FISH_SCALE_NIGHT 1.3f
#define FISH_EDGE 0.05f
#define FISH_VERTS_MAX (2 * MESH_FACE_VERTS) /* the bobber, then the line */

enum { FISH_NONE, FISH_FLYING, FISH_WAITING, FISH_BITE, FISH_LANDED };
enum { FISH_EV_NONE, FISH_EV_SPLASH, FISH_EV_BITE, FISH_EV_GONE };

typedef struct {
    int state;         /* FISH_* */
    float x, y, z;     /* the bobber's middle, on the water's top while waiting */
    float vx, vy, vz;  /* while flying */
    float wait;        /* seconds to the bite, or left of it */
    float scale;       /* MECH-16: waits to a bite are this times as long (1 from fish_init()) */
    uint32_t rng;
} Fish;

/* Nothing cast; seed starts its random numbers. */
void fish_init(Fish *f, uint32_t seed);

/* MECH-16: how much longer (or shorter) than usual a fish takes to bite, in
 * rain (`raining`) or not, at time of day t (sky.h). Set Fish.scale to it. */
float fish_bite_scale(bool raining, float t);

/* Cast from the eye (ex, ey, ez) along the unit vector fwd. */
void fish_cast(Fish *f, float ex, float ey, float ez, const float fwd[3]);

/* Is the bobber out (cast and not reeled in)? */
bool fish_out(const Fish *f);

/* fxi-: should L reel in before anything else it would do (open a door,
 * a chest...): the bobber out and `held` the fishing rod? */
bool fish_reels_first(const Fish *f, int held);

/* dt seconds on, the player at (px, py, pz): FISH_EV_SPLASH as the bobber
 * lands in water, FISH_EV_BITE as a fish bites, FISH_EV_GONE when the cast
 * ends by itself (too far, or out of the world), else FISH_EV_NONE. */
int fish_step(Fish *f, const World *w, float px, float py, float pz, float dt);

/* Reel in: the catch (an id, *count of it) during a bite, else BLOCK_AIR
 * (0) and *count 0. Either way nothing is cast after. */
int fish_reel(Fish *f, int *count);

/* What a roll of 0 .. 99 catches: raw fish for 0 .. 84; junk (a stick,
 * string) for 85 .. 94; treasure, an enchanted stone tool (enchant.h), for
 * 95 .. 99, which one by pick. *count is its uses for a tool, else 1. */
int fish_catch(int roll, uint32_t pick, int *count);

/* The bobber's picture facing the camera, sunk while biting, and the line
 * from the rod's tip (tx, ty, tz) to it; t the torch light (light.h).
 * Returns the vertices written: 0 with nothing cast. */
int fish_build(const Fish *f, const Camera *cam, float tx, float ty, float tz, float t,
               MeshVertex out[FISH_VERTS_MAX]);

#endif
