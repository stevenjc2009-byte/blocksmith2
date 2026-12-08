#include "use.h"

#include "achieve.h"
#include "blk.h"
#include "boss.h"
#include "breed.h"
#include "crops.h"
#include "block.h"
#include "dim.h"
#include "dim_crop.h"
#include "dye.h"
#include "enchant.h"
#include "farm.h"
#include "item.h"
#include "item_more.h"
#include "mech.h"
#include "potion.h"
#include "melon.h"
#include "mine.h"
#include "monster.h"
#include "sapling.h"
#include "ench_play.h"
#include "shape.h"
#include "shears.h"
#include "wild.h"
#include "silk.h"
#include "snow.h"
#include "stats.h"
#include "tool.h"
#include "xp.h"

/* Pop n of id from the middle of cell (x, y, z): a drop's foot half its
 * size under the middle. */
static int pop(Dropped *d, int x, int y, int z, int id, int n)
{
    if (id == BLOCK_AIR)
        return 0;
    dropped_pop(d, (float)x + 0.5f, (float)y + 0.5f - DROPPED_SIZE * 0.5f, (float)z + 0.5f, id,
                n);
    return 1;
}

/* Row 6-03: the seeds block at (x, y, z) drops besides (farm.h). */
static int seeds(Dropped *d, uint32_t seed, int x, int y, int z, int block)
{
    int n = farm_seeds(seed, x, y, z, block);

    return n > 0 ? pop(d, x, y, z, ITEM_SEEDS, n) : 0;
}

/* use_broke(), block dropping n of drop if tool takes it (fxs-). */
static int broke(Dropped *d, const GameRules *r, uint32_t seed, int x, int y, int z, int block, int drop,
                 int n, int above, int tool)
{
    int made = 0, cut = shears_drop(block, tool); /* ITM-1: shears take it whole */
    bool silk = (silk_works(block, tool) || cut != BLOCK_AIR) && drop == item_drop_of(block); /* not a double slab's two slabs */

    if (block != BLOCK_AIR)
        stats_bump(STATS_BROKEN, 1); /* row 7-06: in either mode */
    achieve_broke(achieve_live(), block); /* row 7-07: survival worlds only (achieve.h) */
    if (r->mode != GAMEMODE_SURVIVAL || block == BLOCK_AIR)
        return 0;
    if (tool_sword_web(block, tool)) /* swd-: a cobweb's string */
        drop = ITEM_STRING;
    if (!silk && item_flint_drops(seed, x, y, z, block)) /* PLAY-2: gravel breaks to flint now and then */
        drop = ITEM_FLINT;
    if (!silk && dim_crop_seed_drop(seed, x, y, z, block)) /* DIM-17: ash breaks to ember seeds now and then */
        drop = dim_crop_seed_drop(seed, x, y, z, block);
    n = silk ? n : ench_fortune_count(tool, block, n, seed, x, y, z); /* PLAY-9 */
    if (tool_harvests(block, tool))
        made += pop(d, x, y, z, cut != BLOCK_AIR ? cut : silk ? silk_drop_of(block) : drop, silk && block_is_ore(block) ? 1 : n); /* dye-: one lapis ore */
    if (!silk && item_apple_drops(seed, x, y, z, block)) /* Silk Touch takes a leaf whole: no apple, no sapling */
        made += pop(d, x, y, z, ITEM_APPLE, 1);
    if (!silk && sapling_drops(seed, x, y, z, block)) /* blk- */
        made += pop(d, x, y, z, blk_sapling_of(block), 1);
    made += pop(d, x, y + 1, z, item_drop_of(above), crop_drop_count(seed, x, y + 1, z, above)); /* PLAY-7 */
    made += silk ? 0 : seeds(d, seed, x, y, z, block);
    made += seeds(d, seed, x, y + 1, z, above);
    if (block == BLOCK_MELON && tool_harvests(block, tool)) /* mel-: seeds with the slices */
        made += pop(d, x, y, z, ITEM_MELON_SEEDS, melon_seed_count(seed, x, y, z));
    return made;
}

