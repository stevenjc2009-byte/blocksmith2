#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "blocktex_internal.h"
#include "creature.h"
#include "creature_mesh.h"
#include "item.h"
#include "monster.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "structure_templates.h"
#include "test.h"
#include "test_pet.h"
#include "vill.h"

/* vil- group (row 9-19): villagers made only in villages, at their houses'
 * doors, once; home at night and still, out by day, back from far; the one
 * trading stands; saved with the world; their body, health and tiles. The
 * trades are test_trade.c. */

#define FRAME (1.0f / 30.0f)

static VillagePlan s_plan;
static Creatures s_b;
static uint8_t s_buf[SAVE_CREATURES_SIZE(CREATURE_MAX, CREATURE_REGIONS_MAX)];

static void build(int i, int tmpl, int rot, int x0, int z0)
{
    s_plan.b[i].tmpl = (uint8_t)tmpl;
    s_plan.b[i].rot = (uint8_t)rot;
    s_plan.b[i].x0 = x0;
    s_plan.b[i].z0 = z0;
}

/* A village about (8, 8) of region (0, 0) for seed: a well, two houses and a
 * hut with doors, a farm and a shed without. */
static void plan(uint32_t seed)
{
    memset(&s_plan, 0, sizeof s_plan);
    s_plan.valid = true;
    s_plan.cx = 8;
    s_plan.cz = 8;
    build(0, TMPL_WELL, 0, 7, 7);
    build(1, TMPL_HOUSE_SMALL, 0, 0, 0);
    build(2, TMPL_HUT, 2, 14, 2);
    build(3, TMPL_FARM, 0, 0, 16);
    build(4, TMPL_HOUSE_LARGE, 1, 16, 14);
    build(5, TMPL_SHED, 3, -6, 6);
    s_plan.nbuild = 6;
    village_cache_put(seed, 0, 0, &s_plan);
}

static int keep(int times, float px, float pz)
{
    int k, made = 0;

    for (k = 0; k < times; k++)
        made += vills_keep(&pt_cs, &pt_w, px, pz);
    return made;
}

static Creature *find_house(int house)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++)
        if (vill_is(&pt_cs.c[k]) && pt_cs.c[k].owner == house)
            return &pt_cs.c[k];
    return NULL;
}

static void vill_spawn(void)
{
    uint32_t seed = 0x7111u;
    float ox, oz, ix, iz;
    int i, doors = 0;
    Creature *c;

    pt_world(seed);
    plan(seed);
    for (i = 0; i < s_plan.nbuild; i++)
        doors += vill_home(&s_plan, i, &ox, &oz, &ix, &iz);
    CHECK_EQ_INT(doors, 3); /* the houses and the hut */
    CHECK_EQ_INT(keep(49, -20.5f, -20.5f), 3);
    CHECK_EQ_INT(vills_live(&pt_cs), 3);
    for (i = 0; i < s_plan.nbuild; i++) {
        c = find_house(i);
        if (!vill_home(&s_plan, i, &ox, &oz, &ix, &iz)) {
            CHECK_EQ_INT(c == NULL, 1); /* none for the well, farm or shed */
            continue;
        }
        CHECK_EQ_INT(c != NULL, 1);
        if (c == NULL)
            continue;
        CHECK_NEAR(c->x, ox, 0.001f); /* on the path at its door */
        CHECK_NEAR(c->z, oz, 0.001f);
        CHECK_NEAR(c->y, 11.0f, 0.001f);
        CHECK_EQ_INT(c->collar, VILL_JOBLESS); /* its job comes from a work block (test_vill_work.c) */
    }
    /* Once: no more however long the keeper looks. */
    CHECK_EQ_INT(keep(4 * 49, -20.5f, -20.5f), 0);
    CHECK_EQ_INT(vills_live(&pt_cs), 3);
    /* One killed comes back only once the player is VILL_NEAR or more away. */
    find_house(2)->live = false;
    CHECK_EQ_INT(keep(2 * 49, 8.5f, 8.5f), 0);
    CHECK_EQ_INT(keep(49, -20.5f, -20.5f), 1);
    CHECK_EQ_INT(find_house(2) != NULL, 1);
    /* No plan made for this seed: no villagers, and none planned here. */
    pt_world(seed + 1);
    CHECK_EQ_INT(keep(3 * 49, -20.5f, -20.5f), 0);
    CHECK_EQ_INT(vills_live(&pt_cs), 0);
    CHECK_EQ_INT(village_cached(seed + 1, 0, 0), 0);
    /* Too far from the middle: none. */
    pt_world(seed);
    CHECK_EQ_INT(vill_plan_at(seed, 8.5f, 8.5f) == NULL, 0);
    CHECK_EQ_INT(vill_plan_at(seed, 8.5f + VILL_OWN + 2.0f, 8.5f) == NULL, 1);
}

