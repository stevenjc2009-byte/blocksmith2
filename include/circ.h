#ifndef CIRC_H
#define CIRC_H

#include <stdbool.h>
#include <stdint.h>

#include "block.h"
#include "blocktex.h" /* circ-: its tiles (blocktex_spare.h) */
#include "shape.h"

/* circ- group (row 9-20): circuits. Red ore (deep in the caves, ores.c)
 * drops red dust; dust carries power from a source, 15 at the source and
 * one less a block, so dust CIRC_POWER_MAX + 1 blocks on has none. The
 * sources: a lever (on or off), a button (on for CIRC_BUTTON_TICKS), a lit
 * red torch, and a repeater's front. A red torch is lit unless the block
 * it stands on is powered. A repeater takes power only at its back and
 * gives it, full, at its front, CIRC_DELAY ticks later (1 to 4, set by
 * tapping it). A lamp lights while powered; a wooden door opens.
 *
 * The parts (dust, torch, lever, button, repeater) stand on a solid block,
 * are small and not solid, and are drawn as boxes (SHAPE_CIRC, shape.h).
 * The lamp and the ore are whole blocks. This file is the group's looks
 * and table (circ.c); circuit.h runs the power. Pure C, PC-tested. */

/* Each cell's state (chunk_state.h), by block:
 * - dust: its power, 0 .. CIRC_POWER_MAX;
 * - lever, repeater: SHAPE_TURN, its front toward the player who put it
 *   down (shape_front()); a repeater takes power from its front and gives
 *   it out of its back, away from the player, as Minecraft's;
 * - lever: CIRC_ON on; button: CIRC_ON pressed; red torch: CIRC_ON out;
 * - repeater: CIRC_ON giving power, its delay less one in CIRC_DELAY;
 * - a door's lower half: CIRC_DOOR_POWERED while power holds it open. */
#define CIRC_POWER_MAX 15
#define CIRC_ON 16
#define CIRC_DELAY 12
#define CIRC_DELAY_SHIFT 2
#define CIRC_DOOR_POWERED 1
#define CIRC_TICK 0.1f        /* seconds a circuit tick lasts (Minecraft's) */
#define CIRC_BUTTON_TICKS 10  /* a button stays pressed 1 s */
#define CIRC_TORCH_TICKS 1    /* a red torch turns after a tick */

/* The repeater's delay in ticks, 1 .. 4, from its state. */
static inline int circ_delay(int state)
{
    return ((state & CIRC_DELAY) >> CIRC_DELAY_SHIFT) + 1;
}

/* For a block of the group only (block_is_circ()): the TILE_* of a face (-1
 * for a face out of range); the seconds to break it by hand; the TOOL_*
 * that breaks it quicker; whether it drops only to that tool; its sound
 * (SFX_STONE ..); its map colour. */
int circ_face_tile(int block, int face);
float circ_mine_time(int block);
int circ_tool(int block);
bool circ_tool_needed(int block);
int circ_sfx(int block);
void circ_map_rgb(int block, int rgb[3]);

/* How many red dust red ore drops: 4 or 5, as Minecraft's, the same for a
 * cell every time. */
int circ_ore_drops(uint32_t seed, int x, int y, int z);

/* The boxes a part is drawn as (shape_parts()), with its state and links
 * (circ_links()); out holds SHAPE_BOXES_MAX. Its held or dropped look with
 * item true (at most SHAPE_ITEM_BOXES). */
int circ_boxes(int block, int state, int links, bool item, ShapeBox *out);

/* The sides (1 << FACE_*) red dust runs to: those with a circuit part
 * beside it (nb[FACE_*], the blocks round it). 0 for anything not dust. */
int circ_links(int block, const int nb[6]);

/* The sides (1 << FACE_*) dust with links (circ_links()) runs out of and
 * gives power through: all four with none, both ends of a straight line,
 * else its links. */
int circ_dust_dirs(int links);

/* What a part's faces' shade is multiplied by (dust darker the less power
 * it has, a torch dark when out, a repeater brighter while on); 1 for
 * anything else. */
float circ_tint(int block, int state);

/* The state a part takes when put down by a player looking yaw radians
 * round: a lever or a repeater turned to face them (SHAPE_TURN). */
int circ_place_state(int block, int turn);

/* Is texel (x, y) of a part's hotbar picture inside its outline? */
bool circ_icon_texel(int block, int x, int y);

#endif
