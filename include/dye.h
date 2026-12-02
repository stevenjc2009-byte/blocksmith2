#ifndef DYE_H
#define DYE_H

#include <stdbool.h>
#include <stdint.h>

/* dye- group: Minecraft Java's 16 dyes (item.h's ITEM_DYE_WHITE on, in
 * the wool's order), what they come from (ITEM_INK_SAC, ITEM_COCOA_BEANS,
 * ITEM_LAPIS_LAZULI, the flowers, a cactus smelted), and what lapis ore
 * and cocoa pods drop. The recipes are recipe_dye.c's. Pure C, no 3DS
 * calls, so the PC tests run it. */

#define DYE_COUNT 16
#define DYE_COCOA_BEANS 3 /* beans a ripe cocoa pod drops (cocoa.h: a young one gives 1) */
#define DYE_LAPIS_MIN 4   /* lapis lazuli lapis ore drops: 4 to 9, as Minecraft's */
#define DYE_LAPIS_MAX 9

/* Is id one of the 16 dyes? */
bool dye_is(int id);

/* The wool block dye id colours white wool into; BLOCK_AIR for anything
 * not a dye. */
int dye_wool(int id);

/* A dye's Minecraft colour, 0xRRGGBB: what its grey tile (TILE_DYE) is
 * tinted by, in a slot and on the ground. 0xFFFFFF (no tint) for anything
 * not a dye. */
uint32_t dye_rgb(int id);

/* The same as three 0..1 multipliers. */
void dye_tint(int id, float rgb[3]);

/* The atlas tile of a dye- item's icon (TILE_DYE for every dye); -1 for
 * anything else. */
int dye_item_tile(int id);

/* How many of item_drop_of(block) breaking block at (x, y, z) of the world
 * with this seed drops: DYE_LAPIS_MIN to DYE_LAPIS_MAX lapis lazuli from
 * lapis ore (a hash of the seed and the place picks: the same every time),
 * DYE_COCOA_BEANS from a cocoa pod, 1 for anything else. */
int dye_drop_count(uint32_t seed, int x, int y, int z, int block);

#endif