int use_broke(Dropped *d, const GameRules *r, uint32_t seed, int x, int y, int z, int block,
              int above, int tool)
{
    return broke(d, r, seed, x, y, z, block, item_drop_of(block),
                 block == BLOCK_MELON ? melon_slices(seed, x, y, z) /* mel-, dye-; PLAY-7: ripe carrots, potatoes */
                 : crop_drop_count(seed, x, y, z, block) > 1 ? crop_drop_count(seed, x, y, z, block) : dye_drop_count(seed, x, y, z, block),
                 above, tool);
}

/* DIM-17: a shifted crop broken (dim_crop.h): ripe, its yield and its
 * seeds (as many as wheat's); young, its seed back. */
static int shifted(Dropped *d, const GameRules *r, uint32_t seed, int x, int y, int z, int block, int row)
{
    const DimInfo *di = dim_info(row);

    stats_bump(STATS_BROKEN, 1);
    achieve_broke(achieve_live(), block);
    if (r->mode != GAMEMODE_SURVIVAL)
        return 0;
    if (block != BLOCK_WHEAT_RIPE)
        return pop(d, x, y, z, di->crop_seed, 1);
    return pop(d, x, y, z, di->crop_yield, 1) + pop(d, x, y, z, di->crop_seed, farm_seeds(seed, x, y, z, block));
}

int use_broke_cell(Dropped *d, const GameRules *r, uint32_t seed, int x, int y, int z, int block,
                   int state, int above, int tool)
{
    int slab = (state & SHAPE_DOUBLE) ? shape_slab_of(block) : -1;

    if (dim_crop_of(block, state) > 0)
        return shifted(d, r, seed, x, y, z, block, dim_crop_of(block, state));
    if (block == BLOCK_SNOW_LAYER) /* WORLD-3: a ball for each layer */
        return broke(d, r, seed, x, y, z, block, ITEM_SNOWBALL, snow_layers(block, state), above, tool);
    if (slab < 0)
        return use_broke(d, r, seed, x, y, z, block, above, tool);
    return broke(d, r, seed, x, y, z, block, item_drop_of(slab), 2, above, tool);
}

int use_broke_xp(Survival *s, const GameRules *r, int block, int tool)
{
    int n = xp_for_block(block);

    if (r->mode != GAMEMODE_SURVIVAL || n <= 0 || !tool_harvests(block, tool) || ench_kind(tool) == ENCH_SILK_TOUCH)
        return 0; /* Silk Touch takes the ore whole: no experience (as Minecraft's) */
    xp_add(s, n);
    return n;
}

int use_hung(Dropped *d, const GameRules *r, int x, int y, int z, int hung)
{
    int made = 0, f;

    if (r->mode != GAMEMODE_SURVIVAL)
        return 0;
    for (f = 0; f < FACE_COUNT; f++) {
        if (hung & (1 << f))
            made += pop(d, x + block_face_dx(f), y, z + block_face_dz(f), BLOCK_LADDER, 1);
        if (hung & (1 << (f + WORLD_HUNG_COCOA))) /* dye-: a cocoa pod's beans */
            made += pop(d, x + block_face_dx(f), y, z + block_face_dz(f), ITEM_COCOA_BEANS,
                        (hung & (1 << (f + WORLD_HUNG_RIPE))) ? DYE_COCOA_BEANS : 1); /* cocoa-: a young pod, one */
    }
    return made;
}

void use_wore(Hotbar *hb, const GameRules *r, int block)
{
    int id = hotbar_block(hb), n = tool_kind(id) == TOOL_SWORD ? TOOL_SWORD_BLOCK_WEAR : 1; /* swd- */

    /* sto-: a fishing rod (no kind) wears only by fishing; Unbreaking may spare a use (swd-: each one) */
    if (r->mode == GAMEMODE_SURVIVAL && tool_is(id) && (tool_kind(id) != TOOL_NONE || shears_drop(block, id) != BLOCK_AIR) && /* ITM-1 */
        mine_time(block) > 0.0f)
        for (; n > 0 && hotbar_block(hb) == id; n--)
            if (ench_wears(id))
                hotbar_take(hb);
}

