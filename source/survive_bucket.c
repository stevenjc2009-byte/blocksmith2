#include <3ds.h>

#include "block.h"
#include "bucket.h"
#include "camera.h"
#include "hand.h"
#include "item.h"
#include "sfx.h"
#include "sound.h"
#include "survive_bucket.h"

/* Buckets in the game (bkt- group, survive_bucket.h). */

bool survive_bucket_use(const SurviveParts *sp, Dropped *d, bool *ok)
{
    int id = hotbar_block(sp->hotbar), at[3], done;
    bool lava;
    float f[3];
    RayHit hit;

    *ok = true;
    if (!bucket_is(id))
        return false;
    camera_forward(sp->cam, f);
    if (!bucket_aim(sp->world, id, sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2], &hit))
        return true;
    /* What comes out or goes in: water splashes, lava sounds as a block put down. */
    lava = id == ITEM_LAVA_BUCKET ||
           (id == ITEM_BUCKET && world_get(sp->world, hit.x, hit.y, hit.z) == BLOCK_LAVA);
    done = bucket_use(sp->world, sp->hotbar, sp->bag, d, sp->rules, sp->player, &hit, at);
    if (done == BUCKET_NONE)
        return true;
    sound_play(lava ? SFX_PLACE : SFX_SPLASH, 0.8f);
    *ok = hand_farm(sp->world, at[0], at[1], at[2]);
    return true;
}
