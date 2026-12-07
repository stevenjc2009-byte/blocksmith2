#include <math.h>
#include <string.h>

#include "achieve.h"
#include "achieve_draw.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "boss.h"
#include "breed.h"
#include "creature_mesh.h"
#include "creature_model.h"
#include "item.h"
#include "item_more.h"
#include "monster.h"
#include "save_achieve.h"
#include "save_internal.h"
#include "test.h"
#include "test_v040.h"
#include "under.h"
#include "use.h"
#include "xp.h"

/* PLAY-10: the underworld's brute (boss.h): what it is, where and when it
 * is made with its guards, how it hunts, what killing it gives, and
 * achievements.dat from before it still reading. */

static World s_w;
static Creatures s_cs;
static Boss s_b;
static GameRules s_r;
static Dropped s_d;

/* The small world cleared, stone at y 10 under every column, a roof at y
 * roof_y and up (none for 0); the underworld, survival. */
static void ground(int roof_y)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++) {
            world_set(&s_w, x, 10, z, BLOCK_STONE);
            for (y = roof_y; roof_y > 0 && y < roof_y + 10; y++) /* a thick one: nothing stands on it */
                world_set(&s_w, x, y, z, BLOCK_STONE);
        }
    s_w.dim = UNDER_BELOW;
    creatures_init(&s_cs);
    boss_init(&s_b, 11u);
    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
}

static int step(float dt)
{
    return boss_step(&s_b, &s_cs, &s_w, &s_r, true, 0.5f, 11.0f, 0.5f, dt);
}

static int find(int kind)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++)
        if (s_cs.c[k].live && s_cs.c[k].kind == kind)
            return k;
    return -1;
}

static void check_kind(void)
{
    Creature c;
    CreaturePiece piece[CREATURE_PIECES_MAX];
    CreatureDraw draw[CREATURE_PIECES_MAX];

    CHECK_EQ_INT(monster_is(CREATURE_BRUTE), 1);
    CHECK_EQ_INT(creature_animal(CREATURE_BRUTE), 0); /* never saved in creatures.dat */
    CHECK_EQ_INT(creature_animal(CREATURE_VILLAGER) && creature_animal(CREATURE_SQUID), 1);
    CHECK_EQ_INT(creature_health(CREATURE_BRUTE), BOSS_HEALTH);
    CHECK_EQ_INT(creature_health(CREATURE_BRUTE) > creature_health(CREATURE_GHOUL), 1);
    CHECK_NEAR(creature_half(CREATURE_BRUTE), creature_half(CREATURE_GHOUL) * BOSS_SCALE, 0.001f);
    CHECK_NEAR(creature_height(CREATURE_BRUTE), creature_height(CREATURE_GHOUL) * BOSS_SCALE, 0.001f);
    CHECK_EQ_INT(xp_for_kill(CREATURE_BRUTE) > xp_for_kill(CREATURE_GHOUL), 1);
    CHECK_EQ_INT(creature_meat(CREATURE_BRUTE), BLOCK_AIR); /* its heart is boss_killed()'s */

    /* Drawn as a ghoul, bigger and dark red. */
    memset(&c, 0, sizeof c);
    c.kind = CREATURE_BRUTE;
    CHECK_EQ_INT(breed_scale(&c) > 1.0f, 1);
    CHECK_NEAR(breed_scale(&c), BOSS_SCALE, 0.001f);
    CHECK_EQ_INT(creature_pieces(&c, piece), 1);
    CHECK_EQ_INT(piece[0].model, CREATURE_GHOUL);
    CHECK_EQ_INT(piece[0].tint[0] > piece[0].tint[1] + 0.2f && piece[0].tint[0] > piece[0].tint[2] + 0.2f, 1);
    CHECK_EQ_INT(creature_draws(&c, draw), 1);
    CHECK_NEAR(draw[0].at.step * CREATURE_MODEL_POS, BOSS_SCALE, 0.001f);
    c.kind = CREATURE_GHOUL;
    creature_draws(&c, draw);
    CHECK_NEAR(draw[0].at.step * CREATURE_MODEL_POS, 1.0f, 0.001f);
}