static void frames(float secs, bool night, int trading, float px, float pz)
{
    int k;

    for (k = 0; k < (int)(secs / FRAME); k++) {
        vills_step(&pt_cs, &pt_w, night, trading, px, pz, FRAME);
        creatures_think(&pt_cs, &pt_w, FRAME);
        creatures_step(&pt_cs, &pt_w, FRAME);
    }
}

static float away(const Creature *c, float x, float z)
{
    return sqrtf((c->x - x) * (c->x - x) + (c->z - z) * (c->z - z));
}

static void vill_days(void)
{
    uint32_t seed = 0x7112u;
    float ox, oz, ix, iz, x, z;
    Creature *c;

    pt_world(seed);
    plan(seed);
    CHECK_EQ_INT(vill_home(&s_plan, 1, &ox, &oz, &ix, &iz), 1);
    CHECK_NEAR(fabsf(ix - ox) + fabsf(iz - oz), 2.0f, 0.001f); /* two cells in, through the doorway */
    /* Night: from the middle to its door, in, and still there till morning. */
    c = vill_make(&pt_cs, &pt_w, 8, 10, VILL_SCRIBE, 1, 5u);
    CHECK_EQ_INT(c != NULL, 1);
    frames(25.0f, true, -1, -20.5f, -20.5f);
    CHECK_EQ_INT(away(c, ix, iz) <= VILL_AT + 0.05f, 1);
    x = c->x;
    z = c->z;
    frames(10.0f, true, -1, -20.5f, -20.5f);
    CHECK_EQ_INT(away(c, x, z) < 0.05f && !c->walking, 1);
    /* Morning: out of its door, then about the village. */
    frames(6.0f, false, -1, -20.5f, -20.5f);
    CHECK_EQ_INT(away(c, ix, iz) > 1.0f, 1);
    CHECK_EQ_INT((c->pet & (VILL_GOING_IN | VILL_GOING_OUT)) == 0, 1);
    /* By day, one far from the middle walks back toward it. */
    c->x = 8.5f - VILL_ROAM - 3.0f; /* inside the loaded land */
    c->z = 8.5f;
    frames(5.0f, false, -1, -20.5f, -20.5f);
    CHECK_EQ_INT(away(c, 8.5f, 8.5f) < VILL_ROAM + 3.0f - 3.0f, 1);
    /* The one trading stands, facing the player. */
    c->x = 4.5f;
    c->z = 4.5f;
    frames(3.0f, false, (int)(c - pt_cs.c), 4.5f, 8.5f);
    CHECK_EQ_INT(away(c, 4.5f, 4.5f) < 0.05f && !c->walking, 1);
    CHECK_NEAR(c->yaw, 1.5707963f, 0.01f);
    CHECK_EQ_INT(vill_can_trade(&pt_cs, (int)(c - pt_cs.c), 4.5f, 8.5f), 1);
    CHECK_EQ_INT(vill_can_trade(&pt_cs, (int)(c - pt_cs.c), 4.5f, 4.5f + VILL_TRADE_REACH + 1.0f), 0);
    CHECK_EQ_INT(vill_can_trade(&pt_cs, -1, 4.5f, 4.5f) || vill_can_trade(&pt_cs, CREATURE_MAX, 4.5f, 4.5f), 0);
    c->live = false;
    CHECK_EQ_INT(vill_can_trade(&pt_cs, (int)(c - pt_cs.c), 4.5f, 8.5f), 0);
}

