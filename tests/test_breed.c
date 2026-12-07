#include <math.h>
#include <string.h>

#include "block.h"
#include "breed.h"
#include "creature_model.h"
#include "dropped.h"
#include "dye.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "test.h"
#include "test_v040.h"
#include "use.h"

/* PLAY-6: breeding, babies, a sheep's wool dyed, shorn and grown back (breed.h). */

static World s_w;
static Creatures s_cs, s_back;
static uint8_t s_buf[SAVE_CREATURES_SIZE(CREATURE_MAX, CREATURE_REGIONS_MAX)];

/* The cleared small world, block at y 10 under every loaded column, no animals. */
static void floor_world(int block)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, block);
    creatures_init(&s_cs);
}

/* Animal k, a grown one of kind standing at (x, 11, z). */
static Creature *put(int k, int kind, float x, float z)
{
    Creature *c = &s_cs.c[k];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = 11.0f;
    c->z = z;
    c->t = -1.0f;
    c->rng = 77u + (uint32_t)k;
    return c;
}

static void check_feed(void)
{
    Creature *c;

    floor_world(BLOCK_GRASS);
    CHECK_EQ_INT(breed_farm(CREATURE_PIG) && breed_farm(CREATURE_CHICKEN), 1);
    CHECK_EQ_INT(breed_farm(CREATURE_WOLF) || breed_farm(CREATURE_GHOUL) || breed_farm(CREATURE_SQUID), 0);
    CHECK_EQ_INT(breed_eats(CREATURE_COW, ITEM_WHEAT) && breed_eats(CREATURE_SHEEP, ITEM_WHEAT), 1);
    CHECK_EQ_INT(breed_eats(CREATURE_PIG, ITEM_CARROT) && breed_eats(CREATURE_PIG, ITEM_POTATO), 1);
    CHECK_EQ_INT(breed_eats(CREATURE_CHICKEN, ITEM_SEEDS), 1);
    CHECK_EQ_INT(breed_eats(CREATURE_PIG, ITEM_WHEAT) || breed_eats(CREATURE_COW, ITEM_CARROT) ||
                 breed_eats(CREATURE_WOLF, ITEM_WHEAT), 0);
    c = put(0, CREATURE_COW, 1.5f, 1.5f);
    CHECK_EQ_INT(breed_feed(c, ITEM_CARROT), BREED_FED_NONE);
    CHECK_EQ_INT(breed_feed(c, ITEM_WHEAT), BREED_FED_LOVE);
    CHECK_NEAR(c->farm.love, BREED_LOVE_TIME, 1e-6);
    CHECK_EQ_INT(breed_feed(c, ITEM_WHEAT), BREED_FED_NONE); /* in love already */
    c->farm.love = 0.0f;
    c->farm.rest = 1.0f;
    CHECK_EQ_INT(breed_feed(c, ITEM_WHEAT), BREED_FED_NONE); /* resting */
    c->farm.rest = 0.0f;
    c->farm.grow = BREED_GROW_TIME;
    CHECK_EQ_INT(breed_baby(c), 1);
    CHECK_EQ_INT(breed_feed(c, ITEM_WHEAT), BREED_FED_GROW); /* a calf: nearer grown, never in love */
    CHECK_NEAR(c->farm.grow, BREED_GROW_TIME * (1.0f - BREED_GROW_FED), 1e-3);
    CHECK_NEAR(c->farm.love, 0.0f, 1e-6);
}

static void check_breed(void)
{
    Creature *a, *b, *baby = NULL;
    int k, live, made;

    floor_world(BLOCK_GRASS);
    a = put(0, CREATURE_COW, 2.5f, 2.5f);
    b = put(1, CREATURE_COW, 3.0f, 2.5f);
    breed_feed(a, ITEM_WHEAT);
    CHECK_EQ_INT(breed_step(&s_cs, &s_w, 0.05f), 0); /* one in love alone makes none */
    breed_feed(b, ITEM_WHEAT);
    live = creatures_live(&s_cs);
    made = breed_step(&s_cs, &s_w, 0.05f);
    CHECK_EQ_INT(made, 1);
    CHECK_EQ_INT(creatures_live(&s_cs), live + 1);
    for (k = 2; k < CREATURE_MAX; k++)
        if (s_cs.c[k].live)
            baby = &s_cs.c[k];
    CHECK_EQ_INT(baby != NULL && baby->kind == CREATURE_COW && breed_baby(baby), 1);
    CHECK_NEAR(baby ? baby->farm.grow : 0.0f, BREED_GROW_TIME, 1e-6);
    CHECK_NEAR(baby ? baby->x : 0.0f, 2.75f, 1e-4); /* between them */
    CHECK_NEAR(breed_scale(baby ? baby : a), BREED_BABY_SCALE, 1e-6);
    CHECK_NEAR(breed_scale(a), 1.0f, 1e-6);
    CHECK_EQ_INT(a->farm.love == 0.0f && b->farm.love == 0.0f, 1);
    CHECK_EQ_INT(a->farm.rest > 0.0f && b->farm.rest > 0.0f, 1);
    CHECK_EQ_INT(breed_feed(a, ITEM_WHEAT), BREED_FED_NONE); /* resting */
    CHECK_EQ_INT(breed_step(&s_cs, &s_w, 0.05f), 0);
    breed_step(&s_cs, &s_w, BREED_REST_TIME);
    CHECK_EQ_INT(breed_feed(a, ITEM_WHEAT), BREED_FED_LOVE); /* rested */
    if (baby) {
        CHECK_EQ_INT(breed_baby(baby), 1);
        breed_step(&s_cs, &s_w, BREED_GROW_TIME);
        CHECK_EQ_INT(breed_baby(baby), 0); /* grown up */
        CHECK_NEAR(breed_scale(baby), 1.0f, 1e-6);
    }
}

