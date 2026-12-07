#ifndef USE_H
#define USE_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "break.h"
#include "box.h"
#include "chest.h"
#include "craft.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "survival.h"
#include "world.h"

/* What the hand does with items in a survival world (roadmap rows 5-04 and
 * 5-05), and what dying and respawning take: the rules survive.c (3DS)
 * follows round R, L and RESPAWN. Pure C, no 3DS calls, so the PC tests
 * run it. A creative world never runs out of a block and gets no drops. */

/* R broke block (x, y, z) of the world with this seed (BLOCK_AIR: nothing
 * broke), and with it `above`, a torch or plant that stood on it
 * (BLOCK_AIR: none), with tool in the hand (row 5-08: the chosen slot's
 * id). In a survival world it drops what item_drop_of() says (silk_drop_of(),
 * silk.h, for a tool with Silk Touch) from the
 * middle of the block, if tool may take it (tool_harvests(): stone and
 * the like need a pickaxe), oak and dark oak leaves sometimes an apple
 * too (item_apple_drops()), and `above` drops what it drops from the cell
 * over it: drops to be picked up (dropped.h). Returns how many drops it
 * made; 0 in a creative world. In either mode a block broken counts in
 * the world's stats (row 7-06, stats.h). */
int use_broke(Dropped *d, const GameRules *r, uint32_t seed, int x, int y, int z, int block,
              int above, int tool);

/* fxs-: use_broke() for a cell whose state (chunk_state.h) was `state`:
 * a base block two slabs made (SHAPE_DOUBLE, shape.h) drops two of its
 * slabs, if tool takes the base block, not what the base block drops (a
 * double stone slab: two stone slabs, not cobblestone). */
int use_broke_cell(Dropped *d, const GameRules *r, uint32_t seed, int x, int y, int z, int block,
                   int state, int above, int tool);

/* Everything R's break does after the world changed (survive.c's dig(),
 * and the map's touch build, row 9-11): the drops (use_broke_cell()), the
 * experience, the ladders, the cane, a chest's or furnace's contents, a
 * sign's words and the tool's wear, in that order, for what break_cell()
 * filled into *br, with tool in the hand. Returns use_broke_cell()'s count. */
int use_mined(Dropped *d, World *w, const GameRules *r, Survival *s, Hotbar *hb, const HandBroke *br,
              int tool);

/* fxi-: R broke block with id in the hand: in a survival world an ore
 * whose drop that tool gets (tool_harvests()) gives its experience
 * (xp_for_block()) to s, unless the tool has Silk Touch (silk.h). Returns
 * the points given. */
int use_broke_xp(Survival *s, const GameRules *r, int block, int tool);

/* The ladders hung on the sides of the block R broke at (x, y, z) fell
 * with it (row 5-10: hung, world_hung()'s bits): in a survival world each
 * drops a ladder from its own cell, whatever is in the hand. Returns how
 * many drops it made; 0 in a creative world. */
int use_hung(Dropped *d, const GameRules *r, int x, int y, int z, int hung);

/* R broke block with the chosen slot's id in the hand (row 5-08): in a
 * survival world a tool there loses one use if block takes time to break
 * (mine_time() over 0), a sword TOOL_SWORD_BLOCK_WEAR (swd-), and the last
 * use breaks it (the slot empties).
 * Nothing in a creative world, or for anything that is not a tool. */
void use_wore(Hotbar *hb, const GameRules *r, int block);

/* L on block at (x, y, z) (BLOCK_AIR: L looked at nothing), before
 * anything else L does (row 5-09): in a survival world a crafting table
 * opens the 3 by 3 crafting grid (craft_open_table()) and L does nothing
 * more. True if it opened; false in a creative world (L places against
 * the table as against any block) or for any other block. */
bool use_open(Craft *c, Bag *bag, const GameRules *r, int block, int x, int y, int z);

/* L on block at (x, y, z), as use_open() (row 5-09): in a survival world a
 * chest or a furnace shuts the crafting grid (its items back to the
 * slots), the bag and any chest open, then opens its screen (chest.h; a
 * furnace's with oven set). True if L was on a chest or a furnace there,
 * opened or not (BOX_MAX chests and furnaces hold things already): L does
 * nothing more. False in a creative world (L places against it as against
 * any block) or for any other block. */
bool use_open_chest(Chest *ch, Boxes *bs, Craft *c, Hotbar *hb, Bag *bag, const GameRules *r,
                    int block, int x, int y, int z);

/* R broke block at (x, y, z) (row 5-09): if a chest or a furnace, what it held drops
 * from its middle in a survival world, and its Box goes in either mode.
 * Returns how many drops it made. */
int use_chest_broke(Dropped *d, Boxes *bs, const GameRules *r, int x, int y, int z, int block);

