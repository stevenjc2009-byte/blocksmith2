#ifndef FURNACE_H
#define FURNACE_H

#include <stdbool.h>

#include "box.h"
#include "world.h"

/* A furnace (roadmap row 5-09, kickoff P-5): it cooks what it holds with
 * what it burns, as in Minecraft. Pure C, so the PC tests run it.
 *
 * Its things are a Box (box.h), as a chest's, using three slots: what is
 * cooked, the fuel, and what came out. Its screen is the chest's (chest.h,
 * furnace_ui.h). While the fire burns and something can be cooked, one
 * thing cooks every FURNACE_COOK_MS; when the fire is out and there is
 * something to cook, one more fuel is lit. A furnace whose fire is out
 * loses its cooking twice as fast as it gained it. Furnaces tick in loaded
 * chunks only (furnace_tick()). */

#define FURNACE_IN 0   /* the slot of what is cooked */
#define FURNACE_FUEL 1 /* the slot of what burns */
#define FURNACE_OUT 2  /* the slot of what came out: only taken from */
#define FURNACE_SLOTS 3

#define FURNACE_COOK_MS 10000     /* one thing cooked: stone, glass, charcoal... */
#define FURNACE_COOK_FOOD_MS 6000 /* MECH-12: raw meat and fish cook quicker */
#define FURNACE_COOK_ORE_MS 14000 /* MECH-12: iron and gold ore slower */
#define FURNACE_COOK_MAX_MS FURNACE_COOK_ORE_MS /* the longest any one takes */
#define FURNACE_FUEL_MAX_MS 800000 /* the longest any fuel burns (BLK-17: a coal block, ten coal) */

/* How long one of id burns, in milliseconds: logs, planks, a crafting table
 * or a chest 15 s, a wooden tool 10 s (burnt whole, whatever its wear), a
 * stick 5 s, charcoal and coal 80 s, a coal block 800 s; 0 for anything that does not burn. */
int furnace_fuel_ms(int id);

/* MECH-12: how long cooking one of id takes, in milliseconds: raw meat and
 * fish FURNACE_COOK_FOOD_MS, iron and gold ore FURNACE_COOK_ORE_MS, anything
 * else (and an empty slot) FURNACE_COOK_MS. */
int furnace_cook_ms(int id);

/* What cooking one id makes: stone from cobblestone, charcoal from any
 * log, glass from sand, cooked pork from raw pork (row 6-01e),
 * cooked beef from raw beef (6-01f), cooked mutton from raw mutton
 * (6-01g), cooked chicken from raw chicken (6-01h); BLOCK_AIR for anything that does not cook. */
int furnace_result(int id);

/* May the furnace's slot (FURNACE_IN ..) go from holding (was, was_n) to
 * (id, n) by the player's hand: anything into FURNACE_IN, only fuel into
 * FURNACE_FUEL, and FURNACE_OUT only emptied or made smaller. Its other
 * slots are never used. */
bool furnace_slot_ok(int slot, int was, int was_n, int id, int n);

/* ms milliseconds of b's furnace (as above). */
void furnace_step(Box *b, int ms);

/* ms milliseconds of every furnace of w: each Box of w's whose place holds
 * a furnace (world_get(): none in a chunk not loaded). */
void furnace_tick(World *w, int ms);

#endif
