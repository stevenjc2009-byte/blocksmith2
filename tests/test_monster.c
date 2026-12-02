#include <math.h>
#include <string.h>

#include "block.h"
#include "monster.h"
#include "player.h"
#include "survival.h"
#include "test.h"

/* Row 6-02b: monsters come in the dark and fade in the sun (monster.c):
 * which cells are dark, where they are made, how many, which kinds, gone
 * by day under open sky, far away, in land not loaded, or in creative. */

static World s_w;
static Creatures s_cs;
static Monsters s_m;
static GameRules s_r;

#define NIGHT 0.35f
#define DAY 1.0f

/* The small world cleared, block at y 10 under every column; survival. */
static void floor_world(int block)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, block);
    creatures_init(&s_cs);
    monsters_init(&s_m, 7u);
    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
}

/* A roof of stone at y over every column. */
static void roof(int y)
{
    int x, z;

    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, y, z, BLOCK_STONE);
}

/* One try (a whole MONSTER_TRY_EVERY), the player at (0.5, 11, 0.5). */
static int try_once(float sky)
{
    return monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, sky, MONSTER_TRY_EVERY);
}

/* The index of the last monster made: the live monster with the highest index
 * (slots fill from the bottom, and each test takes them away again). */
static int last_monster(void)
{
    int k;

    for (k = CREATURE_MAX - 1; k >= 0; k--)
        if (s_cs.c[k].live && monster_is(s_cs.c[k].kind))
            return k;
    return -1;
}

static void test_monster_kinds(void)
{
    CHECK_EQ_INT(monster_is(CREATURE_PIG) || monster_is(CREATURE_CHICKEN), 0);
    CHECK_EQ_INT(monster_is(CREATURE_GHOUL) && monster_is(CREATURE_CRAWLER), 1);
    CHECK_EQ_INT(monster_is(CREATURE_KINDS) || monster_is(-1), 0);
}

static void test_monster_dark(void)
{
    floor_world(BLOCK_STONE);
    CHECK_EQ_INT(monster_open_sky(&s_w, 0, 11, 0), 1);
    CHECK_EQ_INT(monster_dark(&s_w, 0, 11, 0, DAY), 0);
    CHECK_EQ_INT(monster_dark(&s_w, 0, 11, 0, MONSTER_DARK_SKY), 0); /* dusk's edge is still day */
    CHECK_EQ_INT(monster_dark(&s_w, 0, 11, 0, NIGHT), 1);
    world_set(&s_w, 0, 30, 0, BLOCK_STONE); /* a block high above: shade at any time */
    CHECK_EQ_INT(monster_open_sky(&s_w, 0, 11, 0), 0);
    CHECK_EQ_INT(monster_dark(&s_w, 0, 11, 0, DAY), 1);
    world_set(&s_w, 3, 20, 3, BLOCK_OAK_LEAVES); /* leaves and glass let the sun through */
    world_set(&s_w, 5, 20, 5, BLOCK_GLASS);
    CHECK_EQ_INT(monster_open_sky(&s_w, 3, 11, 3) && monster_open_sky(&s_w, 5, 11, 5), 1);
    CHECK_EQ_INT(monster_dark(&s_w, 3, 11, 3, DAY), 0);
    world_set(&s_w, 0, 11, 2, BLOCK_TORCH); /* a torch two cells off keeps them away, night or shade */
    CHECK_EQ_INT(monster_dark(&s_w, 0, 11, 0, DAY), 0);
    CHECK_EQ_INT(monster_dark(&s_w, 0, 11, 0, NIGHT), 0);
    CHECK_EQ_INT(monster_dark(&s_w, 8, 11, 8, NIGHT), 1); /* a torch's light falls off: 14 steps away */
}

/* At night on open ground: made where monster.h says, never more than
 * MONSTER_MAX, ghouls about twice as often as crawlers. */
