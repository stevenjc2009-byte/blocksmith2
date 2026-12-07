#include "achieve.h"

#include <stdio.h>
#include <string.h>

#include "bed.h"
#include "block.h"
#include "item.h"
#include "sky.h"
#include "tool.h"
#include "vehicle.h"

/* The world's achievements (achieve.h, row 7-07). */

static Achieve s_live = { .banner = ACHIEVE_NONE }; /* none until a world's file is read in */

static const char *const s_names[ACHIEVE_COUNT] = {
    "GETTING WOOD",  "BENCHMARK",      "TIME TO MINE", "GETTING AN UPGRADE", "HOT TOPIC",
    "HOT STUFF",     "LIGHT IT UP",    "A BITE TO EAT", "FRESH MEAT",        "MONSTER HUNTER",
    "GREEN THUMB",   "SWEET DREAMS",   "SURVIVE THE NIGHT", "SET SAIL",      "ON A RAIL",
    "SIGN HERE",     "LONG WALK",      "DEEP DIGGER",
    "ENCHANTER",     "FISHER",         "TRADER",       "DOWN BELOW",         "MASTER COOK",
    "SURVIVOR",      "GIANT SLAYER",
};

/* At most 30 letters each: the page's column for them is 180 pixels. */
static const char *const s_hows[ACHIEVE_COUNT] = {
    "BREAK A LOG",
    "MAKE A CRAFTING TABLE",
    "MAKE A PICKAXE",
    "MAKE A STONE PICKAXE",
    "MAKE A FURNACE",
    "COOK SOMETHING IN A FURNACE",
    "PLACE A TORCH",
    "EAT SOME FOOD",
    "KILL AN ANIMAL",
    "KILL A MONSTER",
    "PLANT SEEDS",
    "SLEEP IN A BED AT NIGHT",
    "LIVE FROM DUSK TO DAWN",
    "RIDE A BOAT",
    "RIDE A MINECART",
    "WRITE ON A SIGN",
    "WALK 1000 BLOCKS",
    "BREAK 1000 BLOCKS",
    "ENCHANT SOMETHING",
    "CATCH A FISH",
    "TRADE WITH A VILLAGER",
    "REACH THE UNDERWORLD",
    "COOK 20 THINGS IN A FURNACE",
    "PLAY THROUGH 10 DAYS",
    "KILL THE UNDERWORLD BRUTE",
};

void achieve_init(Achieve *a)
{
    memset(a, 0, sizeof *a);
    a->banner = ACHIEVE_NONE;
}

bool achieve_earn(Achieve *a, int g)
{
    if (!a->on || g < 0 || g >= ACHIEVE_COUNT || achieve_has(a, g))
        return false;
    a->earned |= 1u << g;
    a->waiting |= 1u << g;
    return true;
}

bool achieve_has(const Achieve *a, int g)
{
    return g >= 0 && g < ACHIEVE_COUNT && (a->earned & (1u << g)) != 0;
}

int achieve_count(const Achieve *a)
{
    int g, n = 0;

    for (g = 0; g < ACHIEVE_COUNT; g++)
        n += achieve_has(a, g);
    return n;
}

/* Is block one of the logs (oak, then birch to acacia, block.h)? */
static bool is_log(int block)
{
    return block == BLOCK_LOG || (block >= BLOCK_BIRCH_LOG && block <= BLOCK_ACACIA_LOG);
}

void achieve_broke(Achieve *a, int block)
{
    if (is_log(block))
        achieve_earn(a, ACHIEVE_WOOD);
}

void achieve_placed(Achieve *a, int block)
{
    if (block == BLOCK_TORCH)
        achieve_earn(a, ACHIEVE_TORCH);
}

void achieve_crafted(Achieve *a, int id)
{
    if (id == BLOCK_CRAFTING_TABLE)
        achieve_earn(a, ACHIEVE_TABLE);
    if (block_is_furnace(id))
        achieve_earn(a, ACHIEVE_FURNACE);
    if (tool_kind(id) == TOOL_PICKAXE)
        achieve_earn(a, ACHIEVE_PICKAXE);
    if (tool_base(id) == ITEM_STONE_PICKAXE)
        achieve_earn(a, ACHIEVE_STONE_PICK);
}

/* SURVIVE THE NIGHT: watched from nightfall, earned at sunrise, given up
 * on a death. */
