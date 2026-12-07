#include <3ds.h>
#include <math.h>

#include "achieve.h"
#include "bed.h"
#include "blob_shadow_draw.h"
#include "build_view.h"
#include "block.h"
#include "chest_pair.h"
#include "chunk.h"
#include "creature.h"
#include "creature_draw.h"
#include "creature_squid.h"
#include "dropped.h"
#include "farm.h"
#include "furnace.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "lava.h"
#include "light.h"
#include "loot.h"
#include "meshes.h"
#include "mine.h"
#include "monster.h"
#include "n3ds.h"
#include "sfx.h"
#include "sfxcue.h"
#include "shape.h"
#include "sound.h"
#include "sky.h"
#include "stats.h"
#include "survive.h"
#include "survive_bottle.h"
#include "survive_bucket.h"
#include "survive_close.h"
#include "survive_fish.h"
#include "survive_horse.h"
#include "survive_play.h"
#include "survive_life.h"
#include "survive_pet.h"
#include "survive_milk.h"
#include "survive_ride.h"
#include "survive_sign.h"
#include "survive_vill.h"
#include "survive_world.h"
#include "terrain.h"
#include "use.h"
#include "water.h"
#include "xp.h"

static SurviveWorld *const s_sw = &g_survive_world; /* mp-: the drops, digging, lava, cracks (reset a world) */
static Creatures s_creatures; /* row 6-01: the animals */
static Monsters s_monsters;   /* row 6-02b: their tries and random numbers */
static SfxCue s_cue;          /* row 6-04c: footsteps, splashes, growls */
static bool s_started;
static void (*s_net_hit)(int animal); /* row 9-15: on a server (survive_net()) */
static bool (*s_net_use)(const SurviveParts *sp, int animal); /* mp-: L on an animal there */
/* The drops' (OPT-12: packed) and the cracks' vertices, in linear memory for the GPU, made
 * on first use (as hand.c's bits): with no memory nothing is drawn, but
 * mining and picking up still work. */
static PackedVertex *s_verts;     /* DROPPED_FACES_MAX faces */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
static MeshVertex *s_crack_verts; /* MESH_BLOCK_VERTS */
static FrameMem s_crack_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
/* The torch light of the block being dug, and the block it is for. */
static float s_crack_t;
static int s_crack_at[3];

static void start(void)
{
    if (s_started)
        return;
    dropped_init(&s_sw->dropped);
    mine_init(&s_sw->mine);
    creatures_init(&s_creatures);
    monsters_init(&s_monsters, 0x6D0E5u);
    s_monsters.cap = monsters_cap_for(n3ds_new()); /* PERF-2 */
    sfxcue_init(&s_cue, 0x50D5u);
    sound_init(); /* row 6-04b: false (no DSP firmware) leaves the game silent */
    s_started = true;
}

/* R held (or not) in a survival world: dig the block under the crosshair
 * and, when its time is up, break it and drop what it drops. False only if
 * a rebuild ran out of memory. */
static bool dig(const SurviveParts *sp, bool held, float dt)
{
    RayHit hit = { 0 };
    HandBroke broke;
    bool seen = held && hand_looked_at(sp->world, sp->cam, &hit);
    int b = seen ? world_get(sp->world, hit.x, hit.y, hit.z) : BLOCK_AIR;
    int tool = hotbar_block(sp->hotbar); /* row 5-08: tools dig faster */

    if (held)
        hand_dig();
    if (!mine_step(&s_sw->mine, held, seen, hit.x, hit.y, hit.z, b, tool, dt))
        return true;
    if (!hand_break(sp->world, sp->cam, &broke))
        return false;
    if (broke.block != BLOCK_AIR) /* row 6-04b */
        sound_play(SFX_BREAK_STONE + sfx_material(broke.block), 1.0f);
    use_mined(&s_sw->dropped, sp->world, sp->rules, sp->survival, sp->hotbar, &broke, tool);
    return true;
}