static void vill_save(void)
{
    size_t n;
    uint8_t *p;
    Creature *c;

    pt_world(0x7113u);
    vill_make(&pt_cs, &pt_w, 2, 3, VILL_HERDER, 7, 11u);
    vill_make(&pt_cs, &pt_w, 4, 3, VILL_GROWER, VILLAGE_MAX_BUILD - 1, 12u);
    vill_make(&pt_cs, &pt_w, 8, 3, VILL_JOBLESS, 3, 14u); /* a jobless one: its 15 is kept */
    pt_at(3, CREATURE_PIG, 6.5f, 3.5f, 13u);
    pt_cs.c[0].pet = VILL_GOING_IN; /* not kept */
    n = save_creatures_pack(&pt_cs, s_buf);
    CHECK_EQ_INT(get32(s_buf + 4), 3); /* no new version for villagers (PLAY-6's 3) */
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(vills_live(&s_b), 3);
    c = &s_b.c[0];
    CHECK_EQ_INT(c->kind == CREATURE_VILLAGER && c->collar == VILL_HERDER && c->owner == 7 && c->pet == 0, 1);
    c = &s_b.c[1];
    CHECK_EQ_INT(c->kind == CREATURE_VILLAGER && c->collar == VILL_GROWER && c->owner == VILLAGE_MAX_BUILD - 1, 1);
    c = &s_b.c[2];
    CHECK_EQ_INT(c->kind == CREATURE_VILLAGER && c->collar == VILL_JOBLESS && c->owner == 3, 1);
    CHECK_EQ_INT(s_b.c[3].kind == CREATURE_PIG && s_b.c[3].collar == 0, 1);
    {
        static uint8_t again[sizeof s_buf];

        CHECK_EQ_INT(save_creatures_pack(&s_b, again) == n && memcmp(again, s_buf, n) == 0, 1);
    }
    /* Bytes no game writes are refused: each made bad, then put back. */
    {
        static const uint8_t bad[][3] = {
            { 0, 0x00, 7 },                 /* a villager with no villager bit */
            { 0, 0x05, 7 },                 /* tamed too */
            { 0, 0x0C, 7 },                 /* bit 3 */
            { 0, 0x44, 7 },                 /* job 4 */
            { 0, 0xE4, 7 },                 /* job 14 (only 15 is jobless) */
            { 0, 0x34, VILLAGE_MAX_BUILD }, /* no such house */
            { 3, 0x04, 0 },                 /* a pig with the villager bit */
        };
        int k;

        for (k = 0; k < (int)(sizeof bad / sizeof bad[0]); k++) {
            uint8_t was2, was3;

            p = s_buf + 12 + bad[k][0] * SAVE_CREATURE_BYTES;
            was2 = p[2];
            was3 = p[3];
            p[2] = bad[k][1];
            p[3] = bad[k][2];
            put32(s_buf + n - 4, save_crc32(s_buf, n - 4));
            CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
            p[2] = was2;
            p[3] = was3;
        }
        put32(s_buf + n - 4, save_crc32(s_buf, n - 4));
        CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
        put32(s_buf + 4, 1u); /* version 1 had no villagers */
        put32(s_buf + n - 4, save_crc32(s_buf, n - 4));
        CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    }
}

static void vill_body(void)
{
    static MeshVertex v[CREATURE_VERTS_MAX];
    Creature c;
    float red[VILL_JOBS];
    int job, j, x, y, clear = 0, solid = 0;

    CHECK_EQ_INT(creature_health(CREATURE_VILLAGER), VILL_HEALTH);
    CHECK_EQ_INT(creature_animal(CREATURE_VILLAGER) && !monster_is(CREATURE_VILLAGER), 1);
    CHECK_NEAR(creature_half(CREATURE_VILLAGER), 0.3f, 0.001f);
    CHECK_NEAR(creature_height(CREATURE_VILLAGER), 1.9f, 0.001f);
    /* vil- found these 0 (the pets' widths missing from the table). */
    CHECK_EQ_INT(creature_half(CREATURE_WOLF) > 0.2f && creature_half(CREATURE_CAT) > 0.2f, 1);
    CHECK_EQ_INT(CREATURE_VILLAGER_PARTS <= CREATURE_PARTS_MAX, 1);
    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = CREATURE_VILLAGER;
    c.y = 11.0f;
    for (job = 0; job < VILL_JOBS; job++) {
        c.collar = (uint8_t)job;
        CHECK_EQ_INT(creature_mesh(v, &c), CREATURE_VILLAGER_PARTS * MESH_BLOCK_VERTS);
        red[job] = v[0].r + 2.0f * v[0].g + 4.0f * v[0].b; /* the robe's colour */
        for (j = 0; j < job; j++)
            CHECK_EQ_INT(fabsf(red[j] - red[job]) > 0.05f, 1); /* each job its own outfit */
        CHECK_EQ_INT(vill_job_name(job)[0] != '\0', 1);
    }
    CHECK_EQ_INT(vill_job_name(VILL_JOBS)[0], '\0');
    CHECK_EQ_INT(vill_job_name(VILL_JOBLESS)[0], '\0'); /* jobless: no name, no outfit colour */
    CHECK_EQ_INT(item_is(ITEM_EMERALD) && item_tile(ITEM_EMERALD) == TILE_EMERALD, 1);
    CHECK_EQ_INT(TILE_VILL_FIRST >= TILE_SPARE_FIRST + 200 && TILE_VILL_END <= TILE_SPARE_FIRST + 240, 1);
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            uint32_t t = blocktex_spare_texel(TILE_EMERALD, x, y);

            clear += (t & 0xFF) == 0;
            solid += (t & 0xFF) == 0xFF;
            CHECK_EQ_INT(blocktex_spare_texel(TILE_VILL_FACE, x, y) & 0xFF, 0xFF);
        }
    CHECK_EQ_INT(clear > 0 && solid > 40 && clear + solid == 256, 1);
    /* Next houses take next jobs. */
    CHECK_EQ_INT(vill_house_job(&s_plan, 0) != vill_house_job(&s_plan, 1), 1);
}

void test_vill(void)
{
    vill_spawn();
    vill_days();
    vill_save();
    vill_body();
}
