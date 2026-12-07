#include <3ds.h>
#include <math.h>

#include "achieve.h"
#include "arrow.h"
#include "armor.h"
#include "crops.h"
#include "deco.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "fire.h"
#include "hand.h"
#include "item.h"
#include "lava.h"
#include "light.h"
#include "mech.h"
#include "meshes.h"
#include "player.h"
#include "potion.h"
#include "raycast.h"
#include "sfx.h"
#include "snow.h"
#include "sound.h"
#include "survive_play.h"
#include "survival.h"
#include "survive_world.h"
#include "under.h"
#include "xp.h"

/* Armor, the bow and fire in the game (survive_play.h). */

static SurviveWorld *const s_sw = &g_survive_world; /* the arrows, reset a world */
static MeshVertex *s_verts; /* ARROW_VERTS_MAX, linear memory, made on first use */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
static FrameMem s_fire_mem;  /* PLAY-3: the flames' (FIRE_VERTS_MAX), the same way */

bool survive_play_use(const SurviveParts *sp, bool online)
{
    bool survival = sp->rules->mode == GAMEMODE_SURVIVAL;
    float f[3];

    { /* BUILD-4: a banner dyed; a frame's thing in or out (not on a server: its Boxes are the server's) */
        RayHit h;
        int at = hand_looked_at(sp->world, sp->cam, &h) ? world_get(sp->world, h.x, h.y, h.z) : BLOCK_AIR;

        if (deco_is(at) && (!online || at == BLOCK_BANNER) &&
            deco_use(sp->world, sp->hotbar, survival, &s_sw->dropped, h.x, h.y, h.z)) {
            hand_dig();
            sound_play(SFX_PLACE, 0.6f);
            meshes_rebuild_cell(sp->world, h.x, h.y, h.z);
            return true;
        }
    }
    if (armor_wear(armor_live(), sp->hotbar, sp->rules)) { /* PLAY-1: armor goes on */
        sound_play(SFX_PLACE, 0.8f);
        return true;
    }
    if (hotbar_block(sp->hotbar) == ITEM_BONE_MEAL) { /* PLAY-7: ripens the crop, grows the sapling L points at */
        RayHit h;

        if (!online && hand_looked_at(sp->world, sp->cam, &h) &&
            crop_use_bone_meal(sp->world, sp->hotbar, sp->rules, h.x, h.y, h.z)) {
            int at[3] = { h.x, h.y, h.z };

            hand_dig();
            sound_play(SFX_STEP_SOFT, 1.0f);
            meshes_rebuild_grown(sp->world, at); /* a tree, or the crop's cell (sapling.h) */
        }
        return true; /* on a server the blocks are the server's: only held */
    }
    if (hotbar_block(sp->hotbar) == ITEM_FLINT_STEEL) { /* PLAY-3: lights what L points at */
        RayHit h;

        if (!online && hand_looked_at(sp->world, sp->cam, &h) &&
            fire_strike(&s_sw->fires, sp->world, sp->hotbar, sp->rules, h.x, h.y, h.z)) {
            hand_dig();
            sound_play(SFX_PLACE, 0.5f);
        }
        return true; /* on a server the blocks are the server's: only held */
    }
    if (hotbar_block(sp->hotbar) == ITEM_SNOWBALL) { /* WORLD-3: thrown, alone in a game as the bow */
        camera_forward(sp->cam, f);
        if (!online && snowball_throw(&s_sw->arrows, sp->hotbar, survival, sp->cam->x, sp->cam->y, sp->cam->z, f)) {
            hand_dig();
            sound_play(SFX_POP, 0.4f);
        }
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
    potion_step(potion_live(), dt); /* PLAY-8: the potions wear off */
    if (sp->world->dim == UNDER_BELOW)
        achieve_earn(achieve_live(), ACHIEVE_UNDER); /* MECH-26 */
    mech_death_watch(mech_live(), sp->survival != NULL && survival_dead(sp->survival), sp->world->dim,
                     sp->player->x, sp->player->y, sp->player->z); /* MECH-10 */
    if (arrows_step(&s_sw->arrows, sp->world, survive_animals(), &s_sw->dropped, sp->rules, dt, &xp) > 0)
        sound_play(SFX_HIT, 0.8f);
    if (xp > 0)
        xp_add(sp->survival, xp);
    {
        const Player *p = sp->player; /* PLAY-3: fire or lava catches, water puts out */
        bool touch = fire_touching(&s_sw->fires, p->x - PLAYER_HALF, p->y, p->z - PLAYER_HALF, p->x + PLAYER_HALF,
                                   p->y + PLAYER_HEIGHT, p->z + PLAYER_HALF) ||
                     lava_touching(sp->world, p);

        survival_hurt(sp->survival, sp->rules,
                      fire_player_burn(&s_sw->burning, &s_sw->burn_wait, touch, player_in_water(sp->world, p, NULL), dt));
    }
    fire_mobs(&s_sw->fires, sp->world, survive_animals(), &s_sw->dropped, sp->rules, dt);
}

/* PLAY-3: the flames, at full light. */
static void draw_fires(const Camera *cam, const Mat4 *mvp)
{
    MeshVertex *v;
    int n;

    if (s_sw->fires.n < 1)
        return;
    v = gpu_frame_mem(&s_fire_mem, FIRE_VERTS_MAX * sizeof *v);
    if (!v)
        return; /* no memory: they burn, unseen */
    n = fire_build(&s_sw->fires, cam, v);
    if (n > 0) {
        GSPGPU_FlushDataCache(v, n * sizeof *v);
        gpu_draw(v, n, mvp);
    }
}

void survive_play_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    float t;
    int n;

    draw_fires(sp->cam, mvp);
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
    gpu_frame_mem_free(&s_fire_mem);
    s_verts = NULL;
}