/* Row 6-01d: the animal under the crosshair, nearer than any block there:
 * its index, or -1. *f is the way the camera faces. */
static int animal_looked_at(const SurviveParts *sp, float f[3])
{
    RayHit hit = { 0 };
    float dist, block = hand_looked_at(sp->world, sp->cam, &hit) ? hit.dist : (float)RAY_REACH;
    int i;

    camera_forward(sp->cam, f);
    i = creature_ray(&s_creatures, sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2],
                     (float)RAY_REACH, &dist);
    return i >= 0 && dist <= block ? i : -1;
}

bool survive_hands(const SurviveParts *sp, uint32_t down, uint32_t held, float dt)
{
    HandBroke broke;
    bool placed, ok;
    float f[3];
    int animal, put[3];

    start();
    if (!build_view_frame(sp, dt)) /* row 9-12: the build tools */
        return false;
    hotbar_keys(sp->hotbar, down); /* row 7-13: PREVIOUS SLOT and NEXT SLOT */
    /* Row 6-06c: R on a boat or cart hits it, L gets in or puts one down. */
    if (!sp->chest->open && survive_ride_hands(sp, &s_sw->dropped, down, held))
        return sp->rules->mode != GAMEMODE_SURVIVAL || dig(sp, false, dt);
    animal = (held & KEY_R) ? animal_looked_at(sp, f) : -1;
    if (animal >= 0) { /* row 6-01d: R hits the animal, and digs nothing behind it */
        if (down & KEY_R) {
            const Creature *c = &s_creatures.c[animal];
            int kind = c->kind, sword = hotbar_block(sp->hotbar), got, xp, cue;
            float cx = c->x, cy = c->y + creature_height(kind) * 0.5f, cz = c->z;

            hand_dig();
            got = CREATURE_HIT_NONE;
            if (s_net_hit)
                s_net_hit(animal); /* the server's to hit */
            else
                got = use_hit(&s_sw->dropped, &s_creatures, sp->hotbar, sp->rules, animal, f[0], f[2]);
            if (got == CREATURE_HIT_KILLED && sp->rules->mode == GAMEMODE_SURVIVAL)
                xp_add(sp->survival, xp_for_kill(kind)); /* sto-: experience */
            if (got != CREATURE_HIT_NONE) { /* row 9-08: a sword's sweep */
                use_sweep(&s_sw->dropped, &s_creatures, sp->rules, sword, animal, sp->cam->x, sp->cam->y, sp->cam->z,
                          sp->player->on_ground, &xp);
                xp_add(sp->survival, xp);
            }
            cue = sfxcue_hit(kind, got); /* sq-: a squid has its own sounds and its ink */
            if (cue >= 0) sound_play(cue, 1.0f);
            if (sfxcue_hit_ink(kind, got))
                hand_ink(sp->world, cx, cy, cz);
        }
        if (sp->rules->mode == GAMEMODE_SURVIVAL && !dig(sp, false, dt))
            return false;
    } else if (sp->rules->mode == GAMEMODE_SURVIVAL) {
        if (!dig(sp, (held & KEY_R) != 0, dt))
            return false;
    } else if (down & KEY_R) { /* creative: at once, nothing drops */
        if (!hand_break(sp->world, sp->cam, &broke))
            return false;
        if (broke.block != BLOCK_AIR)
            sound_play(SFX_BREAK_STONE + sfx_material(broke.block), 1.0f);
        use_chest_broke(&s_sw->dropped, &sp->world->boxes, sp->rules, broke.x, broke.y, broke.z,
                        broke.block);
        use_broke(&s_sw->dropped, sp->rules, sp->world->seed, broke.x, broke.y, broke.z, broke.block,
                  broke.above, BLOCK_AIR); /* row 7-06: only counts it (no drops in creative) */
        sign_broke(&sp->world->signs, broke.x, broke.y, broke.z, broke.block);
    }
    if (!(down & KEY_L))
        return true;
    if (sp->chest->open) { /* row 5-09: L again shuts the chest */
        chest_close(sp->chest, &sp->world->boxes);
        return true;
    }
    if (s_net_use ? s_net_use(sp, animal_looked_at(sp, f)) /* mp-: the server's say */
                  : survive_vill_use(sp, animal_looked_at(sp, f)) || survive_pet_use(sp, animal_looked_at(sp, f)) ||
                  survive_breed_use(sp, &s_sw->dropped, animal_looked_at(sp, f)) || survive_horse_use(sp, animal_looked_at(sp, f)))
        return true; /* vil-: a trade panel; pets-: tames, sits; ITM-6: milks a cow */
    if (survive_fish_reels_first(sp)) /* fxi-: a cast bobber reels in before a door or chest */
        return survive_fish_use(sp, &s_sw->dropped);
    { /* row 5-09: L on a crafting table or a chest opens it */
        RayHit hit = { 0 };
        int at = hand_looked_at(sp->world, sp->cam, &hit) ? world_get(sp->world, hit.x, hit.y, hit.z)
                                                          : BLOCK_AIR;

        if (block_is_bed(at)) { /* row 5-10: L on a bed: the player's bed, and sleep if night */
            bed_use_in(sp->world->dim, sp->survival, sp->daytime, hit.x, hit.y, hit.z);
            return true;
        }
        if (block_is_door(at) || shape_opens(at) || block_circ_usable(at)) { /* row 5-10: L on a door (shp-: trapdoor, gate; circ-) */
            sound_play(at == BLOCK_NOTE_BLOCK ? -1 : block_circ_usable(at) ? SFX_PLACE : SFX_DOOR, 0.9f); /* BUILD-6: a note its own */
            return hand_door(sp->world, sp->player, hit.x, hit.y, hit.z);
        }
        if (block_is_sign(at)) { /* row 7-10: L on a sign: the keyboard, to change its words */
            survive_sign_edit(sp, hit.x, hit.y, hit.z);
            return true;
        }
        if (use_open(sp->craft, sp->bag, sp->rules, at, hit.x, hit.y, hit.z) ||
            loot_open_chest(sp->world, sp->chest, sp->craft, sp->hotbar, sp->bag, sp->rules, at, hit.x, hit.y,
                            hit.z)) { /* WORLD-4: a made chest is filled as it first opens */
            chest_join(sp->chest, &sp->world->boxes, sp->world); /* sto-: a double chest */
            return true;
        }
        if (at != BLOCK_AIR) { /* row 6-03b: a hoe tills, seeds plant */
            int done = use_farm(sp->world, sp->hotbar, sp->rules, hit.x, hit.y, hit.z);

            if (done != FARM_NONE) {
                sound_play(SFX_STEP_SOFT, 1.0f);
                return hand_farm(sp->world, hit.x, done == FARM_PLANTED ? hit.y + 1 : hit.y, hit.z);
            }
        }
    }
    if (survive_fish_use(sp, &s_sw->dropped)) /* sto-: the fishing rod casts or reels in */
        return true;
    if (survive_bucket_use(sp, &s_sw->dropped, &ok)) /* bkt- group: a bucket takes up or pours */
        return ok;
    if (survive_bottle_use(sp, &s_sw->dropped)) /* ITM-20: a glass bottle fills at water */
        return true;
    if (survive_play_use(sp, s_net_hit != NULL)) /* PLAY-1: armor goes on; PLAY-2: the bow shoots */
        return true;
    if (use_food(sp->hotbar, sp->survival, sp->rules)) {
        sound_play(SFX_EAT, 0.8f);
    } else {
        int b = hotbar_block(sp->hotbar);

        if (!hand_place(sp->world, sp->cam, sp->player, b, &placed, put))
            return false;
        if (placed) {
            use_placed(sp->hotbar, sp->rules);
            sound_play(SFX_PLACE, 0.8f);
            if (block_is_sign(b)) { /* row 7-10: a new sign, blank, and the keyboard for it */
                sign_broke(&sp->world->signs, put[0], put[1], put[2], b);
                survive_sign_edit(sp, put[0], put[1], put[2]);
            }
        }
    }
    return true;
}