static void test_monster_night(void)
{
    int tries, made = 0, ghouls = 0, bad = 0, k, n;

    floor_world(BLOCK_STONE);
    for (tries = 0; tries < 600; tries++) {
        if (try_once(NIGHT) == 0)
            continue;
        k = last_monster();
        if (k < 0) {
            bad++;
            continue;
        }
        {
            const Creature *c = &s_cs.c[k];
            float dx = c->x - 0.5f, dz = c->z - 0.5f, d = sqrtf(dx * dx + dz * dz);

            made++;
            ghouls += c->kind == CREATURE_GHOUL;
            bad += d < (float)MONSTER_NEAR - 1.5f || d > (float)MONSTER_FAR + 1.5f;
            bad += c->y != 11.0f || c->t != -1.0f || c->harm != 0 || c->rng == 0;
            bad += fabsf(c->x - floorf(c->x) - 0.5f) > 1e-6f || fabsf(c->z - floorf(c->z) - 0.5f) > 1e-6f;
            bad += creature_hits(c, &s_w, c->x, c->y, c->z);
            s_cs.c[k].live = false; /* room for the next */
        }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(made > 100, 1); /* the small world is only blocks -32 to 31 */
    CHECK_EQ_INT(ghouls * 3 > made * 2 - made / 6 && ghouls * 3 < made * 2 + made / 6, 1);

    /* Kept: no more than MONSTER_MAX, however many tries. */
    for (tries = 0; tries < 300; tries++)
        try_once(NIGHT);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX);
    CHECK_EQ_INT(creatures_live(&s_cs), MONSTER_MAX);
    n = try_once(NIGHT);
    CHECK_EQ_INT(n, 0);

    /* One try a MONSTER_TRY_EVERY: half of one does nothing. */
    floor_world(BLOCK_STONE);
    for (tries = 0, n = 0; tries < 200; tries++)
        n += monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, NIGHT, MONSTER_TRY_EVERY * 0.5f) *
             (tries % 2 == 0); /* a make on the first half is wrong */
    CHECK_EQ_INT(n, 0);
    CHECK_EQ_INT(monsters_live(&s_cs) > 0, 1);
}

/* None by day under open sky; those there fade; on leaves none; under a
 * roof they come by day and do not fade. */
static void test_monster_day(void)
{
    int tries, made = 0;

    floor_world(BLOCK_STONE);
    for (tries = 0; tries < 300; tries++)
        made += try_once(DAY);
    CHECK_EQ_INT(made, 0);
    for (tries = 0; tries < 300; tries++)
        try_once(NIGHT);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX);
    for (tries = 0; tries < 80; tries++) /* 3/4 to the power 80: none left */
        monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, DAY, MONSTER_TRY_EVERY);
    CHECK_EQ_INT(monsters_live(&s_cs), 0);

    floor_world(BLOCK_OAK_LEAVES); /* no ground to stand on */
    for (tries = 0, made = 0; tries < 300; tries++)
        made += try_once(NIGHT);
    CHECK_EQ_INT(made, 0);

    floor_world(BLOCK_STONE);
    roof(14); /* a cave three cells high */
    for (tries = 0, made = 0; tries < 300; tries++)
        made += try_once(DAY);
    CHECK_EQ_INT(made > 0 && monsters_live(&s_cs) == MONSTER_MAX, 1);
    for (tries = 0; tries < 80; tries++)
        try_once(DAY);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX);

    floor_world(BLOCK_STONE);
    roof(12); /* one cell high: no room (and the roof's top is in the sun) */
    for (tries = 0, made = 0; tries < 300; tries++)
        made += try_once(DAY);
    CHECK_EQ_INT(made, 0);
}

/* Gone far away, in land not loaded, or in creative; animals stay. */
static void test_monster_gone(void)
{
    int tries, made = 0;

    floor_world(BLOCK_STONE);
    for (tries = 0; tries < 300; tries++)
        try_once(NIGHT);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX);
    s_cs.c[100].live = true; /* a pig among them */
    s_cs.c[100].kind = CREATURE_PIG;
    s_cs.c[100].x = 20.5f;
    s_cs.c[100].y = 11.0f;
    s_cs.c[100].z = 20.5f;
    s_cs.c[0].x = 400.0f; /* a chunk not loaded */
    s_cs.c[1].x = -31.5f; /* loaded, but more than MONSTER_GONE from the player */
    s_cs.c[1].z = -31.5f;
    monsters_step(&s_m, &s_cs, &s_w, &s_r, 30.5f, 11.0f, 30.5f, NIGHT, MONSTER_TRY_EVERY);
    /* (a new one may be made in a place they left, round the player) */
    CHECK_EQ_INT(s_cs.c[0].live && s_cs.c[0].x == 400.0f, 0);
    CHECK_EQ_INT(s_cs.c[1].live && s_cs.c[1].x == -31.5f && s_cs.c[1].z == -31.5f, 0);
    CHECK_EQ_INT(s_cs.c[100].live, 1);

    s_r.mode = GAMEMODE_CREATIVE;
    for (tries = 0, made = 0; tries < 100; tries++)
        made += try_once(NIGHT);
    CHECK_EQ_INT(made, 0);
    CHECK_EQ_INT(monsters_live(&s_cs), 0);
    CHECK_EQ_INT(s_cs.c[100].live, 1);

    /* No room in Creatures: none made, nothing taken. */
    floor_world(BLOCK_STONE);
    for (tries = 0; tries < CREATURE_MAX; tries++) {
        s_cs.c[tries].live = true;
        s_cs.c[tries].kind = CREATURE_COW;
        s_cs.c[tries].x = 0.5f;
        s_cs.c[tries].y = 11.0f;
        s_cs.c[tries].z = 0.5f;
    }
    for (tries = 0, made = 0; tries < 100; tries++)
        made += try_once(NIGHT);
    CHECK_EQ_INT(made, 0);
    CHECK_EQ_INT(creatures_live(&s_cs), CREATURE_MAX);
}

