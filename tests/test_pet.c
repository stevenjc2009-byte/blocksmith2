#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "creature.h"
#include "gamemode.h"
#include "item.h"
#include "monster.h"
#include "pet.h"
#include "terrain.h"
#include "test.h"
#include "test_pet.h"
#include "village.h"

/* pets- group (pet.h): taming odds, sitting, following and the teleport,
 * the wolf biting, the wolf packs and village cats, health and bones. The
 * art and boxes are test_pet_art.c, the save test_pet_save.c. */

World pt_w;
Creatures pt_cs;
static GameRules s_r;

#define FRAME (1.0f / 30.0f)

/* The cleared small world with a grass floor at y 10 (feet at 11). */
void pt_world(uint32_t seed)
{
    int x, z;

    test_world_cleared(&pt_w);
    pt_w.seed = seed;
    for (z = LO; z <= HI; z++)
        for (x = LO; x <= HI; x++) {
            world_set(&pt_w, x, 9, z, BLOCK_STONE);
            world_set(&pt_w, x, 10, z, BLOCK_GRASS);
        }
    creatures_init(&pt_cs);
}

Creature *pt_at(int i, int kind, float x, float z, uint32_t rng)
{
    Creature *c = &pt_cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = 11.0f;
    c->z = z;
    c->t = -1.0f;
    c->lit_age = CREATURE_LIGHT_REFRESH;
    c->rng = rng;
    return c;
}

static Creature *tamed_at(int i, int kind, float x, float z)
{
    Creature *c = pt_at(i, kind, x, z, 5u);

    c->pet = CREATURE_PET_TAMED;
    c->collar = PET_COLLAR_DEFAULT;
    c->owner = 0;
    return c;
}

/* One frame of the game's order: the pets, then the animals' thinking and moving. */
static void frame(float px, float pz, bool ground)
{
    pets_step(&pt_cs, &pt_w, 0, px, 11.0f, pz, ground, FRAME);
    creatures_think(&pt_cs, &pt_w, FRAME);
    creatures_step(&pt_cs, &pt_w, FRAME);
}

static float away(const Creature *c, float px, float pz)
{
    return sqrtf((c->x - px) * (c->x - px) + (c->z - pz) * (c->z - pz));
}

static void test_taming(void)
{
    Creature w, c;
    int k, tamed = 0, tries;
    uint32_t seed = 12345u;

    pt_world(1);
    pt_at(0, CREATURE_WOLF, 0.5f, 0.5f, 1u);
    CHECK_EQ_INT(pet_kind(CREATURE_WOLF) && pet_kind(CREATURE_CAT) && !pet_kind(CREATURE_PIG), 1);
    CHECK_EQ_INT(pet_tame_item(CREATURE_WOLF), ITEM_BONE);
    CHECK_EQ_INT(pet_tame_item(CREATURE_CAT), ITEM_RAW_FISH);
    /* Each bone one try in PET_TAME_ONE_IN: over 3000 wolves, about a third. */
    for (k = 0; k < 3000; k++) {
        seed = seed * 1664525u + 1013904223u;
        memset(&w, 0, sizeof w);
        w.live = true;
        w.kind = CREATURE_WOLF;
        w.rng = seed;
        tamed += pet_use(&w, ITEM_BONE, 0) == PET_USE_TAMED;
    }
    CHECK_EQ_INT(tamed > 850 && tamed < 1150, 1);
    /* The same random numbers, the same answer. */
    memset(&w, 0, sizeof w);
    memset(&c, 0, sizeof c);
    w.live = c.live = true;
    w.kind = c.kind = CREATURE_WOLF;
    w.rng = c.rng = 777u;
    for (k = 0; k < 20; k++)
        CHECK_EQ_INT(pet_use(&w, ITEM_BONE, 0), pet_use(&c, ITEM_BONE, 0));
    /* One wolf, bone after bone: a miss is smoke and keeps it wild; it is tamed within 40. */
    memset(&w, 0, sizeof w);
    w.live = true;
    w.kind = CREATURE_WOLF;
    w.rng = 4242u;
    for (tries = 1; tries < 40; tries++) {
        int got = pet_use(&w, ITEM_BONE, 3);

        if (got == PET_USE_FAILED)
            CHECK_EQ_INT(pet_tamed(&w), 0);
        else {
            CHECK_EQ_INT(got, PET_USE_TAMED);
            break;
        }
    }
    CHECK_EQ_INT(pet_tamed(&w) && w.owner == 3 && w.collar == PET_COLLAR_DEFAULT, 1);
    CHECK_EQ_INT(tries < 40, 1);
    /* Only the right food, on the right pet, wild. */
    memset(&w, 0, sizeof w);
    w.live = true;
    w.kind = CREATURE_WOLF;
    w.rng = 9u;
    CHECK_EQ_INT(pet_use(&w, ITEM_RAW_FISH, 0), PET_USE_NONE);
    CHECK_EQ_INT(pet_use(&w, BLOCK_AIR, 0), PET_USE_NONE); /* an empty hand does not sit a wild one */
    CHECK_EQ_INT(pet_use(&w, ITEM_BONE, PET_OWNERS), PET_USE_NONE); /* no such player */
    w.kind = CREATURE_CAT;
    CHECK_EQ_INT(pet_use(&w, ITEM_BONE, 0), PET_USE_NONE);
    for (tries = 0, w.rng = 3u; tries < 60 && pet_use(&w, ITEM_RAW_FISH, 0) != PET_USE_TAMED; tries++)
        ;
    CHECK_EQ_INT(pet_tamed(&w) && tries < 60, 1);
    w.kind = CREATURE_PIG;
    CHECK_EQ_INT(pet_use(&w, ITEM_BONE, 0), PET_USE_NONE);
}

