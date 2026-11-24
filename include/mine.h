#ifndef MINE_H
#define MINE_H

#include <stdbool.h>

#include "mesh.h"

/* Mining takes time (roadmap row 5-05, kickoff P-4): in a survival world a
 * block breaks only after R has been held on it for its mining time, while
 * cracks spread over it. Pure C, no 3DS calls, so the PC tests run it;
 * survive.c (3DS) feeds it R and the block under the crosshair each frame.
 * A creative world still breaks a block at once on each press of R.
 *
 * Times are Minecraft's hardness times one and a half seconds by hand;
 * a tool (row 5-08, tool.h) digs its blocks tool_speed() times faster, and
 * a block that needs a pickaxe takes ten thirds as long without one (stone
 * 7.5 seconds by hand), as in Minecraft. Letting go of R, looking away
 * from the block, the block changing or another tool in the hand starts
 * it again from nothing. After a block breaks, MINE_GAP seconds pass before the next one
 * starts, as in Minecraft. */

#define MINE_GAP 0.25f /* seconds after a break before the next block starts */
#define MINE_STAGES 4  /* crack pictures, TILE_CRACK_0 .. TILE_CRACK_0 + 3 */
#define MINE_CRACK_GROW 0.002f /* the cracks' cube sticks out this far each side */

typedef struct {
    bool active; /* digging (x, y, z) now */
    int x, y, z;
    int block;   /* what was there when digging it began */
    int tool;    /* what the hand held then (tool.h; anything else digs as a hand) */
    float done;  /* seconds dug */
    float gap;   /* seconds left before a new block can start */
} Mine;

/* Seconds to break block by a hand that may (tool_harvests()): 0 breaks at
 * once (a torch, a plant); -1 for one that cannot be broken (air, water of
 * any kind). */
float mine_time(int block);

/* Seconds to break block with tool in the hand (row 5-08; any id, a block
 * or nothing digging as a hand): mine_time() divided by tool_speed() when
 * tool is the kind block wants (tool_wants()); ten thirds of it when block
 * needs a pickaxe (tool_needed()) and tool is none; else mine_time(). 0
 * and -1 as mine_time(). */
float mine_time_with(int block, int tool);

/* Not digging, no gap. */
void mine_init(Mine *m);

/* One frame of dt seconds. held: R held down. hit: a block is under the
 * crosshair in reach, at (x, y, z), being block. tool: what the chosen
 * hotbar slot holds (row 5-08). True when that block's time with that tool
 * is up: break it now (digging stops and the gap starts). */
bool mine_step(Mine *m, bool held, bool hit, int x, int y, int z, int block, int tool,
               float dt);

/* The crack picture to show, 0 .. MINE_STAGES - 1, or -1 for none (not
 * digging, waiting out the gap, or a block that breaks at once). */
int mine_stage(const Mine *m);

/* The cracks on the block being dug: a cube MINE_CRACK_GROW bigger each
 * side than the block, every face showing crack picture mine_stage(), with
 * torch light t. MESH_BLOCK_VERTS vertices; 0 when there are no cracks. */
int mine_crack_build(const Mine *m, float t, MeshVertex out[MESH_BLOCK_VERTS]);

#endif
