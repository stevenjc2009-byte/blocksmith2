#include <3ds.h>
#include <math.h>

#include "achieve.h"
#include "bed.h"
#include "block.h"
#include "chest_pair.h"
#include "chunk.h"
#include "creature.h"
#include "creature_mesh.h"
#include "creature_squid.h"
#include "dropped.h"
#include "farm.h"
#include "furnace.h"
#include "gpu.h"
#include "hand.h"
#include "lava.h"
#include "light.h"
#include "meshes.h"
#include "mine.h"
#include "monster.h"
#include "sfx.h"
#include "sfxcue.h"
#include "shape.h"
#include "sound.h"
#include "sky.h"
#include "stats.h"
#include "survive.h"
#include "survive_bucket.h"
#include "survive_fish.h"
#include "survive_ride.h"
#include "survive_sign.h"
#include "terrain.h"
#include "use.h"
#include "water.h"
#include "xp.h"

static Dropped s_dropped;
static Mine s_mine;
static Creatures s_creatures; /* row 6-01: the animals */
static Monsters s_monsters;   /* row 6-02b: their tries and random numbers */
static SfxCue s_cue;          /* row 6-04c: footsteps, splashes, growls */
static float s_lava_wait;     /* cav- group: to lava's next burn (lava.h) */
static MeshVertex *s_animal_verts; /* CREATURES_VERTS_MAX, linear memory, made on first use */
static bool s_started;
/* The drops' and the cracks' vertices, in linear memory for the GPU, made
 * on first use (as hand.c's bits): with no memory nothing is drawn, but
 * mining and picking up still work. */
static MeshVertex *s_verts; /* DROPPED_VERTS_MAX + MESH_BLOCK_VERTS */
/* The torch light of the block being dug, and the block it is for. */
static float s_crack_t;
static int s_crack_at[3];
static bool s_crack_lit;