static void test_sit(void)
{
    Creature *c;

    pt_world(1);
    c = tamed_at(0, CREATURE_WOLF, 3.5f, 0.5f);
    CHECK_EQ_INT(pet_sitting(c), 0);
    CHECK_EQ_INT(pet_use(c, ITEM_BONE, 0), PET_USE_NONE); /* a bone on a tamed one: nothing */
    CHECK_EQ_INT(pet_use(c, BLOCK_AIR, 1), PET_USE_NONE); /* another player's */
    CHECK_EQ_INT(pet_use(c, BLOCK_AIR, 0), PET_USE_SAT);
    CHECK_EQ_INT(pet_sitting(c), 1);
    CHECK_EQ_INT(pet_use(c, BLOCK_AIR, 0), PET_USE_STOOD);
    CHECK_EQ_INT(pet_sitting(c), 0);
    CHECK_EQ_INT(pet_use(c, BLOCK_AIR, 0), PET_USE_SAT);
    CHECK_EQ_INT(pet_use(c, BLOCK_AIR, 0), PET_USE_STOOD);
    c = tamed_at(1, CREATURE_CAT, 3.5f, 0.5f);
    CHECK_EQ_INT(pet_use(c, BLOCK_AIR, 0), PET_USE_SAT);
}

static void test_follow(void)
{
    Creature *c, *cat, *wild, *other;
    float start, min = 99.0f;
    int k;

    pt_world(1);
    c = tamed_at(0, CREATURE_WOLF, 9.5f, 0.5f);
    cat = tamed_at(1, CREATURE_CAT, 0.5f, 9.5f);
    wild = pt_at(2, CREATURE_WOLF, -9.5f, 0.5f, 6u);
    other = tamed_at(3, CREATURE_WOLF, 0.5f, -9.5f);
    other->owner = 1; /* another player's */
    start = away(c, 0.5f, 0.5f);
    for (k = 0; k < 6 * 30; k++) {
        frame(0.5f, 0.5f, true);
        min = away(c, 0.5f, 0.5f) < min ? away(c, 0.5f, 0.5f) : min;
        if (k == 60) { /* two seconds: well on its way, and facing its owner */
            CHECK_EQ_INT(away(c, 0.5f, 0.5f) < start - 2.5f, 1);
            CHECK_EQ_INT(c->x < 9.5f && fabsf(c->z - 0.5f) < 1.5f, 1);
        }
    }
    CHECK_EQ_INT(min <= PET_FOLLOW_FAR + 0.5f, 1);
    CHECK_EQ_INT(away(c, 0.5f, 0.5f) < PET_FOLLOW_FAR + 3.0f, 1);
    CHECK_EQ_INT(away(cat, 0.5f, 0.5f) < PET_FOLLOW_FAR + 3.0f, 1); /* a cat follows too */
    CHECK_EQ_INT(cat->z < 9.5f, 1);
    CHECK_EQ_INT(away(wild, 0.5f, 0.5f) > PET_FOLLOW_FAR + 3.0f, 1); /* a wild one wanders, never comes */
    CHECK_EQ_INT(fabsf(other->z - -9.5f) < 4.0f, 1);
    CHECK_EQ_INT(c->live && cat->live, 1);

    /* Sitting: stays where it is, however long and far. */
    pt_world(1);
    c = tamed_at(0, CREATURE_WOLF, 9.5f, 0.5f);
    cat = tamed_at(1, CREATURE_CAT, 0.5f, 9.5f);
    pet_use(c, BLOCK_AIR, 0);
    pet_use(cat, BLOCK_AIR, 0);
    for (k = 0; k < 6 * 30; k++)
        frame(0.5f, 0.5f, true);
    CHECK_NEAR(c->x, 9.5f, 0.05f);
    CHECK_NEAR(c->z, 0.5f, 0.05f);
    CHECK_NEAR(cat->z, 9.5f, 0.05f);
    CHECK_EQ_INT(pet_sitting(c) && pet_sitting(cat), 1);
    /* Stood up, it comes. */
    pet_use(c, BLOCK_AIR, 0);
    for (k = 0; k < 4 * 30; k++)
        frame(0.5f, 0.5f, true);
    CHECK_EQ_INT(away(c, 0.5f, 0.5f) < 6.5f, 1);
}

