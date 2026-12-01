#include "recipe.h"

#include <stddef.h>

#include "block.h"
#include "item.h"
#include "shape.h"

/* shp-: the shaped blocks' recipes (recipe.h), after recipe.c's table:
 * each stairs and slab material's two (shape.h's table, so a new
 * material brings its own), then the trapdoor's, the fence's, the gate's
 * and the pane's. As Minecraft's: six in a staircase make four stairs,
 * three in a row six slabs, six planks two trapdoors, planks and sticks
 * three fences or one gate, six glass sixteen panes. */

#define PL BLOCK_PLANKS
#define ST ITEM_STICK
#define GL BLOCK_GLASS
#define NO BLOCK_AIR

#define FIXED 4
#define MOST (2 * SHAPE_MATERIALS_MAX + FIXED)

static const Recipe k_fixed[FIXED] = {
    { 3, 2, { PL, PL, PL, PL, PL, PL }, BLOCK_OAK_TRAPDOOR, 2 },
    { 3, 2, { PL, ST, PL, PL, ST, PL }, BLOCK_OAK_FENCE, 3 },
    { 3, 2, { ST, PL, ST, ST, PL, ST }, BLOCK_OAK_FENCE_GATE, 1 },
    { 3, 2, { GL, GL, GL, GL, GL, GL }, BLOCK_GLASS_PANE, 16 },
};

static Recipe s_list[MOST];
static int s_n = -1;

static void ready(void)
{
    int i, k, base, stairs, slab;

    if (s_n >= 0)
        return;
    s_n = 0;
    for (i = 0; i < shape_materials(); i++) {
        Recipe *r = &s_list[s_n++];

        shape_material(i, &base, &stairs, &slab);
        *r = (Recipe){ 3, 3, { base, NO, NO, base, base, NO, base, base, base }, stairs, 4 };
        r = &s_list[s_n++];
        *r = (Recipe){ 3, 1, { base, base, base }, slab, 6 };
    }
    for (k = 0; k < FIXED; k++)
        s_list[s_n++] = k_fixed[k];
}

int recipe_shape_count(void)
{
    ready();
    return s_n;
}

const Recipe *recipe_shape_at(int i)
{
    return i >= 0 && i < recipe_shape_count() ? &s_list[i] : NULL;
}