static void check_spawn(void)
{
    int k, g, guards = 0;
    float dx, dz, d;

    ground(0);
    CHECK_EQ_INT(step(BOSS_EVERY - 0.5f), 0); /* not yet */
    CHECK_EQ_INT(boss_about(&s_cs), 0);
    CHECK_EQ_INT(step(1.0f), 1 + BOSS_GUARDS);
    CHECK_EQ_INT(boss_about(&s_cs), 1);
    k = find(CREATURE_BRUTE);
    CHECK_EQ_INT(k >= 0, 1);
    dx = s_cs.c[k].x - 0.5f;
    dz = s_cs.c[k].z - 0.5f;
    d = sqrtf(dx * dx + dz * dz);
    CHECK_EQ_INT(d >= BOSS_NEAR - 1.5f && d <= BOSS_FAR + 1.5f, 1);
    CHECK_NEAR(s_cs.c[k].y, 11.0f, 0.001f); /* on the floor */
    for (g = 0; g < CREATURE_MAX; g++)
        if (s_cs.c[g].live && s_cs.c[g].kind == CREATURE_GHOUL) {
            guards++;
            CHECK_EQ_INT(fabsf(s_cs.c[g].x - s_cs.c[k].x) <= 2.01f && fabsf(s_cs.c[g].z - s_cs.c[k].z) <= 2.01f, 1);
            CHECK_NEAR(s_cs.c[g].y, 11.0f, 0.001f);
        }
    CHECK_EQ_INT(guards, BOSS_GUARDS);

    /* One at a time: none more while it lives; after it, the wait again. */
    CHECK_EQ_INT(step(BOSS_EVERY * 3.0f), 0);
    s_cs.c[k].live = false;
    CHECK_EQ_INT(step(BOSS_EVERY - 0.5f), 0);
    CHECK_EQ_INT(step(1.0f), 1 + BOSS_GUARDS);

    /* None above ground, in creative, with monsters off, or where its body has no room. */
    ground(0);
    s_w.dim = UNDER_OVER;
    CHECK_EQ_INT(step(BOSS_EVERY * 2.0f) + step(BOSS_EVERY * 2.0f), 0);
    ground(0);
    s_r.mode = GAMEMODE_CREATIVE;
    CHECK_EQ_INT(step(BOSS_EVERY * 2.0f) + step(BOSS_EVERY * 2.0f), 0);
    ground(0);
    CHECK_EQ_INT(boss_step(&s_b, &s_cs, &s_w, &s_r, false, 0.5f, 11.0f, 0.5f, BOSS_EVERY * 2.0f), 0);
    ground(14); /* three cells under the roof: a ghoul fits, the brute does not */
    CHECK_EQ_INT(step(BOSS_EVERY * 2.0f) + step(BOSS_EVERY * 2.0f), 0);
    CHECK_EQ_INT(find(CREATURE_GHOUL), -1);
    ground(16); /* five: it does */
    CHECK_EQ_INT(step(BOSS_EVERY * 2.0f), 1 + BOSS_GUARDS);
}

static void check_hunt(void)
{
    int k, hit;

    ground(0);
    step(BOSS_EVERY * 2.0f);
    k = find(CREATURE_BRUTE);
    s_cs.c[k].x = 6.5f; /* off, then right beside the player */
    s_cs.c[k].z = 0.5f;
    monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, 0.05f);
    CHECK_NEAR(s_cs.c[k].speed, BOSS_SPEED, 0.001f);
    CHECK_EQ_INT(s_cs.c[k].speed < MONSTER_GHOUL_SPEED, 1);
    s_cs.c[k].x = 1.6f;
    for (k = 0; k < CREATURE_MAX; k++) /* only the brute */
        if (s_cs.c[k].kind == CREATURE_GHOUL)
            s_cs.c[k].live = false;
    hit = monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, 0.05f);
    CHECK_EQ_INT(hit, BOSS_HIT);
    CHECK_EQ_INT(hit > MONSTER_GHOUL_HIT, 1);
}