static void check_walk_and_kinds(void)
{
    Creature *a, *b;

    floor_world(BLOCK_GRASS);
    a = put(0, CREATURE_PIG, 2.5f, 2.5f);
    b = put(1, CREATURE_PIG, 7.5f, 2.5f); /* 5 apart: they walk */
    a->aim = 2.0f;
    breed_feed(a, ITEM_CARROT);
    breed_feed(b, ITEM_POTATO);
    CHECK_EQ_INT(breed_step(&s_cs, &s_w, 0.05f), 0);
    CHECK_NEAR(a->aim, 0.0f, 1e-4); /* to +x, where b is */
    CHECK_NEAR(fabsf(b->aim), 3.14159265f, 1e-4);
    CHECK_EQ_INT(a->walking && b->walking && a->think > 0.0f, 1);
    b->x = 12.5f; /* past BREED_RANGE: no mate */
    a->aim = 2.0f;
    breed_step(&s_cs, &s_w, 0.05f);
    CHECK_NEAR(a->aim, 2.0f, 1e-6);
    floor_world(BLOCK_GRASS); /* a pig and a cow make nothing */
    a = put(0, CREATURE_PIG, 2.5f, 2.5f);
    b = put(1, CREATURE_COW, 2.8f, 2.5f);
    breed_feed(a, ITEM_CARROT);
    breed_feed(b, ITEM_WHEAT);
    CHECK_EQ_INT(breed_step(&s_cs, &s_w, 0.05f), 0);
}

static void check_cap(void)
{
    int k;

    floor_world(BLOCK_GRASS);
    for (k = 0; k < CREATURE_MAX; k++) /* every place taken, all in loaded land */
        put(k, CREATURE_CHICKEN, 1.5f + (float)(k % 20), 1.5f + (float)(k / 20));
    breed_feed(&s_cs.c[0], ITEM_SEEDS);
    breed_feed(&s_cs.c[1], ITEM_SEEDS);
    CHECK_EQ_INT(breed_step(&s_cs, &s_w, 0.05f), 0);
    CHECK_EQ_INT(creatures_live(&s_cs), CREATURE_MAX);
    CHECK_EQ_INT(s_cs.c[0].farm.rest > 0.0f, 1); /* spent, as Minecraft's */
}

static void check_wool(void)
{
    Creature *s, *c;
    int t, red = ITEM_DYE_WHITE + (BLOCK_WOOL_RED - BLOCK_WOOL_WHITE);

    floor_world(BLOCK_GRASS);
    s = put(0, CREATURE_SHEEP, 2.5f, 2.5f);
    c = put(1, CREATURE_COW, 4.5f, 2.5f);
    CHECK_EQ_INT(breed_wool(s), BLOCK_WOOL_WHITE);
    CHECK_EQ_INT(breed_wool(c), BLOCK_AIR);
    CHECK_EQ_INT(breed_dye(s, ITEM_DYE_WHITE), 0); /* white already */
    CHECK_EQ_INT(breed_dye(s, ITEM_WHEAT) || breed_dye(c, red), 0);
    CHECK_EQ_INT(breed_dye(s, red), 1);
    CHECK_EQ_INT(breed_wool(s), BLOCK_WOOL_RED);
    CHECK_EQ_INT(breed_extra(s), BLOCK_WOOL_RED); /* a killed one drops its colour */
    CHECK_EQ_INT(breed_extra(c), creature_extra(CREATURE_COW));
    CHECK_EQ_INT(breed_extra_count(s, 0u), creature_extra_count(CREATURE_SHEEP, 0u));
    s->farm.shorn = true;
    CHECK_EQ_INT(breed_wool(s) == BLOCK_AIR && breed_extra_count(s, 0u) == 0, 1);
    s->farm.shorn = false;
    s->farm.grow = 10.0f;
    CHECK_EQ_INT(breed_extra_count(s, 0u), 0); /* a lamb drops nothing */
    s->farm.grow = 0.0f;
    s->farm.shorn = true; /* on grass it grows back */
    for (t = 0; t < 1200 && s->farm.shorn; t++)
        breed_step(&s_cs, &s_w, 1.0f);
    CHECK_EQ_INT(s->farm.shorn, 0);
    CHECK_EQ_INT(t > 1, 1); /* not at once */
    floor_world(BLOCK_STONE); /* on stone it never does */
    s = put(0, CREATURE_SHEEP, 2.5f, 2.5f);
    s->farm.shorn = true;
    for (t = 0; t < 1200; t++)
        breed_step(&s_cs, &s_w, 1.0f);
    CHECK_EQ_INT(s->farm.shorn, 1);
}