bool use_open(Craft *c, Bag *bag, const GameRules *r, int block, int x, int y, int z)
{
    if (r->mode != GAMEMODE_SURVIVAL || block != BLOCK_CRAFTING_TABLE)
        return false;
    craft_open_table(c, bag, x, y, z);
    return true;
}

bool use_open_chest(Chest *ch, Boxes *bs, Craft *c, Hotbar *hb, Bag *bag, const GameRules *r,
                    int block, int x, int y, int z)
{
    if (r->mode != GAMEMODE_SURVIVAL || !block_holds(block))
        return false;
    craft_close(c, hb, bag); /* only one open at a time */
    bag->open = false;
    bag->held = BAG_NONE;
    chest_close(ch, bs);
    if (chest_open(ch, bs, x, y, z)) {
        ch->oven = block_is_furnace(block); /* its screen a furnace's (furnace_ui.h) */
        ch->barrel = block == BLOCK_BARREL; /* sto- */
        ch->table = block == BLOCK_ENCHANT_TABLE;
        ch->anvil = block == BLOCK_ANVIL; /* PLAY-9 */
        ch->other = block == BLOCK_HOPPER || block == BLOCK_DROPPER ? block : 0; /* BUILD-6 */
        ch->brew = block == BLOCK_BREWING_STAND; /* PLAY-8 */
    }
    return true;
}

int use_chest_broke(Dropped *d, Boxes *bs, const GameRules *r, int x, int y, int z, int block)
{
    Box *b = block_holds(block) || block == BLOCK_ITEM_FRAME ? box_at(bs, x, y, z) : NULL; /* BUILD-4: a frame's thing */
    int s, made = 0;

    if (b == NULL)
        return 0;
    if (r->mode == GAMEMODE_SURVIVAL)
        for (s = 0; s < BOX_SLOTS; s++)
            made += pop(d, x, y, z, b->block[s], b->count[s]);
    box_free(b);
    return made;
}

bool use_food(Hotbar *hb, Survival *s, const GameRules *r)
{
    int id = hotbar_block(hb), food = item_food(id), heal = item_more_heal(id), left;
    bool ate;

    if (food <= 0)
        return false;
    food = mech_food(mech_live(), id, food); /* MECH-13: the same again fills less, a mix more */
    ate = r->mode == GAMEMODE_SURVIVAL && survival_eat(s, food);
    if (r->mode == GAMEMODE_SURVIVAL && heal > 0 && !survival_dead(s) && s->health < SURVIVAL_MAX) {
        s->health = s->health + heal < SURVIVAL_MAX ? s->health + heal : SURVIVAL_MAX; /* ITM-7: even at a full food bar */
        ate = true;
    }
    if (ate) {
        mech_ate(mech_live(), id); /* MECH-13, MECH-14 */
        hotbar_take(hb);
        left = item_more_eaten(id);
        if (left != BLOCK_AIR && hb->count[hb->chosen] <= 0) { /* ITM-6: the pail stays */
            hb->block[hb->chosen] = (uint16_t)left;
            hb->count[hb->chosen] = 1;
        }
        stats_bump(STATS_EATEN, 1); /* row 7-06 */
    }
    return true;
}

int use_farm(World *w, Hotbar *hb, const GameRules *r, int x, int y, int z)
{
    int done = farm_use(w, hotbar_block(hb), x, y, z);

    if (done == FARM_PLANTED) /* row 7-07 */
        achieve_earn(achieve_live(), ACHIEVE_PLANT);
    if (done != FARM_NONE && r->mode == GAMEMODE_SURVIVAL && ench_wears(hotbar_block(hb)))
        hotbar_take(hb); /* a hoe's use (sto-: Unbreaking may spare it), or the seed */
    return done;
}