/* L, with the chosen slot holding food: eaten if the player is alive in a
 * survival world and not full, which takes one from the slot. True
 * whenever the slot holds food, eaten or not, so L puts nothing in the
 * world; false for a block or an empty slot, which L places as before.
 * Each time eaten counts in the world's stats (row 7-06). */
bool use_food(Hotbar *hb, Survival *s, const GameRules *r);

/* Row 6-03b: L on block (x, y, z) with the chosen slot's hoe or seeds
 * (farm_use()): tills or plants, and in a survival world wears the hoe
 * one use or takes one seed. Returns what farm_use() did. */
int use_farm(World *w, Hotbar *hb, const GameRules *r, int x, int y, int z);

/* R hit animal i (row 6-01d) from the way (dx, dz) with the chosen slot's
 * id in the hand: creature_hit() with creature_damage() of it. In a
 * survival world a tool there (fxi-: not the fishing rod, which hits as a
 * hand) loses one use for a hit that lands, and a
 * kill drops 1 to CREATURE_MEAT_MAX of its meat from its middle (itm-: and
 * a sheep its wool, a cow its leather, creature_extra()); a
 * creative world drops nothing. Returns creature_hit()'s answer. A kill,
 * in either mode, counts in the world's stats as an animal or a monster
 * (row 7-06, monster_is()). */
int use_hit(Dropped *d, Creatures *cs, Hotbar *hb, const GameRules *r, int i, float dx, float dz);

/* PLAY-2: an arrow hits creature i for half half points, flying along (dx, dz): creature_hit_half(), and a
 * kill counts and drops as use_hit()'s does. Wears nothing. Returns creature_hit_half()'s answer. */
int use_shot(Dropped *d, Creatures *cs, const GameRules *r, int i, int half, float dx, float dz);

/* Row 9-08: the sweep. After a hit with a sword (id sword, held when it
 * landed) that landed on creature `target`, each other live creature within
 * USE_SWEEP_RADIUS blocks of it across the ground (and level with it, give
 * or take USE_SWEEP_UP) and within USE_SWEEP_REACH of the player's eye
 * (ex, ey, ez) takes USE_SWEEP_HALF half points (one point), knocked from
 * the player, as Minecraft's sweep without Sweeping Edge. Only when
 * `grounded` (not airborne), only for a sword (tool_kind()); the game has no
 * sprint to rule it out. Costs the sword nothing; a creature still
 * flashing from a hit is spared. Kills drop and count as use_hit()'s do;
 * *xp (if not NULL) gets the experience (xp_for_kill()) of those killed in a
 * survival world. Returns how many it hit. */
#define USE_SWEEP_RADIUS 1.0f
#define USE_SWEEP_UP 0.25f
#define USE_SWEEP_REACH 3.0f
#define USE_SWEEP_HALF 2
int use_sweep(Dropped *d, Creatures *cs, const GameRules *r, int sword, int target, float ex, float ey,
              float ez, bool grounded, int *xp);

/* L put the chosen slot's block in the world: in a survival world that
 * takes one from the slot (the last empties it). Either mode counts it in
 * the world's stats (row 7-06). */
void use_placed(Hotbar *hb, const GameRules *r);

/* itm- group: n more pieces of a sugar cane stalk (cane.h) went with a
 * broken block, from (x, y, z) up: in a survival world each drops itself,
 * all from (x, y, z). Returns 1 if any dropped. */
int use_stalk(Dropped *d, const GameRules *r, int x, int y, int z, int n);

/* The player died with feet's middle at (x, y, z): in a survival world
 * under the NORMAL death rule every hotbar and bag stack drops there, to
 * be picked up again (use_respawn() then empties the slots). Nothing
 * under KEEP ITEMS or ONE CHANCE. */
void use_spill(Dropped *d, const Hotbar *hb, const Bag *bag, const GameRules *r, float x,
               float y, float z);

/* The player died with feet's middle at (x, y, z), before use_spill():
 * the crafting grid (row 5-06) shuts, giving its items back to the slots
 * (dropped or kept with them). Under the NORMAL death rule in a survival
 * world, any that did not fit drop there from the grid, which is emptied;
 * otherwise they stay in the grid. */
void use_grid_death(Dropped *d, Craft *c, Hotbar *hb, Bag *bag, const GameRules *r, float x,
                    float y, float z);

/* RESPAWN, the player stood again at y: under the NORMAL death rule every
 * slot is emptied (use_spill() dropped them where the player died); KEEP
 * ITEMS keeps them. Health and food are full again. */
void use_respawn(Hotbar *hb, Bag *bag, Survival *s, const GameRules *r, float y);

/* A new world: a survival one starts with nothing in the hotbar or the
 * bag, as in Minecraft; a creative one keeps the starting blocks. */
void use_new_world(Hotbar *hb, Bag *bag, const GameRules *r);

#endif