static void check_bytes(void)
{
    Creature c;
    unsigned char b[2];

    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = CREATURE_SHEEP;
    breed_pack(&c, b);
    CHECK_EQ_INT(b[0] == 0 && b[1] == 0, 1); /* a grown white sheep: as before PLAY-6 */
    c.farm.wool = 14;
    c.farm.shorn = true;
    c.farm.grow = BREED_GROW_TIME;
    breed_pack(&c, b);
    CHECK_EQ_INT(b[0], 8 | 2 | (14 << 4));
    CHECK_EQ_INT(b[1], BREED_GROW_SAVED);
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_SHEEP, b[0], b[1]), 1);
    memset(&c, 0, sizeof c);
    c.kind = CREATURE_SHEEP;
    breed_unpack(&c, b[0], b[1]);
    CHECK_EQ_INT(c.farm.wool == 14 && c.farm.shorn, 1);
    CHECK_NEAR(c.farm.grow, BREED_GROW_TIME, 1e-6);
    c.farm.grow = 1.0f; /* rounds up: a baby stays one */
    breed_pack(&c, b);
    CHECK_EQ_INT(b[1], 1);
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_PIG, 8, 3), 1);
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_PIG, 8 | 2, 3), 0);  /* shorn: a sheep's alone */
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_COW, 8 | (3 << 4), 0), 0);
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_SHEEP, 8 | 1, 0), 0); /* the pet bits */
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_SHEEP, 8, BREED_GROW_SAVED + 1), 0);
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_WOLF, 8, 1), 0);
    CHECK_EQ_INT(breed_bytes_ok(CREATURE_WOLF, 0, 0), 1);
}

static void check_draw(void)
{
    Creature c;
    CreatureDraw d[CREATURE_PIECES_MAX];
    float red[3];
    int n;

    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = CREATURE_SHEEP;
    n = creature_draws(&c, d);
    CHECK_EQ_INT(n, 1);
    CHECK_NEAR(d[0].at.step, 1.0f / CREATURE_MODEL_POS, 1e-9);
    CHECK_NEAR(d[0].at.tint[0] + d[0].at.tint[1] + d[0].at.tint[2], 3.0f, 1e-6); /* white */
    c.farm.grow = 5.0f;
    creature_draws(&c, d);
    CHECK_NEAR(d[0].at.step, BREED_BABY_SCALE / CREATURE_MODEL_POS, 1e-9); /* a lamb: half */
    c.farm.grow = 0.0f;
    c.farm.wool = (uint8_t)(BLOCK_WOOL_RED - BLOCK_WOOL_WHITE);
    creature_draws(&c, d);
    dye_tint(ITEM_DYE_WHITE + c.farm.wool, red);
    CHECK_NEAR(d[0].at.tint[0], red[0], 1e-6);
    CHECK_NEAR(d[0].at.tint[1], red[1], 1e-6);
    CHECK_NEAR(d[0].at.tint[2], red[2], 1e-6);
    c.farm.shorn = true;
    creature_draws(&c, d);
    CHECK_EQ_INT(d[0].at.tint[0] != red[0] || d[0].at.tint[1] != red[1], 1); /* shorn: its skin */
    c.kind = CREATURE_COW;
    c.farm.wool = 0;
    c.farm.shorn = false;
    creature_draws(&c, d);
    CHECK_NEAR(d[0].at.tint[0] + d[0].at.tint[1] + d[0].at.tint[2], 3.0f, 1e-6);
}

