#include <math.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "player.h"
#include "save.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "test.h"
#include "test_wild.h"
#include "wild.h"

/* WORLD-5: a saddled horse ridden (ahead, turned, over a step and not a
 * wall, the camera its way, still of itself), got off (beside it, else the
 * other side, else where it sits) and saved; a rabbit's hop (wild.h). */

static uint8_t s_buf[SAVE_CREATURES_SIZE(CREATURE_MAX, CREATURE_REGIONS_MAX)];

/* Ride horse 0 for n frames, the pad at (up, right). */
static void ride(int n, float up, float right)
{
    int f;

    for (f = 0; f < n; f++) {
        horse_ride(&s_cs.c[0], &s_w, up, right, DT);
        creatures_think(&s_cs, &s_w, DT);
        creatures_step(&s_cs, &s_w, DT);
    }
}

static void wild_t_ride(void)
{
    Creature *c;
    float was, cy, top;
    int k;

    wild_floor(BLOCK_STONE, BIOME_PLAINS);
    c = wild_put(0, CREATURE_HORSE, -10.5f, L + 1.0f, 0.5f);
    c->saddled = c->ridden = true;
    ride(30, 1.0f, 0.0f); /* yaw 0: ahead is +x */
    CHECK_EQ_INT(c->x > -10.5f + 3.0f, 1);
    CHECK_NEAR(c->z, 0.5f, 0.05f);
    was = c->x;
    ride(30, 0.0f, 0.0f); /* let go: it slows to a stop */
    ride(10, 0.0f, 0.0f);
    CHECK_EQ_INT(fabsf(c->vx) < 0.5f && c->x - was < 3.0f, 1);
    ride(30, 0.0f, 1.0f); /* the pad right a second: turned right, by the turn rate */
    CHECK_NEAR(c->yaw, WILD_HORSE_TURN * 30.0f * DT, 0.01f);
    was = c->z;
    ride(20, 1.0f, 0.0f); /* now ahead is toward +z, yaw growing right */
    CHECK_EQ_INT(c->z > was + 1.0f, 1);
    /* The camera set to horse_view_yaw() looks the horse's way, every way. */
    for (k = 0; k < 8; k++) {
        c->yaw = -3.0f + 0.8f * (float)k;
        cy = horse_view_yaw(c);
        CHECK_NEAR(sinf(cy), cosf(c->yaw), 0.001f);
        CHECK_NEAR(-cosf(cy), sinf(c->yaw), 0.001f);
    }
    /* A block in its way: over it. */
    c = wild_put(0, CREATURE_HORSE, -10.5f, L + 1.0f, 8.5f);
    c->saddled = c->ridden = true;
    world_set(&s_w, -7, L + 1, 8, BLOCK_STONE);
    ride(60, 1.0f, 0.0f);
    CHECK_EQ_INT(c->x > -5.0f, 1);
    /* A wall two high: not over it. */
    c = wild_put(0, CREATURE_HORSE, -10.5f, L + 1.0f, -8.5f);
    c->saddled = c->ridden = true;
    world_set(&s_w, -7, L + 1, -9, BLOCK_STONE);
    world_set(&s_w, -7, L + 2, -9, BLOCK_STONE);
    for (k = 0, top = c->y; k < 60; k++) { /* it never jumps at it either */
        ride(1, 1.0f, 0.0f);
        top = c->y > top ? c->y : top;
    }
    CHECK_EQ_INT(c->x < -7.0f, 1);
    CHECK_EQ_INT(top < L + 1.1f, 1);
    /* Ridden, it does not wander off of itself. */
    c = wild_put(0, CREATURE_HORSE, 10.5f, L + 1.0f, 10.5f);
    c->ridden = true;
    c->think = 0.0f;
    ride(90, 0.0f, 0.0f);
    CHECK_NEAR(c->x, 10.5f, 0.01f);
    CHECK_NEAR(c->z, 10.5f, 0.01f);
}