/* A creature of kind put at (x, y, z), facing +x, standing still. */
static int put(int kind, float x, float y, float z)
{
    int k;

    for (k = 0; k < CREATURE_MAX && s_cs.c[k].live; k++)
        ;
    memset(&s_cs.c[k], 0, sizeof s_cs.c[k]);
    s_cs.c[k].live = true;
    s_cs.c[k].kind = kind;
    s_cs.c[k].x = x;
    s_cs.c[k].y = y;
    s_cs.c[k].z = z;
    s_cs.c[k].t = -1.0f;
    s_cs.c[k].rng = 99u + (unsigned)k;
    s_cs.c[k].think = 5.0f;
    return k;
}

#define FRAME (1.0f / 30.0f)

/* The frame of the first hit by a monster of kind starting 10 blocks off
 * along x, the player standing at (0.5, 11, 0.5); and *hits, how many hits
 * in the 3.5 seconds after, *halves their half hearts. -1 if none in 15 s. */
static int first_hit(int kind, int *hits, int *halves)
{
    int f, first = -1, d;

    floor_world(BLOCK_STONE);
    put(kind, 10.5f, 11.0f, 0.5f);
    *hits = *halves = 0;
    for (f = 0; f < 450 && (first < 0 || f < first + 105); f++) {
        d = monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME);
        creatures_think(&s_cs, &s_w, FRAME);
        creatures_step(&s_cs, &s_w, FRAME);
        if (d > 0 && first < 0)
            first = f;
        else if (d > 0) {
            (*hits)++;
            *halves += d;
        }
    }
    return first;
}

/* Row 6-02c: near, they come at the player; touching, they hit, a ghoul
 * harder, a crawler sooner (it is faster); once a second at most. */
