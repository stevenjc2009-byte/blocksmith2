#ifndef SNOW_H
#define SNOW_H

#include <stdbool.h>

#include "arrow.h"
#include "chunk.h"
#include "hotbar.h"
#include "player.h"
#include "terrain.h"
#include "world.h"

/* WORLD-3: snow layers and snowballs. Pure C, so the PC tests run it.
 *
 * A snow layer (BLOCK_SNOW_LAYER, the last block id) is a shaped block
 * (shape.h, SHAPE_LAYER) of snow's looks, sound, break time and tool. Its
 * cell's state is how many layers less one: state s is drawn (s + 1) * 2
 * sixteenths tall, and the body meets s * 2 of them, so one layer is
 * walked through as Minecraft's is. A layer put on a layer, or into a cell
 * holding one, adds one; the SNOW_LAYERS_MAX'th makes a whole BLOCK_SNOW.
 * Broken, a cell drops a snowball (ITEM_SNOWBALL) for each of its layers.
 * It needs a whole top under it (place_needs_top()) and goes with it.
 *
 * New land: one layer (state 0, so no state is kept) on every snowy grass
 * top under the open sky, after every other step of world_gen_chunk().
 *
 * A snowball stacks to SNOWBALL_STACK. Held, L throws it (alone in a game,
 * as the bow): it flies as an arrow does (arrow.h) and knocks back the
 * animal or monster it meets, with no harm. Four make a snow block; three
 * snow blocks in a row make six layers. */

#define SNOW_LAYERS_MAX 8    /* layers in a whole block */
#define SNOW_LAYER_TOP 6     /* the highest state: 7 layers */
#define SNOWBALL_STACK 16    /* as Minecraft's */
#define SNOWBALL_SPEED 24.0f /* blocks a second */
#define SNOW_LAYERS_MADE 6   /* from three snow blocks */

/* The layers (1 .. SNOW_LAYERS_MAX - 1) of a layer cell of state; 0 for
 * any other block. */
int snow_layers(int block, int state);

/* Add a layer to the layer cell (x, y, z): one more, or a whole snow block
 * from the top one. False, and nothing changes, if it holds no layer, if
 * the player is in the cell, or if its chunk has no room for the state. */
bool snow_layer_add(World *w, const Player *p, int x, int y, int z);

/* The sides (bit 1 << FACE_*) of the layer cell of state that a layer
 * beside it at least as tall hides, nb_block[f] and nb_state[f] the
 * block and state beside it on side f: drawn only where it shows. */
int snow_layer_hide(int state, const int nb_block[6], const int nb_state[6]);

/* New land: a layer on each snowy grass top of chunk c under the open sky. */
void snow_layers_apply(Chunk *c, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

/* Throw the snowball held in hb's chosen slot from the eye (ex, ey, ez)
 * the way fwd points (arrow_throw()): one taken from the slot in a survival
 * world. False, and nothing thrown or taken, if no snowball is held or none
 * can fly yet. */
bool snowball_throw(Arrows *a, Hotbar *hb, bool survival, float ex, float ey, float ez, const float fwd[3]);

#endif
