#include "armor.h"
#include "block.h"
#include "game_net.h"

/* Row 9-15's spill on a respawn, out of game_net.c (game_net.h). 3DS only:
 * game_net_client() is game_net.c's. */

void game_net_spill(const SurviveParts *sp)
{
    NetClient *nc = game_net_client();
    const Player *p = sp->player;
    int i;

    if (!nc || sp->rules->mode != GAMEMODE_SURVIVAL || sp->rules->death != DEATH_NORMAL)
        return;
    for (i = 0; i < HOTBAR_SLOTS + BAG_SLOTS + CRAFT_CELLS; i++) {
        int id = i < HOTBAR_SLOTS ? sp->hotbar->block[i]
                 : i < HOTBAR_SLOTS + BAG_SLOTS ? sp->bag->block[i - HOTBAR_SLOTS]
                                                : sp->craft->cell[i - HOTBAR_SLOTS - BAG_SLOTS];
        int n = i < HOTBAR_SLOTS ? sp->hotbar->count[i]
                : i < HOTBAR_SLOTS + BAG_SLOTS ? sp->bag->count[i - HOTBAR_SLOTS]
                                               : sp->craft->count[i - HOTBAR_SLOTS - BAG_SLOTS];

        if (id != BLOCK_AIR && n > 0) /* a tool's uses past 255 go as 255 */
            netclient_drop(nc, id, n > 255 ? 255 : n, p->x, p->y + 0.5f, p->z);
    }
    for (i = 0; i < ARMOR_PLACES; i++) /* hunt: what is worn too (armor_spill() puts it in the game's own drops, */
        if (armor_live()->worn[i] != 0) /* which a server's copy wipes) */
            netclient_drop(nc, armor_live()->worn[i], 1, p->x, p->y + 0.5f, p->z);
}
