#include "dim.h"

#include "block.h"
#include "glass_gen.h"
#include "item.h"
#include "monster.h"
#include "under.h"
#include "under_portal.h"
#include "world.h"

/* DIM-1: the dimension table (dim.h). The underworld's row holds what
 * under_sky.c, light_sky_world.c, world.c and under_link.c said of it
 * before the table. */

static const DimInfo k_dims[DIM_COUNT] = {
    [DIM_HOME] = {
        .name = "Overworld",
        .folder = NULL,
        .gen = NULL,
        .day = true,
        .weather = true,
        .fog = SKY_FOG_START,
        .sky_light = true,
        .gate_lo = -1,
        .gate_else = WORLD_HEIGHT / 2,
        .spawn = DIM_SPAWN_ALL,
        .ghoul_in_three = MONSTER_GHOUL_IN_THREE,
        .key_from = -1,
    },
    [DIM_UNDER] = {
        .name = "Underworld",
        .folder = "under",
        .gen = under_gen_chunk,
        .day = false,
        .clear = 0x3C100CFFu, /* dark red */
        .light = 0.62f,
        .tint = { 0.62f * 1.0f, 0.62f * 0.55f, 0.62f * 0.45f },
        .fog = 0.25f, /* the haze starts a quarter of the way out */
        .sky_light = false,
        .specks = true,
        .gate_lo = UNDER_LAVA_Y + 3, /* the first cavern floor over the lava sea */
        .gate_hi = UNDER_CEIL_BOTTOM - UNDER_GATE_H - 4,
        .gate_else = UNDER_LAVA_Y + 6, /* in rock */
        .key = BLOCK_OBSIDIAN, /* DIM-2: a plain frame */
        .spawn = DIM_SPAWN_ALL, /* DIM-14: as at home */
        .ghoul_in_three = MONSTER_GHOUL_IN_THREE,
        .key_from = DIM_HOME, /* DIM-12: obsidian, lava met by water */
        .clue = "A FRAME OF OBSIDIAN OPENS THE DEEP",
        .crop_from = BLOCK_ASHSAND, /* DIM-17: ember seeds in the ash */
        .crop_seed = ITEM_EMBER_SEEDS,
        .crop_yield = ITEM_EMBER_WHEAT,
    },
    [DIM_GLASS] = { /* DIM-5: open sand under the day's sky, spires of glass */
        .name = "Glasswild",
        .folder = "glass",
        .gen = glass_gen_chunk,
        .day = true,
        .weather = false, /* DIM-9: a clear sky always, dry farmland */
        .fog = SKY_FOG_START,
        .sky_light = true,
        .gate_lo = GLASS_GROUND_LO - 4, /* (gate_ground first) */
        .gate_hi = GLASS_GROUND_LO + GLASS_GROUND_SPAN + 2,
        .gate_else = GLASS_GROUND_LO + GLASS_GROUND_SPAN,
        .gate_ground = glass_ground, /* on the sand, under any spire */
        .gate_clear = GLASS_SPIRE_MIN + GLASS_SPIRE_SPAN, /* no glass left floating over the rift */
        .key = BLOCK_EMBERGLOW, /* DIM-2: the underworld's glowing stone */
        .spawn = DIM_SPAWN_MONSTERS, /* DIM-14: no animals or fish; crawlers in the dark */
        .ghoul_in_three = 0,
        .key_from = DIM_UNDER, /* DIM-12 */
        .clue = "EMBERGLOW IN A FRAME OPENS THE GLASSWILD",
    },
};

bool dim_ok(int dim)
{
    return dim >= 0 && dim < DIM_COUNT;
}

const DimInfo *dim_info(int dim)
{
    return &k_dims[dim_ok(dim) ? dim : DIM_HOME];
}

int dim_of_key(int block)
{
    int k;

    for (k = 1; k < DIM_COUNT; k++)
        if (block != BLOCK_AIR && k_dims[k].key == block)
            return k;
    return -1;
}

bool dim_spawns(int dim, unsigned what)
{
    return (dim_info(dim)->spawn & what) == what;
}
