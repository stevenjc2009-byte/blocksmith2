#include "use.h"
#include "loot.h"
#include "mech.h"

#include "dim_story.h"
#include "sign.h"

int use_mined(Dropped *d, World *w, const GameRules *r, Survival *s, Hotbar *hb, const HandBroke *br,
              int tool)
{
    int n = use_broke_cell(d, r, w->seed, br->x, br->y, br->z, br->block, br->state, br->above,
                           tool); /* fxs-: a double slab */

    use_broke_xp(s, r, br->block, tool); /* fxi-: ores give experience */
    mech_exert(mech_live(), MECH_MINE_S); /* MECH-2: digging works up an appetite */
    mech_mined(mech_live()); /* MECH-7: and is heard */
    use_hung(d, r, br->x, br->y, br->z, br->hung); /* row 5-10 */
    use_stalk(d, r, br->x, br->y + 2, br->z, br->above_n - 1); /* itm-: cane */
    loot_broke(&w->boxes, w->seed, br->x, br->y, br->z, br->block, br->state); /* WORLD-4: a made chest's treasure... */
    use_chest_broke(d, &w->boxes, r, br->x, br->y, br->z, br->block); /* row 5-09: what it held drops */
    sign_broke(&w->signs, br->x, br->y, br->z, br->block); /* row 7-10: its words go */
    use_wore(hb, r, br->block);
    if (r->mode == GAMEMODE_SURVIVAL) { /* DIM-12: a key found where it lies: its clue */
        bool reached[DIM_COUNT];

        dim_story_reached(reached);
        dim_story_broke(dim_banner_live(), w->dim, br->block, reached);
    }
    return n;
}