void survive_step(const SurviveParts *sp, float dt)
{
    /* Row 5-10: a ladder breaks a fall as water does. */
    bool swim = player_in_water(sp->world, sp->player, NULL);
    bool wet = swim || player_on_ladder(sp->world, sp->player);

    int health = sp->survival->health; /* row 6-04b: a drop is the hurt sound */

    start();
    survive_close_far(sp); /* row 5-09, sto-: walked away from a table, chest or furnace */
    survive_fish_step(sp, dt); /* sto-: the bobber */
    survive_play_step(sp, dt); /* PLAY-2: the arrows */
    survival_step(sp->survival, sp->rules, sp->player->y, sp->player->on_ground, wet, dt);
    survival_breathe(sp->survival, sp->rules, player_head_in_water(sp->world, sp->player), dt); /* PLAY-4 */
    survival_hurt(sp->survival, sp->rules, /* cav- group: lava burns */
                  lava_burn(&s_sw->lava_wait, lava_touching(sp->world, sp->player), dt));
    if (!s_net_hit) /* row 9-15: on a server these are its */
        survive_life(sp, &s_sw->dropped, &s_creatures, &s_monsters, dt);
    survive_ride_step(sp, dt); /* row 6-06c */
    sound_music(); /* row 6-05 */
    { /* row 6-04c: footsteps by what is underfoot, a splash into water, growls */
        const Player *p = sp->player;
        SfxPlay play[2];
        bool riding = survive_riding(); /* row 6-06c: no footsteps in a boat or cart */
        int i, n = sfxcue_walk(&s_cue, p->x, p->z, p->on_ground && !riding, swim && !riding,
                               world_get(sp->world, (int)floorf(p->x), (int)floorf(p->y - 0.05f),
                                         (int)floorf(p->z)),
                               play);

        for (i = 0; i < n; i++) {
            sound_play(play[i].id, play[i].volume);
            if (play[i].id == SFX_SPLASH) /* overnight 11-30: water: drops fly */
                hand_splash(sp->world, p->x, floorf(p->y) + water_height(world_get(sp->world,
                            (int)floorf(p->x), (int)floorf(p->y), (int)floorf(p->z))), p->z);
        }
        if (sfxcue_growl(&s_cue, &s_creatures, p->x, p->y, p->z, dt, play))
            sound_play(play[0].id, play[0].volume);
    }
    if (sp->rules->mode == GAMEMODE_SURVIVAL && !survival_dead(sp->survival) && !s_net_hit &&
        dropped_pickup(&s_sw->dropped, sp->hotbar, sp->bag, sp->player->x, sp->player->y,
                       sp->player->z) > 0)
        sound_play(SFX_POP, 0.5f);
    if (sp->survival->health < health)
        sound_play(SFX_HURT, 1.0f);
    { /* row 7-07: achievements, by this frame's stats; a new one's banner chimes */
        const Rides *r = survive_rides();
        AchieveFrame f = { sp->rules->mode == GAMEMODE_SURVIVAL, !survival_dead(sp->survival),
                           *sp->daytime, r->riding >= 0 ? r->vs.v[r->riding].kind : -1 };

        achieve_step(achieve_live(), stats_live(), &f, dt);
        if (achieve_chime(achieve_live()))
            sound_play(SFX_POP, 1.0f);
    }
}

