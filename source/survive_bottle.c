#include <3ds.h>

#include "camera.h"
#include "item.h"
#include "item_bottle.h"
#include "potion.h"
#include "sfx.h"
#include "sound.h"
#include "survive_bottle.h"

/* ITM-20: L with a glass bottle at water (survive_bottle.h). */

bool survive_bottle_use(const SurviveParts *sp, Dropped *d)
{
    float f[3];
    RayHit hit;

    if (potion_drink(potion_live(), sp->survival, sp->hotbar, sp->rules)) { /* PLAY-8: a potion is drunk */
        sound_play(SFX_EAT, 0.8f);
        return true;
    }
    if (hotbar_block(sp->hotbar) != ITEM_GLASS_BOTTLE)
        return false;
    camera_forward(sp->cam, f);
    if (bottle_aim(sp->world, sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2], &hit) &&
        bottle_fill(sp->world, &hit, sp->hotbar, sp->bag, d, sp->rules, sp->player))
        sound_play(SFX_SPLASH, 0.6f);
    return true;
}