static void wild_t_get_off(void)
{
    Player p;
    Creature *c;
    float d;

    wild_floor(BLOCK_STONE, BIOME_PLAINS);
    c = wild_put(0, CREATURE_HORSE, 0.5f, L + 1.0f, 0.5f);
    c->saddled = c->ridden = true;
    memset(&p, 0, sizeof p);
    horse_seat(c, &p);
    CHECK_NEAR(p.y, L + 1.0f + WILD_HORSE_SEAT, 0.001f);
    CHECK_NEAR(p.x, 0.5f, 0.001f);
    horse_get_off(c, &s_w, &p); /* open land: beside it, to its right (+z at yaw 0) */
    CHECK_EQ_INT(c->ridden, 0);
    CHECK_EQ_INT(player_fits(&s_w, p.x, p.y, p.z), 1);
    CHECK_EQ_INT(p.z > 0.5f && fabsf(p.x - 0.5f) < 0.01f, 1);
    d = fabsf(p.z - c->z);
    CHECK_EQ_INT(d >= creature_half(CREATURE_HORSE) + PLAYER_HALF, 1);
    /* Its right walled: its left. */
    world_set(&s_w, 0, L + 1, 1, BLOCK_STONE);
    world_set(&s_w, 0, L + 2, 1, BLOCK_STONE);
    world_set(&s_w, 0, L + 3, 1, BLOCK_STONE);
    horse_get_off(c, &s_w, &p);
    CHECK_EQ_INT(p.z < 0.5f && player_fits(&s_w, p.x, p.y, p.z), 1);
    /* Walled in all round, high: where it sits. */
    world_set(&s_w, 0, L + 1, -1, BLOCK_STONE);
    world_set(&s_w, 0, L + 2, -1, BLOCK_STONE);
    world_set(&s_w, 0, L + 3, -1, BLOCK_STONE);
    world_set(&s_w, 1, L + 1, 0, BLOCK_STONE);
    world_set(&s_w, 1, L + 2, 0, BLOCK_STONE);
    world_set(&s_w, 1, L + 3, 0, BLOCK_STONE);
    world_set(&s_w, -1, L + 1, 0, BLOCK_STONE);
    world_set(&s_w, -1, L + 2, 0, BLOCK_STONE);
    world_set(&s_w, -1, L + 3, 0, BLOCK_STONE);
    horse_get_off(c, &s_w, &p);
    CHECK_NEAR(p.x, 0.5f, 0.001f);
    CHECK_NEAR(p.z, 0.5f, 0.001f);
}

static void reseal(size_t n)
{
    put32(s_buf + n - 4, save_crc32(s_buf, n - 4));
}

static void wild_t_save(void)
{
    static Creatures back;
    size_t n;
    uint8_t *r1;

    wild_floor(BLOCK_STONE, BIOME_PLAINS);
    wild_put(0, CREATURE_HORSE, 0.5f, 12.0f, 0.5f)->saddled = true;
    wild_put(1, CREATURE_HORSE, 2.5f, 12.0f, 0.5f);
    wild_put(2, CREATURE_RABBIT, 4.5f, 12.0f, 0.5f);
    wild_put(3, CREATURE_FISH, 6.5f, 12.0f, 0.5f);
    s_cs.c[0].ridden = true; /* not kept: no one rides in a world just loaded */
    n = save_creatures_pack(&s_cs, s_buf);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &back), 1);
    CHECK_EQ_INT(creatures_live(&back), 4);
    CHECK_EQ_INT(back.c[0].kind == CREATURE_HORSE && back.c[0].saddled && !back.c[0].ridden, 1);
    CHECK_EQ_INT(back.c[1].kind == CREATURE_HORSE && !back.c[1].saddled, 1);
    CHECK_EQ_INT(back.c[2].kind == CREATURE_RABBIT && back.c[3].kind == CREATURE_FISH, 1);
    r1 = s_buf + 12;
    CHECK_EQ_INT(r1[2], 8);
    r1[2] = 4; /* any other bit: refused */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    r1[2] = 8;
    r1[3] = 1; /* an owner: refused */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    r1[3] = 0;
    put32(s_buf + 4, 2u); /* a saddle in a version 2 file: refused */
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    put32(s_buf + 4, 3u);
    reseal(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
}

static void wild_t_hop(void)
{
    Creature *c;

    wild_floor(BLOCK_STONE, BIOME_PLAINS);
    c = wild_put(0, CREATURE_RABBIT, 0.5f, L + 1.0f, 0.5f);
    c->walking = true;
    c->vx = 1.0f;
    wild_rabbit_hop(c, &s_w);
    CHECK_NEAR(c->vy, WILD_RABBIT_HOP, 0.0f);
    c->vy = 0.0f;
    c->y = L + 3.0f; /* in the air: no hop */
    wild_rabbit_hop(c, &s_w);
    CHECK_NEAR(c->vy, 0.0f, 0.0f);
    c->y = L + 1.0f;
    c->walking = false; /* standing: no hop */
    wild_rabbit_hop(c, &s_w);
    CHECK_NEAR(c->vy, 0.0f, 0.0f);
    c = wild_put(1, CREATURE_PIG, 3.5f, L + 1.0f, 0.5f);
    c->walking = true;
    c->vx = 1.0f;
    wild_rabbit_hop(c, &s_w);
    CHECK_NEAR(c->vy, 0.0f, 0.0f);
    /* Through the think step: a rabbit going hops. */
    c = wild_put(0, CREATURE_RABBIT, 0.5f, L + 1.0f, 0.5f);
    {
        int f, hops = 0;

        for (f = 0; f < 300; f++) {
            creatures_think(&s_cs, &s_w, DT);
            hops += s_cs.c[0].vy > WILD_RABBIT_HOP * 0.9f;
            creatures_step(&s_cs, &s_w, DT);
        }
        CHECK_EQ_INT(hops > 0, 1);
    }
}

void test_wild_ride(void)
{
    wild_t_ride();
    wild_t_get_off();
    wild_t_save();
    wild_t_hop();
}