/* Creature i took a hit that landed (got, creature_hit_half()'s answer):
 * a kill counts in the stats in either mode, and in a survival world drops
 * its meat (row 9-08: shared by use_hit() and use_sweep()). */
static void settle(Dropped *d, Creatures *cs, const GameRules *r, int i, int got, int weapon)
{
    const Creature *c = &cs->c[i];

    if (got != CREATURE_HIT_KILLED) /* row 7-06, in either mode */
        return;
    stats_bump(monster_is(c->kind) ? STATS_MONSTERS : STATS_ANIMALS, 1);
    boss_killed(d, c, r); /* PLAY-10: the brute's heart and its achievement */
    if (r->mode == GAMEMODE_SURVIVAL && !breed_baby(c)) { /* PLAY-6: a baby drops nothing */
        int extra = breed_extra_count(c, c->rng); /* itm-: wool (PLAY-6: its colour), leather */
        int egg, egg_id;

        dropped_pop(d, c->x, c->y + creature_height(c->kind) * 0.5f, c->z, creature_meat(c->kind),
                    creature_meat_count(c->rng) + ench_looting_extra(weapon, c->rng >> 8)); /* PLAY-9 */
        if (extra > 0)
            dropped_pop(d, c->x, c->y + creature_height(c->kind) * 0.5f, c->z, breed_extra(c),
                        extra);
        egg_id = item_more_drop(c->kind, c->rng, &egg); /* ITM-10 */
        if (egg > 0)
            dropped_pop(d, c->x, c->y + creature_height(c->kind) * 0.5f, c->z, egg_id, egg);
        if (horse_saddle_drop(c) != BLOCK_AIR) /* WORLD-5 */
            dropped_pop(d, c->x, c->y + creature_height(c->kind) * 0.5f, c->z, horse_saddle_drop(c), 1);
    }
}

int use_hit(Dropped *d, Creatures *cs, Hotbar *hb, const GameRules *r, int i, float dx, float dz)
{
    int weapon = hotbar_block(hb);
    int bonus = mech_live()->falling ? MECH_FALL_BONUS : 0; /* MECH-4: a hit from a fall does more */
    int got = creature_hit_half(cs, i, creature_damage_half(weapon) + bonus, dx, dz);

    if (got == CREATURE_HIT_NONE)
        return got;
    mech_exert(mech_live(), MECH_FIGHT_S); /* MECH-2 */
    if (r->mode == GAMEMODE_SURVIVAL && tool_is(hotbar_block(hb)) && tool_kind(hotbar_block(hb)) != TOOL_NONE && /* fxi-: a rod hits as a hand */
        ench_wears(hotbar_block(hb))) /* sto-: Unbreaking */
        hotbar_take(hb);
    if (got == CREATURE_HIT_HURT && ench_knockback(weapon) > 0.0f) { /* PLAY-9: Knockback */
        Creature *c = &cs->c[i];
        float k = 1.0f + ench_knockback(weapon);

        c->vx *= k;
        c->vz *= k;
    }
    settle(d, cs, r, i, got, weapon);
    return got;
}

int use_shot(Dropped *d, Creatures *cs, const GameRules *r, int i, int half, float dx, float dz)
{
    int got = creature_hit_half(cs, i, half, dx, dz);

    if (got != CREATURE_HIT_NONE)
        settle(d, cs, r, i, got, BLOCK_AIR);
    return got;
}