/* Its drops in d: how many of id. */
static int dropped(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

static void check_kill(void)
{
    Achieve *a = achieve_live();
    int k;

    /* A shot that finishes it: one heart, the achievement. */
    ground(0);
    step(BOSS_EVERY * 2.0f);
    dropped_init(&s_d);
    achieve_init(a);
    a->on = true;
    k = find(CREATURE_BRUTE);
    s_cs.c[k].harm = BOSS_HEALTH - 1;
    CHECK_EQ_INT(use_shot(&s_d, &s_cs, &s_r, k, 4, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    CHECK_EQ_INT(dropped(ITEM_DARK_HEART), 1);
    CHECK_EQ_INT(achieve_has(a, ACHIEVE_BOSS), 1);

    /* A ghoul gives neither; creative drops nothing. */
    achieve_init(a);
    a->on = true;
    dropped_init(&s_d);
    k = find(CREATURE_GHOUL);
    s_cs.c[k].harm = CREATURE_GHOUL_HEALTH - 1;
    CHECK_EQ_INT(use_shot(&s_d, &s_cs, &s_r, k, 4, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    CHECK_EQ_INT(dropped(ITEM_DARK_HEART) + achieve_has(a, ACHIEVE_BOSS), 0);
    ground(0);
    step(BOSS_EVERY * 2.0f);
    s_r.mode = GAMEMODE_CREATIVE;
    k = find(CREATURE_BRUTE);
    boss_killed(&s_d, &s_cs.c[k], &s_r);
    CHECK_EQ_INT(dropped(ITEM_DARK_HEART), 0);
    achieve_init(a);

    /* The heart: its own icon, drawn, and it stacks. */
    CHECK_EQ_INT(ITEM_DARK_HEART >= ITEM_POTION_NIGHT + 1 && ITEM_DARK_HEART < ITEM_END, 1);
    CHECK_EQ_INT(item_more_tile(ITEM_DARK_HEART), TILE_DARK_HEART);
    CHECK_EQ_INT(item_count_max(ITEM_DARK_HEART), STACK_MAX);
}

static void check_saves(void)
{
    static uint8_t buf[SAVE_ACHIEVE_SIZE];
    Achieve a;

    CHECK_EQ_INT(ACHIEVE_BOSS, ACHIEVE_COUNT_V2); /* appended */
    CHECK_EQ_INT(strcmp(achieve_name(ACHIEVE_BOSS), "GIANT SLAYER"), 0);
    CHECK_EQ_INT(2 * ACHIEVE_PER_PAGE >= ACHIEVE_COUNT, 1);

    /* A file from before it (24 goals, all earned) reads, the boss not earned. */
    achieve_init(&a);
    save_achieve_pack(&a, buf);
    put32(buf + 8, ACHIEVE_COUNT_V2);
    put32(buf + 12, (1u << ACHIEVE_COUNT_V2) - 1u);
    seal_as(buf, SAVE_ACHIEVE_SIZE, "BS2G", 1u);
    CHECK_EQ_INT(save_achieve_unpack(buf, SAVE_ACHIEVE_SIZE, &a), 1);
    CHECK_EQ_INT(achieve_count(&a), ACHIEVE_COUNT_V2);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_DAYS) && !achieve_has(&a, ACHIEVE_BOSS), 1);
    put32(buf + 12, 1u << ACHIEVE_COUNT_V2); /* but no bit past its own count */
    seal_as(buf, SAVE_ACHIEVE_SIZE, "BS2G", 1u);
    CHECK_EQ_INT(save_achieve_unpack(buf, SAVE_ACHIEVE_SIZE, &a), 0);

    /* A new one round trips with the boss earned. */
    achieve_init(&a);
    a.on = true;
    achieve_earn(&a, ACHIEVE_BOSS);
    save_achieve_pack(&a, buf);
    achieve_init(&a);
    CHECK_EQ_INT(save_achieve_unpack(buf, SAVE_ACHIEVE_SIZE, &a), 1);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_BOSS), 1);
}

void test_boss(void)
{
    check_kind();
    check_spawn();
    check_hunt();
    check_kill();
    check_saves();
}