/* Record i of the file in s_buf. */
static uint8_t *rec(int i)
{
    return s_buf + 12 + i * SAVE_CREATURE_BYTES;
}

static void reseal(size_t n)
{
    put32(s_buf + n - 4, save_crc32(s_buf, n - 4));
}

static void check_save(void)
{
    size_t n;

    /* Version 3 keeps a lamb, a dyed shorn sheep and a piglet. */
    floor_world(BLOCK_GRASS);
    put(0, CREATURE_SHEEP, 2.5f, 2.5f)->farm.grow = 100.0f;
    put(1, CREATURE_SHEEP, 3.5f, 2.5f)->farm.wool = 11;
    s_cs.c[1].farm.shorn = true;
    put(2, CREATURE_PIG, 4.5f, 2.5f)->farm.grow = BREED_GROW_TIME;
    put(3, CREATURE_COW, 5.5f, 2.5f)->farm.love = 9.0f; /* not kept */
    n = save_creatures_pack(&s_cs, s_buf);
    CHECK_EQ_INT((int)get32(s_buf + 4), 3);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_back), 1);
    CHECK_NEAR(s_back.c[0].farm.grow, 100.0f, 1e-6);
    CHECK_EQ_INT(s_back.c[1].farm.wool == 11 && s_back.c[1].farm.shorn && !s_back.c[0].farm.shorn, 1);
    CHECK_NEAR(s_back.c[2].farm.grow, BREED_GROW_TIME, 1e-6);
    CHECK_NEAR(s_back.c[3].farm.love + s_back.c[3].farm.grow, 0.0f, 1e-6);
    /* A file of version 2 (before PLAY-6): grown, white, woolly. */
    floor_world(BLOCK_GRASS);
    put(0, CREATURE_SHEEP, 2.5f, 2.5f);
    put(1, CREATURE_PIG, 3.5f, 2.5f);
    n = save_creatures_pack(&s_cs, s_buf);
    put32(s_buf + 4, 2u);
    reseal(n);
    memset(&s_back, 0xFF, sizeof s_back);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_back), 1);
    CHECK_EQ_INT(creatures_live(&s_back), 2);
    CHECK_EQ_INT(s_back.c[0].farm.wool == 0 && !s_back.c[0].farm.shorn && !breed_baby(&s_back.c[0]), 1);
    CHECK_EQ_INT(breed_baby(&s_back.c[1]), 0);
    rec(0)[2] = 8; /* version 2 knew no farm bytes */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    put32(s_buf + 4, 3u); /* version 3 does */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    rec(1)[2] = 8 | 2; /* a shorn pig: never */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    rec(1)[2] = 0;
    put32(s_buf + 4, 4u); /* version 4 is unknown */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
}

/* Kills animal k with a hand in a survival world; how many drops there are, *wool the wool's. */
static int kill(int k, int *wool)
{
    static Dropped drops;
    GameRules r;
    Hotbar hb;
    int t, n = 0;

    gamerules_new(&r);
    memset(&hb, 0, sizeof hb);
    dropped_init(&drops);
    for (t = 0; t < 20 && s_cs.c[k].live; t++) {
        s_cs.c[k].hurt = 0.0f;
        use_hit(&drops, &s_cs, &hb, &r, k, 1.0f, 0.0f);
    }
    *wool = BLOCK_AIR;
    for (t = 0; t < DROPPED_MAX; t++)
        if (drops.d[t].live) {
            int id = drops.d[t].id;
            n++;
            if (id >= BLOCK_WOOL_WHITE && id < BLOCK_WOOL_WHITE + 16)
                *wool = id;
        }
    return n;
}

static void check_kill(void)
{
    int wool;

    floor_world(BLOCK_GRASS);
    put(0, CREATURE_SHEEP, 2.5f, 2.5f)->farm.wool = (uint8_t)(BLOCK_WOOL_RED - BLOCK_WOOL_WHITE);
    CHECK_EQ_INT(kill(0, &wool) >= 2, 1); /* mutton and wool */
    CHECK_EQ_INT(wool, BLOCK_WOOL_RED);
    put(1, CREATURE_SHEEP, 2.5f, 2.5f)->farm.shorn = true;
    CHECK_EQ_INT(kill(1, &wool) >= 1 && wool == BLOCK_AIR, 1); /* mutton alone */
    put(2, CREATURE_COW, 2.5f, 2.5f)->farm.grow = 50.0f;
    CHECK_EQ_INT(kill(2, &wool), 0); /* a calf: nothing */
}

void test_breed(void)
{
    check_feed();
    check_breed();
    check_walk_and_kinds();
    check_cap();
    check_wool();
    check_bytes();
    check_draw();
    check_save();
    check_kill();
}