static void test_teleport(void)
{
    Creature *c;
    float x, z;

    pt_world(1);
    c = tamed_at(0, CREATURE_WOLF, 20.5f, 0.5f); /* 20 blocks off, the owner on the ground */
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, true, FRAME);
    CHECK_EQ_INT(away(c, 0.5f, 0.5f) < 3.1f && away(c, 0.5f, 0.5f) > 0.5f, 1);
    CHECK_NEAR(c->y, 11.0f, 0.01f);
    c = tamed_at(0, CREATURE_WOLF, 20.5f, 0.5f); /* the owner in the air: it waits */
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, false, FRAME);
    CHECK_NEAR(c->x, 20.5f, 0.001f);
    c = tamed_at(0, CREATURE_WOLF, 11.5f, 0.5f); /* 11 blocks: walks, no jump */
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, true, FRAME);
    CHECK_NEAR(c->x, 11.5f, 0.001f);
    CHECK_NEAR(c->z, 0.5f, 0.001f);
    CHECK_EQ_INT(c->walking, 1);
    c = tamed_at(0, CREATURE_WOLF, 12.9f, 0.5f); /* just over 12 */
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, true, FRAME);
    CHECK_EQ_INT(away(c, 0.5f, 0.5f) < 3.1f, 1);
    c = tamed_at(0, CREATURE_CAT, -25.5f, -25.5f); /* a cat too */
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, true, FRAME);
    CHECK_EQ_INT(away(c, 0.5f, 0.5f) < 3.1f, 1);
    c = tamed_at(0, CREATURE_WOLF, 20.5f, 0.5f); /* sitting: stays put */
    pet_use(c, BLOCK_AIR, 0);
    x = c->x;
    z = c->z;
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, true, FRAME);
    CHECK_NEAR(c->x, x, 0.001f);
    CHECK_NEAR(c->z, z, 0.001f);
    c = tamed_at(0, CREATURE_WOLF, 20.5f, 0.5f); /* another's: stays put */
    c->owner = 2;
    pets_step(&pt_cs, &pt_w, 0, 0.5f, 11.0f, 0.5f, true, FRAME);
    CHECK_NEAR(c->x, 20.5f, 0.001f);
}

