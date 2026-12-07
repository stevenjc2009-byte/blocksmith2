#include <3ds.h>
#include <math.h>

#include "fish.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "item.h"
#include "light.h"
#include "mech.h"
#include "sfx.h"
#include "sound.h"
#include "survive_fish.h"
#include "stats.h"
#include "survive_world.h"
#include "xp.h"

/* Fishing in the game (sto-, survive_fish.h). */

static SurviveWorld *const s_sw = &g_survive_world; /* mp-: the line, reset a world */
static bool s_started;
static MeshVertex *s_verts; /* FISH_VERTS_MAX, linear memory, made on first use */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */

static void start(void)
{
    if (s_started)
        return;
    fish_init(&s_sw->fish, SURVIVE_FISH_SEED);
    s_started = true;
}

bool survive_fish_use(const SurviveParts *sp, Dropped *d)
{
    bool survival = sp->rules->mode == GAMEMODE_SURVIVAL;
    float f[3];
    int id, n;

    start();
    if (hotbar_block(sp->hotbar) != ITEM_FISHING_ROD)
        return false;
    hand_dig(); /* the arm swings */
    if (!fish_out(&s_sw->fish)) {
        camera_forward(sp->cam, f);
        fish_cast(&s_sw->fish, sp->cam->x, sp->cam->y, sp->cam->z, f);
        return true;
    }
    id = fish_reel(&s_sw->fish, &n);
    if (survival)
        hotbar_take(sp->hotbar); /* the rod wears a use */
    if (id != BLOCK_AIR)
        stats_bump(STATS_FISH, 1); /* MECH-24 */
    if (id != BLOCK_AIR && survival) {
        dropped_pop(d, sp->player->x, sp->player->y + 0.5f, sp->player->z, id, n);
        xp_add(sp->survival, XP_FISH);
        sound_play(SFX_POP, 0.8f);
    }
    return true;
}

bool survive_fish_reels_first(const SurviveParts *sp)
{
    start();
    return fish_reels_first(&s_sw->fish, hotbar_block(sp->hotbar));
}

void survive_fish_step(const SurviveParts *sp, float dt)
{
    int ev, n;

    start();
    if (!fish_out(&s_sw->fish))
        return;
    if (hotbar_block(sp->hotbar) != ITEM_FISHING_ROD || survival_dead(sp->survival)) {
        fish_reel(&s_sw->fish, &n); /* put away: nothing caught */
        return;
    }
    s_sw->fish.scale = fish_bite_scale(mech_live()->rain, *sp->daytime); /* MECH-16 */
    ev = fish_step(&s_sw->fish, sp->world, sp->player->x, sp->player->y, sp->player->z, dt);
    if (ev == FISH_EV_SPLASH || ev == FISH_EV_BITE) {
        sound_play(SFX_SPLASH, ev == FISH_EV_BITE ? 1.0f : 0.5f);
        hand_splash(sp->world, s_sw->fish.x, s_sw->fish.y, s_sw->fish.z);
    }
}

void survive_fish_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    float f[3], rt[3], t;
    int n;

    start();
    if (!fish_out(&s_sw->fish))
        return;
    s_verts = gpu_frame_mem(&s_verts_mem, FISH_VERTS_MAX * sizeof *s_verts);
    if (!s_verts)
        return; /* no memory: it fishes, unseen */
    camera_forward(sp->cam, f);
    rt[0] = cosf(sp->cam->yaw);
    rt[1] = 0.0f;
    rt[2] = sinf(sp->cam->yaw);
    t = light_brightness(light_world_level(sp->world, (int)floorf(s_sw->fish.x),
                                           (int)floorf(s_sw->fish.y), (int)floorf(s_sw->fish.z)));
    n = fish_build(&s_sw->fish, sp->cam, sp->cam->x + f[0] * 0.6f + rt[0] * 0.3f,
                   sp->cam->y + f[1] * 0.6f - 0.15f, sp->cam->z + f[2] * 0.6f + rt[2] * 0.3f, t,
                   s_verts); /* the line from about where the rod's tip is */
    if (n > 0) {
        GSPGPU_FlushDataCache(s_verts, n * sizeof *s_verts);
        gpu_draw(s_verts, n, mvp);
    }
}

void survive_fish_exit(void)
{
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
}