int use_sweep(Dropped *d, Creatures *cs, const GameRules *r, int sword, int target, float ex, float ey,
              float ez, bool grounded, int *xp)
{
    const Creature *t;
    int j, hits = 0;

    if (xp != NULL)
        *xp = 0;
    if (!grounded || tool_kind(sword) != TOOL_SWORD || target < 0 || target >= CREATURE_MAX)
        return 0;
    t = &cs->c[target];
    for (j = 0; j < CREATURE_MAX; j++) {
        Creature *c = &cs->c[j];
        float dx = c->x - t->x, dz = c->z - t->z, rx = c->x - ex, ry = c->y + creature_height(c->kind) * 0.5f - ey,
              rz = c->z - ez;
        int got;

        if (j == target || !c->live || dx * dx + dz * dz > USE_SWEEP_RADIUS * USE_SWEEP_RADIUS ||
            c->y > t->y + creature_height(t->kind) + USE_SWEEP_UP || c->y + creature_height(c->kind) < t->y - USE_SWEEP_UP ||
            rx * rx + ry * ry + rz * rz > USE_SWEEP_REACH * USE_SWEEP_REACH)
            continue;
        got = creature_hit_half(cs, j, USE_SWEEP_HALF, rx, rz);
        if (got == CREATURE_HIT_NONE)
            continue;
        hits++;
        settle(d, cs, r, j, got, sword);
        if (got == CREATURE_HIT_KILLED && r->mode == GAMEMODE_SURVIVAL && xp != NULL)
            *xp += xp_for_kill(c->kind);
    }
    return hits;
}

void use_placed(Hotbar *hb, const GameRules *r)
{
    stats_bump(STATS_PLACED, 1); /* row 7-06: in either mode */
    achieve_placed(achieve_live(), hotbar_block(hb)); /* row 7-07 */
    if (r->mode == GAMEMODE_SURVIVAL)
        hotbar_take(hb);
}

void use_spill(Dropped *d, const Hotbar *hb, const Bag *bag, const GameRules *r, float x,
               float y, float z)
{
    int s;

    if (r->mode != GAMEMODE_SURVIVAL || r->death != DEATH_NORMAL)
        return;
    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb->block[s] != BLOCK_AIR)
            dropped_pop(d, x, y, z, hb->block[s], hb->count[s]);
    for (s = 0; s < BAG_SLOTS; s++)
        if (bag->block[s] != BLOCK_AIR)
            dropped_pop(d, x, y, z, bag->block[s], bag->count[s]);
}

void use_grid_death(Dropped *d, Craft *c, Hotbar *hb, Bag *bag, const GameRules *r, float x,
                    float y, float z)
{
    int i;

    craft_close(c, hb, bag);
    if (r->mode != GAMEMODE_SURVIVAL || r->death != DEATH_NORMAL)
        return;
    for (i = 0; i < CRAFT_CELLS; i++)
        if (c->cell[i] != BLOCK_AIR) {
            dropped_pop(d, x, y, z, c->cell[i], c->count[i]);
            c->cell[i] = BLOCK_AIR;
            c->count[i] = 0;
        }
}

void use_respawn(Hotbar *hb, Bag *bag, Survival *s, const GameRules *r, float y)
{
    if (r->death == DEATH_NORMAL)
        item_lose_all(hb, bag);
    survival_respawn(s, y);
    mech_respawned(mech_live()); /* MECH-30 */
    potion_clear(potion_live()); /* PLAY-8: a death ends every potion */
    if (r->death == DEATH_NORMAL)
        s->xp_level = s->xp_points = 0; /* sto-: and the experience */
}

void use_new_world(Hotbar *hb, Bag *bag, const GameRules *r)
{
    if (r->mode == GAMEMODE_SURVIVAL)
        item_lose_all(hb, bag);
}

int use_stalk(Dropped *d, const GameRules *r, int x, int y, int z, int n)
{
    if (r->mode != GAMEMODE_SURVIVAL || n <= 0)
        return 0;
    dropped_pop(d, (float)x + 0.5f, (float)y + 0.5f - DROPPED_SIZE * 0.5f, (float)z + 0.5f,
                BLOCK_SUGAR_CANE, n); /* itm-: the pieces over a broken one, one each */
    return 1;
}