static void test_bite(void)
{
    Creature *wolf, *cat;
    int g, k;

    pt_world(1);
    wolf = tamed_at(0, CREATURE_WOLF, 1.5f, 0.5f);
    cat = tamed_at(1, CREATURE_CAT, 0.5f, 1.5f);
    pt_at(2, CREATURE_GHOUL, 6.5f, 0.5f, 8u);
    g = 2;
    pt_cs.c[g].think = 1000.0f;
    pt_cs.owner_foe = g + 1; /* it hurt the player */
    for (k = 0; k < 4 * 30; k++)
        frame(0.5f, 0.5f, true);
    CHECK_EQ_INT(pt_cs.c[g].harm > 0 || !pt_cs.c[g].live, 1); /* the wolf bit it */
    CHECK_EQ_INT(wolf->foe == g + 1 || !pt_cs.c[g].live, 1);
    CHECK_EQ_INT(cat->foe, 0); /* a cat never goes for it */
    CHECK_EQ_INT(cat->harm, 0);
    CHECK_EQ_INT(pt_cs.owner_foe, 0); /* taken once */
    /* Dead, the wolf lets go of it. */
    pt_cs.c[g].live = false;
    frame(0.5f, 0.5f, true);
    CHECK_EQ_INT(wolf->foe, 0);
    /* A sitting wolf stays sat. */
    pt_world(1);
    wolf = tamed_at(0, CREATURE_WOLF, 1.5f, 0.5f);
    pet_use(wolf, BLOCK_AIR, 0);
    pt_at(1, CREATURE_GHOUL, 4.5f, 0.5f, 8u);
    pt_cs.c[1].think = 1000.0f;
    pt_cs.owner_foe = 2;
    for (k = 0; k < 60; k++)
        frame(0.5f, 0.5f, true);
    CHECK_NEAR(wolf->x, 1.5f, 0.05f);
    CHECK_EQ_INT(pt_cs.c[1].harm, 0);
    /* A monster that hits the player is the owner's foe (monsters_hunt). */
    pt_world(1);
    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
    pt_at(0, CREATURE_GHOUL, 1.2f, 0.5f, 8u);
    for (k = 0; k < 60 && pt_cs.owner_foe == 0; k++)
        monsters_hunt(&pt_cs, &s_r, true, 0.5f, 11.0f, 0.5f, FRAME);
    CHECK_EQ_INT(pt_cs.owner_foe, 1);
}

static void test_health_drops(void)
{
    Creature *c;
    int k, seen[3] = { 0, 0, 0 };

    pt_world(1);
    CHECK_EQ_INT(creature_health(CREATURE_WOLF), PET_WOLF_HEALTH);
    CHECK_EQ_INT(creature_health(CREATURE_CAT), PET_CAT_HEALTH);
    c = pt_at(0, CREATURE_WOLF, 2.5f, 2.5f, 1u);
    CHECK_EQ_INT(creature_hit(&pt_cs, 0, 4, 1.0f, 0.0f), CREATURE_HIT_HURT);
    c->hurt = 0.0f;
    CHECK_EQ_INT(creature_hit(&pt_cs, 0, 4, 1.0f, 0.0f), CREATURE_HIT_KILLED);
    CHECK_EQ_INT(c->live, 0);
    CHECK_EQ_INT(creature_meat(CREATURE_WOLF), BLOCK_AIR);
    CHECK_EQ_INT(creature_extra(CREATURE_GHOUL), ITEM_BONE);
    for (k = 0; k < 600; k++) {
        int n = creature_extra_count(CREATURE_GHOUL, (uint32_t)k * 7919u + 13u);

        CHECK_EQ_INT(n >= 0 && n <= 2, 1);
        seen[n < 3 ? n : 0]++;
    }
    CHECK_EQ_INT(seen[0] > 0 && seen[1] > 0 && seen[2] > 0, 1);
    CHECK_EQ_INT(creature_extra_count(CREATURE_WOLF, 5u), 0);
    CHECK_EQ_INT(item_is(ITEM_BONE) && ITEM_BONE >= ITEM_SWORD_ENCH_END && ITEM_BONE < ITEM_END, 1);
    CHECK_EQ_INT(item_tile(ITEM_BONE), TILE_BONE);
    CHECK_EQ_INT(creature_animal(CREATURE_WOLF) && creature_animal(CREATURE_CAT), 1);
    CHECK_EQ_INT(monster_is(CREATURE_WOLF) || monster_is(CREATURE_CAT), 0);
}

void test_pet(void)
{
    test_taming();
    test_sit();
    test_follow();
    test_teleport();
    test_bite();
    test_health_drops();
}
