#ifndef RECIPE_H
#define RECIPE_H

/* Recipes (roadmap rows 5-06 and 5-07, kickoff P-3): what a 3 by 3
 * crafting grid's contents make. Pure C, no 3DS calls, so the PC tests run
 * it; the grid (craft.h, row 5-06) and the recipe list (row 5-07) both
 * read this one table.
 *
 * A recipe is a shape, w across and h down (1 to 3 each), of what each
 * cell must hold: a block or item id (block.h, item.h), BLOCK_AIR for a
 * cell that must stay empty, RECIPE_ANY_LOG for any of the six logs, or
 * RECIPE_ANY_FLOWER for any of the four flowers (row 5-10), or
 * RECIPE_ANY_PLANKS for the planks of any wood (blk-, 11-30).
 * The grid matches when the cells that hold something fit inside a w by h
 * box anywhere in it, every cell of the box holds what the shape says,
 * and nothing lies outside the box; a shape turned left to right matches
 * too (row 5-08: the axe's blade either side). One of each cell that holds
 * something is used up and n of out made (a tool's n is its uses, tool.h). */

#define CRAFT_SIDE 3
#define CRAFT_CELLS (CRAFT_SIDE * CRAFT_SIDE)
#define RECIPE_ANY_LOG (-2) /* a shape cell any log fills (block_is_log()) */
#define RECIPE_ANY_FLOWER (-3) /* one a dandelion, poppy, oxeye daisy or blue orchid fills */
#define RECIPE_ANY_PLANKS (-4) /* one any planks fill (blk_is_planks()) */

typedef struct {
    int w, h;
    int cell[CRAFT_CELLS]; /* row by row from the top-left, w * h used */
    int out;               /* what it makes */
    int n;                 /* how many */
} Recipe;

/* How many recipes there are, and recipe i (0 .. recipe_count() - 1). */
int recipe_count(void);
const Recipe *recipe_at(int i);

/* shp-: the shaped blocks' recipes (recipe_shape.c), after the plain
 * ones and before the blk- group's: recipe_shape_at(i) is recipe_at(i +
 * recipe_count() - recipe_blk_count() - recipe_shape_count()). */
int recipe_shape_count(void);
const Recipe *recipe_shape_at(int i);
/* The blk- group's recipes (recipe_blk.c): the last recipe_blk_count()
 * of recipe_at(), after the upgrades; recipe_blk_at(i) is recipe_at(i +
 * recipe_count() - recipe_blk_count()). */
int recipe_blk_count(void);
const Recipe *recipe_blk_at(int i);
/* The v0.4.0 blocks' recipes (recipe_more.c, more_blk.h), inside the blk-
 * group's, between its own and the dyes. */
int recipe_more_count(void);
const Recipe *recipe_more_at(int i);
/* The build picks' (recipe_build.c): the last of recipe_more_at()'s. */
int recipe_build_count(void);
const Recipe *recipe_build_at(int i);
/* PLAY- group (recipe_play.c): the armor, inside the blk- group's, between the v0.4.0 blocks' and the dyes. */
int recipe_play_count(void);
const Recipe *recipe_play_at(int i);
/* dye- group (recipe_dye.c): the dyes from their sources, the dyes mixed
 * and the coloured wool, inside the blk- group's: recipe_blk_at(i +
 * recipe_blk_count() - recipe_dye_count() - RECIPE_DYE_AFTER) is
 * recipe_dye_at(i), RECIPE_DYE_AFTER being the itm- group's five (pumpkin seeds among them) and the
 * circ- group's five after. */
#define RECIPE_DYE_AFTER 10
int recipe_dye_count(void);
const Recipe *recipe_dye_at(int i);
/* Is r one of them with more than one cell: shapeless (recipe_shapeless()). */
int recipe_dye_shapeless(const Recipe *r);

/* The recipe grid (CRAFT_CELLS ids, row by row, BLOCK_AIR empty) makes,
 * or 0 (NULL) for none. */
const Recipe *recipe_match(const int grid[CRAFT_CELLS]);

/* itm- group: is r shapeless, as Minecraft's book: the grid matches when
 * it holds what r's cells ask for, one each, anywhere, and nothing else. */
int recipe_shapeless(const Recipe *r);

/* Does got (a block or item id) fill a shape cell asking for want? */
int recipe_fills(int want, int got);

#endif
