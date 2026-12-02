#ifndef ORES_H
#define ORES_H

#include <stdint.h>

#include "chunk.h"

/* cav- group: ore veins in a new chunk's stone (worldgen.h), put in after
 * the ground, trees and structures (none of which lays stone, so the ore
 * is the same as if it came first) and before the caves. Heights and vein
 * sizes follow Minecraft before 1.18: coal is common at any height, iron
 * under ORE_IRON_MAX, gold rarer under ORE_GOLD_MAX, diamond rarest under
 * ORE_DIAMOND_MAX; lapis (dye- group) one small vein a chunk under
 * ORE_LAPIS_MAX, most often half way down (two numbers added, as
 * Minecraft's). A vein is a short random walk from a centre picked from
 * the seed and the chunk alone, and it stays inside its chunk, so chunks
 * made in any order agree. Only stone becomes ore, never at or under
 * ORE_MIN, nor within CAVE_SPAWN_CLEAR (caves.h) of the spawn column. Pure
 * C, no 3DS calls. */

#define ORE_MIN 4            /* no ore at or under this height */
#define ORE_COAL_MAX 127     /* the highest each ore goes */
#define ORE_IRON_MAX 63
#define ORE_GOLD_MAX 31
#define ORE_DIAMOND_MAX 15
#define ORE_LAPIS_MAX 31 /* dye- */
#define ORE_RED_MAX 15   /* circ-: red ore, eight veins a chunk, deep as diamond */

/* Put chunk (cx, cz)'s ore veins in its stone. */
void ores_apply(Chunk *c, uint32_t seed, int cx, int cz);

#endif