static void start(void)
{
    if (s_started)
        return;
    dropped_init(&s_dropped);
    mine_init(&s_mine);
    creatures_init(&s_creatures);
    monsters_init(&s_monsters, 0x6D0E5u);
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
    if (!mine_step(&s_mine, held, seen, hit.x, hit.y, hit.z, b, tool, dt))
        return true;
    if (!hand_break(sp->world, sp->cam, &broke))
        return false;
    if (broke.block != BLOCK_AIR) /* row 6-04b */
        sound_play(SFX_BREAK_STONE + sfx_material(broke.block), 1.0f);
    use_broke_cell(&s_dropped, sp->rules, sp->world->seed, broke.x, broke.y, broke.z, broke.block,
                   broke.state, broke.above, tool); /* fxs-: a double slab */
    use_broke_xp(sp->survival, sp->rules, broke.block, tool); /* fxi-: ores give experience */
    use_hung(&s_dropped, sp->rules, broke.x, broke.y, broke.z, broke.hung); /* row 5-10 */
    use_stalk(&s_dropped, sp->rules, broke.x, broke.y + 2, broke.z, broke.above_n - 1); /* itm-: cane */
    use_chest_broke(&s_dropped, &sp->world->boxes, sp->rules, broke.x, broke.y, broke.z,
                    broke.block); /* row 5-09: what it held drops */
    sign_broke(&sp->world->signs, broke.x, broke.y, broke.z, broke.block); /* row 7-10: its words go */
    use_wore(sp->hotbar, sp->rules, broke.block);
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
    hotbar_keys(sp->hotbar, down); /* row 7-13: PREVIOUS SLOT and NEXT SLOT */
    /* Row 6-06c: R on a boat or cart hits it, L gets in or puts one down. */
    if (!sp->chest->open && survive_ride_hands(sp, &s_dropped, down, held))
        return sp->rules->mode != GAMEMODE_SURVIVAL || dig(sp, false, dt);
    animal = (held & KEY_R) ? animal_looked_at(sp, f) : -1;
    if (animal >= 0) { /* row 6-01d: R hits the animal, and digs nothing behind it */
        if (down & KEY_R) {
            int kind = s_creatures.c[animal].kind, sword = hotbar_block(sp->hotbar), got, xp;

            hand_dig();
            got = use_hit(&s_dropped, &s_creatures, sp->hotbar, sp->rules, animal, f[0], f[2]);
            if (got == CREATURE_HIT_KILLED && sp->rules->mode == GAMEMODE_SURVIVAL)
                xp_add(sp->survival, xp_for_kill(kind)); /* sto-: experience */
            if (got != CREATURE_HIT_NONE) { /* row 9-08: a sword's sweep */
                use_sweep(&s_dropped, &s_creatures, sp->rules, sword, animal, sp->cam->x, sp->cam->y, sp->cam->z,
                          sp->player->on_ground, &xp);
                xp_add(sp->survival, xp);
            }
            sound_play(SFX_HIT, 1.0f);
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
        use_chest_broke(&s_dropped, &sp->world->boxes, sp->rules, broke.x, broke.y, broke.z,
                        broke.block);
        use_broke(&s_dropped, sp->rules, sp->world->seed, broke.x, broke.y, broke.z, broke.block,
                  broke.above, BLOCK_AIR); /* row 7-06: only counts it (no drops in creative) */
        sign_broke(&sp->world->signs, broke.x, broke.y, broke.z, broke.block);
    }
    if (!(down & KEY_L))
        return true;
    if (sp->chest->open) { /* row 5-09: L again shuts the chest */
        chest_close(sp->chest, &sp->world->boxes);
        return true;
    }
    if (survive_fish_reels_first(sp)) /* fxi-: a cast bobber reels in before a door or chest */
        return survive_fish_use(sp, &s_dropped);
    { /* row 5-09: L on a crafting table or a chest opens it */
        RayHit hit = { 0 };
        int at = hand_looked_at(sp->world, sp->cam, &hit) ? world_get(sp->world, hit.x, hit.y, hit.z)
                                                          : BLOCK_AIR;

        if (block_is_bed(at)) { /* row 5-10: L on a bed: the player's bed, and sleep if night */
            bed_use(sp->survival, sp->daytime, hit.x, hit.y, hit.z);
            return true;
        }
        if (block_is_door(at) || shape_opens(at)) { /* row 5-10: L on a door (shp-: trapdoor, gate) opens or shuts it */
            sound_play(SFX_DOOR, 0.9f);
            return hand_door(sp->world, sp->player, hit.x, hit.y, hit.z);
        }
        if (block_is_sign(at)) { /* row 7-10: L on a sign: the keyboard, to change its words */
            survive_sign_edit(sp, hit.x, hit.y, hit.z);
            return true;
        }
        if (use_open(sp->craft, sp->bag, sp->rules, at, hit.x, hit.y, hit.z) ||
            use_open_chest(sp->chest, &sp->world->boxes, sp->craft, sp->hotbar, sp->bag,
                           sp->rules, at, hit.x, hit.y, hit.z)) {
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
    if (survive_fish_use(sp, &s_dropped)) /* sto-: the fishing rod casts or reels in */
        return true;
    if (survive_bucket_use(sp, &s_dropped, &ok)) /* bkt- group: a bucket takes up or pours */
        return ok;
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

    const Craft *c = sp->craft;
    int health = sp->survival->health; /* row 6-04b: a drop is the hurt sound */

    start();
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
    furnace_tick(sp->world, (int)(dt * 1000.0f + 0.5f)); /* row 5-09: furnaces cook */
    survive_fish_step(sp, dt);                            /* sto-: the bobber */
    survival_step(sp->survival, sp->rules, sp->player->y, sp->player->on_ground, wet, dt);
    survival_hurt(sp->survival, sp->rules, /* cav- group: lava burns */
                  lava_burn(&s_lava_wait, lava_touching(sp->world, sp->player), dt));
    dropped_step(&s_dropped, sp->world, dt);
    creatures_watch(&s_creatures, sp->world); /* row 6-01: new land makes its animals */
    creature_squids_keep(&s_creatures, sp->world, sp->player->x, sp->player->z); /* sq-fix */
    { /* row 6-02b: monsters come in the dark and fade in the sun */
        SkyLook look;

        sky_look(*sp->daytime, &look);
        monsters_step(&s_monsters, &s_creatures, sp->world, sp->rules, sp->player->x, sp->player->y,
                      sp->player->z, look.light, dt);
        /* Row 6-02c: they chase the player and hit; a hit bumps them up. */
        if (survival_hurt(sp->survival, sp->rules,
                          monsters_hunt(&s_creatures, sp->rules, !survival_dead(sp->survival),
                                        sp->player->x, sp->player->y, sp->player->z, dt)) > 0 &&
            sp->player->on_ground)
            sp->player->vy = MONSTER_KNOCK_UP;
    }
    creatures_think(&s_creatures, sp->world, dt);
    creatures_step(&s_creatures, sp->world, dt);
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
    if (sp->rules->mode == GAMEMODE_SURVIVAL && !survival_dead(sp->survival) &&
        dropped_pickup(&s_dropped, sp->hotbar, sp->bag, sp->player->x, sp->player->y,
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

bool survive_respawn(const SurviveParts *sp, int view)
{
    int sx = 0, sz = 0;

    start();
    chest_close(sp->chest, &sp->world->boxes);
    use_grid_death(&s_dropped, sp->craft, sp->hotbar, sp->bag, sp->rules, sp->player->x,
                   sp->player->y, sp->player->z);
    use_spill(&s_dropped, sp->hotbar, sp->bag, sp->rules, sp->player->x, sp->player->y,
              sp->player->z); /* where the player died */
    mine_init(&s_mine);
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
    if (!s_crack_lit || s_mine.x != s_crack_at[0] || s_mine.y != s_crack_at[1] ||
        s_mine.z != s_crack_at[2]) {
        s_crack_t = light_world_t(w, s_mine.x, s_mine.y, s_mine.z); /* overnight 11-30: torch and sky */
        s_crack_at[0] = s_mine.x;
        s_crack_at[1] = s_mine.y;
        s_crack_at[2] = s_mine.z;
        s_crack_lit = true;
    }
    return s_crack_t;
}

void survive_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    int n;

    start();
    survive_ride_draw(sp, mvp); /* row 6-06c */
    survive_sign_draw(sp, mvp);  /* row 7-10 */
    survive_fish_draw(sp, mvp);  /* sto- */
    if (!s_animal_verts)
        s_animal_verts = linearAlloc(CREATURES_VERTS_MAX * sizeof *s_animal_verts);
    if (s_animal_verts) {
        n = creatures_build(&s_creatures, sp->cam, s_animal_verts);
        if (n > 0) {
            GSPGPU_FlushDataCache(s_animal_verts, n * sizeof *s_animal_verts);
            gpu_draw(s_animal_verts, n, mvp);
        }
    }
    if (!s_verts)
        s_verts = linearAlloc((DROPPED_VERTS_MAX + MESH_BLOCK_VERTS) * sizeof *s_verts);
    if (!s_verts)
        return;
    n = dropped_build(&s_dropped, sp->cam, s_verts);
    if (mine_stage(&s_mine) >= 0)
        n += mine_crack_build(&s_mine, crack_light(sp->world), s_verts + n);
    if (n > 0) { /* only the vertices written this frame */
        GSPGPU_FlushDataCache(s_verts, n * sizeof *s_verts);
        gpu_draw(s_verts, n, mvp);
    }
}

void survive_exit(void)
{
    sound_exit();
    survive_ride_exit();
    survive_sign_exit();
    survive_fish_exit();
    if (s_verts)
        linearFree(s_verts);
    s_verts = NULL;
    if (s_animal_verts)
        linearFree(s_animal_verts);
    s_animal_verts = NULL;
}

Creatures *survive_animals(void)
{
    start(); /* so a world's animals read in are not cleared after */
    return &s_creatures;
}
