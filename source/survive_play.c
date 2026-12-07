#include <3ds.h>
#include <math.h>

#include "achieve.h"
#include "arrow.h"
#include "armor.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "item.h"
#include "light.h"
#include "mech.h"
#include "player.h"
#include "sfx.h"
#include "sound.h"
#include "survive_play.h"
#include "survive_world.h"
#include "under.h"
#include "xp.h"

/* Armor and the bow in the game (survive_play.h). */

static SurviveWorld *const s_sw = &g_survive_world; /* the arrows, reset a world */
static MeshVertex *s_verts; /* ARROW_VERTS_MAX, linear memory, made on first use */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */

bool survive_play_use(const SurviveParts *sp, bool online)
{
    bool survival = sp->rules->mode == GAMEMODE_SURVIVAL;
    float f[3];

    if (armor_wear(armor_live(), sp->hotbar, sp->rules)) { /* PLAY-1: armor goes on */
        sound_play(SFX_PLACE, 0.8f);
        return true;
    }
    if (hotbar_block(sp->hotbar) != ITEM_BOW)
        return false;
    if (online || (survival && arrow_have(sp->hotbar, sp->bag) < 1))
        return true; /* nothing to shoot, or no one to ask: the bow is only held */
    camera_forward(sp->cam, f);
    if (arrow_fire(&s_sw->arrows, sp->cam->x, sp->cam->y, sp->cam->z, f)) {
        if (survival)
            arrow_take(sp->hotbar, sp->bag);
        hand_dig(); /* the arm swings */
        sound_play(SFX_POP, 0.6f);
    }
    return true;
}

void survive_play_step(const SurviveParts *sp, float dt)
{
    int xp = 0;

    /* MECH: the body's frame (jumps, swimming, sickness, the safety windows), here because
     * survive.c is full: it runs on a server too. */
    mech_frame(mech_live(), sp->survival, sp->rules, sp->player->vy, sp->player->on_ground,
               player_in_water(sp->world, sp->player, NULL), dt);
    if (sp->world->dim == UNDER_BELOW)
        achieve_earn(achieve_live(), ACHIEVE_UNDER); /* MECH-26 */
    mech_death_watch(mech_live(), sp->survival != NULL && survival_dead(sp->survival), sp->world->dim,
                     sp->player->x, sp->player->y, sp->player->z); /* MECH-10 */
    if (arrows_step(&s_sw->arrows, sp->world, survive_animals(), &s_sw->dropped, sp->rules, dt, &xp) > 0)
        sound_play(SFX_HIT, 0.8f);
    if (xp > 0)
        xp_add(sp->survival, xp);
}

void survive_play_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    float t;
    int n;

    if (arrows_live(&s_sw->arrows) < 1)
        return;
    s_verts = gpu_frame_mem(&s_verts_mem, ARROW_VERTS_MAX * sizeof *s_verts);
    if (!s_verts)
        return; /* no memory: they fly, unseen */
    t = light_brightness(light_world_level(sp->world, (int)floorf(sp->cam->x), (int)floorf(sp->cam->y),
                                           (int)floorf(sp->cam->z)));
    n = arrows_build(&s_sw->arrows, sp->cam, t, s_verts);
    if (n > 0) {
        GSPGPU_FlushDataCache(s_verts, n * sizeof *s_verts);
        gpu_draw(s_verts, n, mvp);
    }
}

void survive_play_exit(void)
{
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
}