static void night(Achieve *a, const Stats *st, const AchieveFrame *f)
{
    uint32_t deaths = st->n[STATS_DEATHS];

    if (!f->alive || (a->watching && deaths != a->deaths)) {
        a->watching = false;
    } else if (a->watching && f->daytime < ACHIEVE_DAY_END) {
        achieve_earn(a, ACHIEVE_NIGHT);
        a->watching = false;
    } else if (a->stepped && a->last_time < BED_NIGHT_FROM && bed_night(f->daytime)) {
        a->watching = true; /* night has just fallen */
        a->deaths = deaths;
    }
    a->last_time = f->daytime;
    a->stepped = true;
}

/* The banner: the one showing counts down; then the next waiting. */
static void banner(Achieve *a, float dt)
{
    int g;

    if (a->banner != ACHIEVE_NONE) {
        a->banner_left -= dt;
        if (a->banner_left > 0.0f)
            return;
        a->banner = ACHIEVE_NONE;
    }
    for (g = 0; g < ACHIEVE_COUNT; g++)
        if (a->waiting & (1u << g)) {
            a->waiting &= ~(1u << g);
            a->banner = g;
            a->banner_left = ACHIEVE_BANNER_SECS;
            a->chime = true;
            return;
        }
}

/* The goals the stats alone show, as a bit for each. */
static uint32_t stat_goals(const Stats *st)
{
    uint32_t m = 0;

    if (st->n[STATS_EATEN] > 0)
        m |= 1u << ACHIEVE_EAT;
    if (st->n[STATS_ANIMALS] > 0)
        m |= 1u << ACHIEVE_ANIMAL;
    if (st->n[STATS_MONSTERS] > 0)
        m |= 1u << ACHIEVE_MONSTER;
    if (st->n[STATS_WALKED] >= ACHIEVE_WALK_BLOCKS)
        m |= 1u << ACHIEVE_WALK;
    if (st->n[STATS_BROKEN] >= ACHIEVE_DIG_BLOCKS)
        m |= 1u << ACHIEVE_DIG;
    if (st->n[STATS_FISH] > 0)
        m |= 1u << ACHIEVE_FISH;
    if (st->n[STATS_TRADES] > 0)
        m |= 1u << ACHIEVE_TRADE;
    if (st->n[STATS_COOKED] >= ACHIEVE_COOK_ITEMS)
        m |= 1u << ACHIEVE_COOKER;
    if (st->n[STATS_TIME] >= (uint32_t)(ACHIEVE_DAYS_N * SKY_DAY_SECONDS))
        m |= 1u << ACHIEVE_DAYS;
    return m;
}

void achieve_seed(Achieve *a)
{
    a->seed = true;
}

void achieve_step(Achieve *a, const Stats *st, const AchieveFrame *f, float dt)
{
    uint32_t m = stat_goals(st);
    int g;

    a->on = f->survival;
    if (a->seed && a->on) { /* an old world: what it already did is earned, quietly */
        a->earned |= m;
        a->seed = false;
    }
    for (g = 0; g < ACHIEVE_COUNT; g++)
        if (m & (1u << g))
            achieve_earn(a, g);
    if (f->riding == VEHICLE_BOAT)
        achieve_earn(a, ACHIEVE_BOAT);
    if (f->riding == VEHICLE_CART)
        achieve_earn(a, ACHIEVE_CART);
    night(a, st, f);
    banner(a, dt);
}

bool achieve_chime(Achieve *a)
{
    bool was = a->chime;

    a->chime = false;
    return was;
}

const char *achieve_name(int g)
{
    return g >= 0 && g < ACHIEVE_COUNT ? s_names[g] : "";
}

const char *achieve_how(int g)
{
    return g >= 0 && g < ACHIEVE_COUNT ? s_hows[g] : "";
}

void achieve_count_text(const Achieve *a, char text[ACHIEVE_TEXT])
{
    char n[STATS_TEXT], all[STATS_TEXT];

    stats_number_text((uint32_t)achieve_count(a), n);
    stats_number_text(ACHIEVE_COUNT, all);
    /* CODE-2: never past its end; up to 999 (3 digits) fits ACHIEVE_TEXT */
    _Static_assert(ACHIEVE_COUNT <= 999 && ACHIEVE_TEXT >= 3 + 4 + 3 + 1, "achieve_count_text");
    snprintf(text, ACHIEVE_TEXT, "%.3s OF %.3s", n, all);
}

Achieve *achieve_live(void)
{
    return &s_live;
}
