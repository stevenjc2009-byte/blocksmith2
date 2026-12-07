#ifndef SURVIVE_H
#define SURVIVE_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "camera.h"
#include "chest.h"
#include "craft.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "mat4.h"
#include "maptab.h"
#include "player.h"
#include "survival.h"
#include "world.h"

/* The game's hands and health each frame (roadmap row 5-04), moved out of
 * main.c (400-line rule): R breaks (an apple may drop, use.h), L eats the
 * food in the chosen slot or else places its block, falls hurt and food
 * runs down (survival.h), and RESPAWN stands the player at the world's
 * spawn again. 3DS only (it calls hand.c and meshes.c); the rules it
 * follows are in survival.c, item.c and use.c, which the PC tests run.
 *
 * Row 5-05: in a survival world R is held on a block for its mining time
 * (mine.h) while cracks spread over it, the block drops what it drops
 * (dropped.h), walking into a drop picks it up, placing uses one from the
 * stack, and dying under the NORMAL rule drops everything. A creative
 * world still breaks a block at once on each press of R, with no drops.
 *
 * Row 5-10: L on a bed, in either mode, makes it the player's bed and at
 * night sleeps till sunrise (bed.h); RESPAWN then stands them beside it. */

typedef struct {
    World *world;
    Camera *cam;
    Player *player;
    Hotbar *hotbar;
    Bag *bag;
    const GameRules *rules;
    Survival *survival;
    Craft *craft; /* the crafting grid (row 5-06) */
    Chest *chest; /* the chest open (row 5-09); its Boxes are the world's */
    float *daytime; /* the time of day (sky.h): a bed sleeps the night away (row 5-10) */
} SurviveParts;

/* R and L over dt seconds, the player alive: down as pressed this frame
 * (hidKeysDown()), held as held down (hidKeysHeld(), less keys left over
 * from the start screens). ZL and ZR choose the hotbar slot either side
 * first (row 7-13, hotbar_keys()). False only if a rebuild ran out of
 * memory. */
bool survive_hands(const SurviveParts *sp, uint32_t down, uint32_t held, float dt);

/* Health and food over dt seconds, the player having moved; the drops
 * move and, the player alive in a survival world, are picked up. */
void survive_step(const SurviveParts *sp, float dt);

/* RESPAWN: the items gone or kept by the death rule (the crafting grid's
 * with them, use_grid_death()), the chunks round the player's bed (row
 * 5-10, bed_spawn()) or else the world's spawn made (view: the view
 * distance), the player stood there with health and food full. False
 * only if out of memory for a mesh. */
bool survive_respawn(const SurviveParts *sp, int view);

/* bugs-1: survive_respawn() in two halves: what the death rule spills (the
 * open chest and grid closed, the drops put where the player stands, in the
 * world they are in), then the rest (the bed or spawn, the bag emptied). */
void survive_spill(const SurviveParts *sp);
bool survive_respawn_spilled(const SurviveParts *sp, int view);

/* Draw the drops and the cracks on the block being dug, in the world (mvp,
 * with the world's fog): after meshes_draw(), before meshes_draw_water(). */
void survive_draw(const SurviveParts *sp, const Mat4 *mvp);

/* Free the drops' and cracks' vertex memory. */
void survive_exit(void);
/* CODE-1: survive_draw.c's part of survive_exit(): the vertex memory. */
void survive_draw_exit(void);

/* Row 9-11: make the edits queued by touches on the map (maptouch.h): the
 * placed block's rebuild, the broken block's bits, drops and sound. A
 * dead player's are dropped. False only if a rebuild ran out of memory. */
bool survive_map_edits(const SurviveParts *sp, MapTab *m);

/* The drops lying in the world (row 9-11: the map's breaks add to them). */
Dropped *survive_drops(void);

/* The world's animals (row 6-01), for loading and saving them
 * (savebg.h): read into before play starts, packed at each save. */
Creatures *survive_animals(void);

/* Row 9-15: on a server (hit: tells it R hit animal i), or not (NULL).
 * On one the furnaces, drops, animals and monsters are the server's
 * (game_net.c copies them in): none of them step here, nothing is picked
 * up here, R on an animal goes to hit, and pets are not tamed here. */
void survive_net(void (*hit)(int animal), bool (*use)(const SurviveParts *sp, int animal));

#endif