static void test_monster_hunt(void)
{
    int k, g, c, hits, halves;

    floor_world(BLOCK_STONE);
    k = put(CREATURE_GHOUL, 10.5f, 11.0f, 0.5f);
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME), 0);
    CHECK_EQ_INT(s_cs.c[k].speed == MONSTER_GHOUL_SPEED && s_cs.c[k].walking, 1);
    CHECK_EQ_INT(fabsf(fabsf(s_cs.c[k].aim) - 3.14159265f) < 1e-3f, 1); /* towards -x */

    /* Too far, too far up, dead, creative: it gives up and stands. */
    monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 30.5f, FRAME);
    CHECK_EQ_INT(s_cs.c[k].speed == 0.0f && !s_cs.c[k].walking, 1);
    monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME);
    monsters_hunt(&s_cs, &s_r, true, 0.5f, 18.0f, 0.5f, FRAME);
    CHECK_EQ_INT(s_cs.c[k].speed == 0.0f, 1);
    monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME);
    monsters_hunt(&s_cs, &s_r, false, 0.5f, 11.0f, 0.5f, FRAME);
    CHECK_EQ_INT(s_cs.c[k].speed == 0.0f, 1);
    s_r.mode = GAMEMODE_CREATIVE;
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME), 0);
    CHECK_EQ_INT(s_cs.c[k].speed == 0.0f, 1);

    /* An animal right beside the player does nothing. */
    floor_world(BLOCK_STONE);
    k = put(CREATURE_PIG, 1.0f, 11.0f, 0.5f);
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME), 0);
    CHECK_EQ_INT(s_cs.c[k].speed == 0.0f, 1);

    /* Touching side to side: a hit only while the bodies overlap up and down. */
    floor_world(BLOCK_STONE);
    k = put(CREATURE_GHOUL, 1.4f, 11.0f, 0.5f);
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 13.0f, 0.5f, FRAME), 0); /* above its head */
    CHECK_EQ_INT(s_cs.c[k].walking, 0); /* close enough: stands */
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 12.8f, 0.5f, FRAME), MONSTER_GHOUL_HIT);
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 12.8f, 0.5f, FRAME), 0); /* not again yet */
    s_cs.c[k].x = 1.6f; /* just out of reach: walks in */
    CHECK_EQ_INT(monsters_hunt(&s_cs, &s_r, true, 0.5f, 11.0f, 0.5f, MONSTER_HIT_EVERY), 0);
    CHECK_EQ_INT(s_cs.c[k].walking, 1);

    /* Walking in from 10 blocks off. */
    g = first_hit(CREATURE_GHOUL, &hits, &halves);
    CHECK_EQ_INT(g > 0 && g < 300, 1);
    CHECK_EQ_INT(hits, 3);
    CHECK_EQ_INT(halves, 3 * MONSTER_GHOUL_HIT);
    k = last_monster();
    CHECK_EQ_INT(fabsf(s_cs.c[k].x - 0.5f) < 1.0f && fabsf(s_cs.c[k].z - 0.5f) < 1.0f, 1);
    c = first_hit(CREATURE_CRAWLER, &hits, &halves);
    CHECK_EQ_INT(c > 0 && c < g, 1);
    CHECK_EQ_INT(hits, 3);
    CHECK_EQ_INT(halves, 3 * MONSTER_CRAWLER_HIT);
}

/* Row 6-02c: survival_hurt() takes a hit from health, never below 0. */
static void test_monster_hurt(void)
{
    Survival s;
    GameRules r;

    gamerules_new(&r);
    r.mode = GAMEMODE_SURVIVAL;
    survival_init(&s, 0.0f);
    CHECK_EQ_INT(survival_hurt(&s, &r, 3), 3);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - 3);
    CHECK_EQ_INT(survival_hurt(&s, &r, 0), 0);
    CHECK_EQ_INT(survival_hurt(&s, &r, 40), SURVIVAL_MAX - 3);
    CHECK_EQ_INT(s.health == 0 && survival_dead(&s), 1);
    CHECK_EQ_INT(survival_hurt(&s, &r, 2), 0);
    survival_init(&s, 0.0f);
    r.mode = GAMEMODE_CREATIVE;
    CHECK_EQ_INT(survival_hurt(&s, &r, 3), 0);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
}

/* PERF-2: the cap an Old 3DS plays with; a server's and a New 3DS's stay. */
static void test_monster_cap(void)
{
    int tries, k, before;

    CHECK_EQ_INT(monsters_cap_for(true), MONSTER_MAX);
    CHECK_EQ_INT(monsters_cap_for(false), MONSTER_MAX_OLD);
    CHECK_EQ_INT(MONSTER_MAX_OLD > 0 && MONSTER_MAX_OLD < MONSTER_MAX, 1);
    floor_world(BLOCK_STONE);
    CHECK_EQ_INT(s_m.cap, MONSTER_MAX); /* monsters_init(): a server asks for nothing else */
    s_m.cap = monsters_cap_for(false);
    for (tries = 0; tries < 300; tries++)
        try_once(NIGHT);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX_OLD);
    CHECK_EQ_INT(creatures_live(&s_cs), MONSTER_MAX_OLD);
    s_m.cap = monsters_cap_for(true); /* up again: it fills to the full cap */
    for (tries = 0; tries < 300; tries++)
        try_once(NIGHT);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX);
    /* A lower cap with more about (a game's cap came down): none taken away, none added. */
    before = creatures_live(&s_cs);
    s_m.cap = MONSTER_MAX_OLD;
    for (k = 0; k < 20; k++)
        CHECK_EQ_INT(try_once(NIGHT), 0);
    CHECK_EQ_INT(creatures_live(&s_cs), before);
    CHECK_EQ_INT(monsters_live(&s_cs), MONSTER_MAX);
}

void test_monster(void)
{
    test_monster_kinds();
    test_monster_dark();
    test_monster_night();
    test_monster_day();
    test_monster_gone();
    test_monster_hunt();
    test_monster_hurt();
    test_monster_cap();
}