bool survive_respawn_spilled(const SurviveParts *sp, int view)
{
    int sx = 0, sz = 0;

    start();
    mine_init(&s_sw->mine);
    survive_knock_clear(); /* the push is not carried over a death */
    survive_ride_respawn(); /* row 6-06c */
    stats_live()->placed = false; /* row 7-06: the way to the spawn is not walked */
    if (sp->survival->bed && /* row 5-10: beside the player's bed, if it still stands */
        !meshes_stream(sp->world, block_to_chunk(sp->survival->bed_x),
                       block_to_chunk(sp->survival->bed_z), view, MESHES_ALL))
        return false;
    if (!bed_spawn(sp->survival, sp->world, sp->player)) {
        terrain_find_spawn(sp->world->seed, &sx, &sz); /* (0, 0) if none */
        if (!meshes_stream(sp->world, block_to_chunk(sx), block_to_chunk(sz), view, MESHES_ALL))
            return false;
        player_spawn(sp->player, sp->world, sx, sz);
    }
    use_respawn(sp->hotbar, sp->bag, sp->survival, sp->rules, sp->player->y);
    return true;
}

/* The torch light for the cracks: worked out once for each block dug. */
static float crack_light(const World *w)
{
    if (!s_sw->crack_lit || s_sw->mine.x != s_crack_at[0] || s_sw->mine.y != s_crack_at[1] ||
        s_sw->mine.z != s_crack_at[2]) {
        s_crack_t = light_world_t(w, s_sw->mine.x, s_sw->mine.y, s_sw->mine.z); /* overnight 11-30: torch and sky */
        s_crack_at[0] = s_sw->mine.x;
        s_crack_at[1] = s_sw->mine.y;
        s_crack_at[2] = s_sw->mine.z;
        s_sw->crack_lit = true;
    }
    return s_crack_t;
}

