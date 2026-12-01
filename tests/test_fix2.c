#include "block.h"
#include "cane.h"
#include "dropped.h"
#include "enchant.h"
#include "gamemode.h"
#include "item.h"
#include "silk.h"
#include "test.h"
#include "use.h"
#include "world.h"

/* fix2-: sugar cane on snowy grass and red sand; Silk Touch on snowy grass
 * drops plain grass (snowy is only a state). */

#define L 64

static World s_w;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

static void cane_soil(void)
{
    static const int good[2] = { BLOCK_SNOWY_GRASS, BLOCK_RED_SAND };
    int i;

    test_world_cleared(&s_w);
    for (i = 0; i < 2; i++) {
        world_set(&s_w, 0, L, 0, good[i]);
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0); /* still needs water */
        world_set(&s_w, 1, L, 0, BLOCK_WATER);
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 1);
        world_set(&s_w, 1, L, 0, BLOCK_AIR);
    }
}

static int broke(int block, int tool)
{
    Dropped d;
    int k, n = 0, id = BLOCK_AIR;

    dropped_init(&d);
    use_broke(&d, &k_survival, 5u, 3, 64, 3, block, BLOCK_AIR, tool);
    for (k = 0; k < DROPPED_MAX; k++)
        if (d.d[k].live) {
            n++;
            id = d.d[k].id;
        }
    return n == 1 ? id : -2;
}

static void silk(void)
{
    int pick = ench_apply(ITEM_STONE_PICKAXE, ENCH_SILK_TOUCH, 1);
    int shovel = ench_apply(ITEM_WOOD_SHOVEL, ENCH_SILK_TOUCH, 1);

    CHECK_EQ_INT(silk_drop_of(BLOCK_SNOWY_GRASS), BLOCK_GRASS);
    CHECK_EQ_INT(silk_drop_of(BLOCK_GRASS), BLOCK_GRASS);
    CHECK_EQ_INT(broke(BLOCK_SNOWY_GRASS, pick), BLOCK_GRASS);
    CHECK_EQ_INT(broke(BLOCK_SNOWY_GRASS, shovel), BLOCK_GRASS);
    CHECK_EQ_INT(broke(BLOCK_SNOWY_GRASS, ITEM_STONE_PICKAXE), BLOCK_DIRT); /* without: dirt, as before */
}

void test_fix2(void)
{
    cane_soil();
    silk();
}
