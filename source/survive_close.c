#include "chest.h"
#include "craft.h"
#include "survive_close.h"
#include "xp.h"

void survive_close_far(const SurviveParts *sp)
{
    const Craft *c = sp->craft;

    if (craft_table_gone(c, sp->player->x, sp->player->y, sp->player->z,
                         world_get(sp->world, c->table_x, c->table_y, c->table_z)))
        craft_close(sp->craft, sp->hotbar, sp->bag); /* row 5-09: walked away, or it broke */
    if (chest_gone(sp->chest, sp->player->x, sp->player->y, sp->player->z,
                   world_get(sp->world, sp->chest->x, sp->chest->y, sp->chest->z)))
        chest_close(sp->chest, &sp->world->boxes); /* the same for a chest or a furnace */
    if (chest_twin_gone(sp->chest,
                        world_get(sp->world, sp->chest->tx, sp->chest->ty, sp->chest->tz)))
        chest_close(sp->chest, &sp->world->boxes); /* sto-: a double chest's other half broke */
    if (sp->chest->taken > 0) { /* sto-: things taken out of a furnace */
        xp_add(sp->survival, sp->chest->taken * XP_SMELT);
        sp->chest->taken = 0;
    }
}