void survive_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    int i, n;

    start();
    survive_ride_draw(sp, mvp); /* row 6-06c */
    survive_sign_draw(sp, mvp);  /* row 7-10 */
    build_view_draw(sp, mvp);    /* row 9-12 */
    survive_fish_draw(sp, mvp);  /* sto- */
    survive_play_draw(sp, mvp);  /* PLAY-2 */
    creature_draw(&s_creatures, sp->cam, mvp); /* OPT-5 */
    blob_shadows_draw(&s_creatures, sp->world, sp->cam, mvp); /* LIGHT-12 */
    s_verts = gpu_frame_mem(&s_verts_mem, DROPPED_FACES_MAX * MESH_QUAD_VERTS * sizeof *s_verts);
    for (i = n = 0; s_verts && i < PACK_SPOTS; i++) {
        PackedVertex *v = s_verts + n * MESH_QUAD_VERTS;
        PackSpot s;
        int f;

        pack_spot(&s, sp->cam->x, sp->cam->y, sp->cam->z, i);
        f = dropped_pack(&s_sw->dropped, sp->cam, &s, v);
        gpu_draw_spot(v, f, &s, mvp);
        n += f;
    }
    if (n > 0) /* only the vertices written this frame */
        GSPGPU_FlushDataCache(s_verts, n * MESH_QUAD_VERTS * sizeof *s_verts);
    if (mine_stage(&s_sw->mine) < 0)
        return;
    s_crack_verts = gpu_frame_mem(&s_crack_verts_mem, MESH_BLOCK_VERTS * sizeof *s_crack_verts);
    n = s_crack_verts ? mine_crack_build(&s_sw->mine, crack_light(sp->world), s_crack_verts) : 0;
    if (n > 0) {
        GSPGPU_FlushDataCache(s_crack_verts, n * sizeof *s_crack_verts);
        gpu_draw(s_crack_verts, n, mvp);
    }
}

void survive_exit(void)
{
    sound_exit();
    survive_knock_clear(); /* a new world starts still */
    survive_ride_exit();
    survive_sign_exit();
    build_view_exit();
    survive_fish_exit();
    survive_play_exit();
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
    gpu_frame_mem_free(&s_crack_verts_mem);
    s_crack_verts = NULL;
    creature_draw_exit();
}

Dropped *survive_drops(void)
{
    start();
    return &s_sw->dropped;
}

void survive_net(void (*hit)(int animal), bool (*use)(const SurviveParts *sp, int animal))
{
    s_net_hit = hit;
    s_net_use = use;
}

Creatures *survive_animals(void)
{
    start(); /* so a world's animals read in are not cleared after */
    return &s_creatures;
}
