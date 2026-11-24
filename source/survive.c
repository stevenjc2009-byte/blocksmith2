#include <3ds.h>

#include "chunk.h"
#include "hand.h"
#include "meshes.h"
#include "survive.h"
#include "terrain.h"
#include "use.h"

bool survive_hands(const SurviveParts *sp, uint32_t down)
{
    HandBroke broke;

    if (down & KEY_R) {
        if (!hand_break(sp->world, sp->cam, &broke))
            return false;
        use_broke(sp->hotbar, sp->bag, sp->rules, sp->world->seed, broke.x, broke.y, broke.z,
                  broke.block);
    }
    if ((down & KEY_L) && !use_food(sp->hotbar, sp->survival, sp->rules))
        return hand_place(sp->world, sp->cam, sp->player, hotbar_block(sp->hotbar));
    return true;
}

void survive_step(const SurviveParts *sp, float dt)
{
    bool wet = player_in_water(sp->world, sp->player, NULL);

    survival_step(sp->survival, sp->rules, sp->player->y, sp->player->on_ground, wet, dt);
}

bool survive_respawn(const SurviveParts *sp, int view)
{
    int sx = 0, sz = 0;

    terrain_find_spawn(sp->world->seed, &sx, &sz); /* (0, 0) if none */
    if (!meshes_stream(sp->world, block_to_chunk(sx), block_to_chunk(sz), view, MESHES_ALL))
        return false;
    player_spawn(sp->player, sp->world, sx, sz);
    use_respawn(sp->hotbar, sp->bag, sp->survival, sp->rules, sp->player->y);
    return true;
}
