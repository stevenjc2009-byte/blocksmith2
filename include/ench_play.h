#ifndef ENCH_PLAY_H
#define ENCH_PLAY_H
/* PLAY-9: what Fortune, Knockback and Looting (enchant.h) do. Pure C, so
 * the PC tests run it; used by use.c, so a server's hits and breaks do the
 * same as a single-player world's.
 *
 * Fortune: an ore that drops an item (coal, diamond, lapis, red and
 * emerald ore; not iron or gold ore, which drop themselves) drops n times
 * 1 .. level + 1 as Minecraft's: one more of the level + 2 equal chances
 * per extra, the lowest two giving none. Silk Touch is another tool's.
 * Knockback: a hit that lands pushes ENCH_KNOCK_PER_LEVEL times its level
 * more than a plain one. Looting: a kill drops 0 .. level more meat. */
#include <stdint.h>

#define ENCH_KNOCK_PER_LEVEL 1.0f /* times a plain hit's push, added for each level */

/* What n drops of block broken with tool come to with Fortune, by the
 * world seed and the cell (the same each time); n for anything else. */
int ench_fortune_count(int tool, int block, int n, uint32_t seed, int x, int y, int z);

/* How many more a kill by weapon drops (Looting), 0 .. its level by roll; 0 for anything else. */
int ench_looting_extra(int weapon, uint32_t roll);

/* How much more than a plain hit a hit by weapon pushes: its Knockback
 * level times ENCH_KNOCK_PER_LEVEL; 0 for anything else. */
float ench_knockback(int weapon);

#endif
