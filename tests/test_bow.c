#include <math.h>
#include <string.h>

#include "arrow.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "creature.h"
#include "dropped.h"
#include "item.h"
#include "recipe.h"
#include "survive_world.h"
#include "test.h"
#include "use.h"
#include "xp.h"

/* PLAY-2: the bow and arrows (arrow.h, arrow.c): the four items and their
 * pictures; the bow's and the arrows' recipes; a chicken's feathers; flint
 * from gravel; one arrow fired, taken from the hotbar then the bag, the
 * cooldown, the flight (forward, falling, gone by its time), a block
 * stopping it before a body behind it, a hit's damage, drops and
 * experience in survival and none in creative, and the picture's quad. */

static World s_w;
static Creatures s_cs;
static Dropped s_d;

static const GameRules SURV = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules CREA = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static int dropped_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

static Creature *animal(int i, int kind, float x, float y, float z)
{
    Creature *c = &s_cs.c[i];

    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->rng = 1234u + (uint32_t)i;
    return c;
}

static void bow_t_items(void)
{
    int i, t;

    CHECK_EQ_INT(ITEM_BOW > ITEM_ARMOR_END - 1 && ITEM_ARROW == ITEM_BOW + 1 &&
                 ITEM_FLINT == ITEM_ARROW + 1 && ITEM_END > ITEM_FLINT, 1); /* PLAY-3: flint and steel after it */
    for (i = ITEM_BOW; i <= ITEM_FLINT; i++) {
        CHECK_EQ_INT(item_is(i), 1);
        CHECK_EQ_INT(item_tile(i), i == ITEM_FLINT ? TILE_BOW_FIRST + 3 : TILE_BOW_FIRST + (i - ITEM_BOW)); /* tile +2 was the feather: ITM-22's own now */
        CHECK_EQ_INT(item_count_max(i), i == ITEM_BOW ? 1 : STACK_MAX);
    }
    CHECK_EQ_INT(blocktex_bow_rows_ok(), 1);
    for (t = 0; t < 5; t++) {
        int x, y, solid = 0;

        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                solid += (blocktex_bow_texel(TILE_BOW_FIRST + t, x, y) & 0xFFu) != 0;
        CHECK_EQ_INT(solid >= 12 && solid <= 120, 1);
    }
    CHECK_EQ_INT(TILE_ARROW_FLIGHT, TILE_BOW_FIRST + 4);
    CHECK_EQ_INT(blocktex_bow_texel(TILE_BOW_FIRST - 1, 7, 7), 0u);
    CHECK_EQ_INT(blocktex_bow_texel(TILE_BOW_FIRST + 5, 7, 7), 0u);
}

static void bow_t_recipes(void)
{
    int g[9] = { BLOCK_AIR, ITEM_STICK, ITEM_STRING, ITEM_STICK, BLOCK_AIR, ITEM_STRING, BLOCK_AIR, ITEM_STICK, ITEM_STRING };
    const Recipe *r = recipe_match(g);
    int a[9] = { BLOCK_AIR };

    CHECK_EQ_INT(r != NULL && r->out == ITEM_BOW && r->n == 1, 1);
    g[0] = ITEM_STRING; /* a string over the stick: not the bow's shape */
    g[1] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(g) == NULL || recipe_match(g)->out != ITEM_BOW, 1);
    g[0] = BLOCK_AIR; /* two sticks, three string: short of a stick */
    g[1] = ITEM_STICK;
    g[7] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(g) == NULL || recipe_match(g)->out != ITEM_BOW, 1);
    a[0] = ITEM_FLINT;
    a[3] = ITEM_STICK;
    a[6] = ITEM_FEATHER;
    r = recipe_match(a);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_ARROW && r->n == 4, 1);
    a[6] = BLOCK_AIR; /* no feather: no arrows */
    CHECK_EQ_INT(recipe_match(a) == NULL || recipe_match(a)->out != ITEM_ARROW, 1);
    a[6] = ITEM_FEATHER;
    a[0] = BLOCK_AIR;
    a[1] = ITEM_FLINT; /* a column further along: the same */
    a[4] = ITEM_STICK;
    a[3] = BLOCK_AIR;
    a[7] = ITEM_FEATHER;
    a[6] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(a) != NULL && recipe_match(a)->out == ITEM_ARROW, 1);
}

static void bow_t_feathers(void)
{
    int k, seen[4] = { 0 }, any = 0;

    CHECK_EQ_INT(creature_extra(CREATURE_CHICKEN), ITEM_FEATHER);
    for (k = 0; k < 400; k++) {
        int n = creature_extra_count(CREATURE_CHICKEN, (uint32_t)k * 7919u + 3u);

        seen[n >= 0 && n <= 2 ? n : 3]++;
    }
    CHECK_EQ_INT(seen[3], 0);
    CHECK_EQ_INT(seen[0] > 40 && seen[1] > 40 && seen[2] > 40, 1); /* 0, 1 and 2 all come */
    for (k = 0; k < 40; k++) { /* a chicken killed by hand in survival drops them */
        Hotbar hb;
        int h;

        dropped_init(&s_d);
        creatures_init(&s_cs);
        hotbar_init(&hb);
        animal(0, CREATURE_CHICKEN, 0.0f, 0.0f, 0.0f)->rng = (uint32_t)k * 31u + 5u;
        for (h = 0; h < 8 && s_cs.c[0].live; h++) {
            s_cs.c[0].hurt = 0.0f;
            use_hit(&s_d, &s_cs, &hb, &SURV, 0, 1.0f, 0.0f);
        }
        any += dropped_of(ITEM_FEATHER) > 0;
        CHECK_EQ_INT(dropped_of(ITEM_FEATHER) <= 2, 1);
    }
    CHECK_EQ_INT(any > 10 && any < 40, 1);
    dropped_init(&s_d); /* creative: nothing drops */
    creatures_init(&s_cs);
    for (k = 0; k < 20; k++) {
        Hotbar hb;
        int h;

        hotbar_init(&hb);
        animal(0, CREATURE_CHICKEN, 0.0f, 0.0f, 0.0f)->rng = (uint32_t)k;
        for (h = 0; h < 8 && s_cs.c[0].live; h++) {
            s_cs.c[0].hurt = 0.0f;
            use_hit(&s_d, &s_cs, &hb, &CREA, 0, 1.0f, 0.0f);
        }
    }
    CHECK_EQ_INT(dropped_of(ITEM_FEATHER), 0);
}

static void bow_t_flint(void)
{
    int x, z, yes = 0, other = 0, flint_at = -1, gravel_at = -1;

    for (x = 0; x < 100; x++)
        for (z = 0; z < 40; z++) {
            bool f = item_flint_drops(77u, x, 30, z, BLOCK_GRAVEL);

            yes += f;
            other += item_flint_drops(77u, x, 30, z, BLOCK_STONE) || item_flint_drops(77u, x, 30, z, BLOCK_DIRT) ||
                     item_flint_drops(77u, x, 30, z, BLOCK_SAND);
            CHECK_EQ_INT(f, item_flint_drops(77u, x, 30, z, BLOCK_GRAVEL)); /* the same every time */
            if (f && flint_at < 0)
                flint_at = x * 40 + z;
            if (!f && gravel_at < 0)
                gravel_at = x * 40 + z;
        }
    CHECK_EQ_INT(yes > 240 && yes < 560, 1); /* one in ten of 4000 */
    CHECK_EQ_INT(other, 0); /* gravel only */
    dropped_init(&s_d);
    use_broke(&s_d, &SURV, 77u, flint_at / 40, 30, flint_at % 40, BLOCK_GRAVEL, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(dropped_of(ITEM_FLINT), 1); /* flint, not the gravel, as Minecraft's */
    CHECK_EQ_INT(dropped_of(BLOCK_GRAVEL), 0);
    dropped_init(&s_d);
    use_broke(&s_d, &SURV, 77u, gravel_at / 40, 30, gravel_at % 40, BLOCK_GRAVEL, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(dropped_of(ITEM_FLINT), 0);
    CHECK_EQ_INT(dropped_of(BLOCK_GRAVEL), 1);
    dropped_init(&s_d);
    use_broke(&s_d, &CREA, 77u, flint_at / 40, 30, flint_at % 40, BLOCK_GRAVEL, BLOCK_AIR, BLOCK_AIR);
    CHECK_EQ_INT(dropped_of(ITEM_FLINT) + dropped_of(BLOCK_GRAVEL), 0); /* creative: nothing */
}

static void bow_t_ammo(void)
{
    Hotbar hb;
    Bag bag;

    hotbar_init(&hb);
    bag_init(&bag);
    CHECK_EQ_INT(arrow_have(&hb, &bag), 0);
    CHECK_EQ_INT(arrow_take(&hb, &bag), 0);
    bag.block[5] = ITEM_ARROW;
    bag.count[5] = 2;
    hb.block[2] = ITEM_ARROW;
    hb.count[2] = 1;
    CHECK_EQ_INT(arrow_have(&hb, &bag), 3);
    CHECK_EQ_INT(arrow_take(&hb, &bag), 1);
    CHECK_EQ_INT(hb.block[2], BLOCK_AIR); /* the hotbar's first, its slot emptied */
    CHECK_EQ_INT(bag.count[5], 2);
    CHECK_EQ_INT(arrow_take(&hb, &bag), 1);
    CHECK_EQ_INT(bag.count[5], 1);
    CHECK_EQ_INT(arrow_take(&hb, &bag), 1);
    CHECK_EQ_INT(bag.block[5], BLOCK_AIR);
    CHECK_EQ_INT(arrow_have(&hb, &bag), 0);
}

static void bow_t_fire(void)
{
    static const float east[3] = { 1.0f, 0.0f, 0.0f };
    Arrows a;
    int i;

    arrows_init(&a);
    CHECK_EQ_INT(arrows_live(&a), 0);
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 40.0f, 0.5f, east), 1);
    CHECK_EQ_INT(arrows_live(&a), 1);
    CHECK_NEAR(a.a[0].vx, ARROW_SPEED, 1e-4); /* along the crosshair: no tilt, no motion */
    CHECK_NEAR(a.a[0].vy, 0.0f, 1e-4);
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 40.0f, 0.5f, east), 0); /* cooling down */
    arrows_step(&a, &s_w, NULL, NULL, &SURV, ARROW_COOLDOWN - 0.1f, NULL);
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 40.0f, 0.5f, east), 0); /* still */
    arrows_step(&a, &s_w, NULL, NULL, &SURV, 0.2f, NULL);
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 40.0f, 0.5f, east), 1); /* ready again */
    CHECK_EQ_INT(arrows_live(&a), 2);
    for (i = 0; i < 40; i++) { /* never more than ARROW_MAX in the air */
        a.cool = 0.0f;
        arrow_fire(&a, 0.5f, 40.0f, 0.5f, east);
    }
    CHECK_EQ_INT(arrows_live(&a), ARROW_MAX);
    a.cool = 0.0f;
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 40.0f, 0.5f, east), 0);
}

static void bow_t_flight(void)
{
    static const float east[3] = { 1.0f, 0.0f, 0.0f }, up[3] = { 0.0f, 1.0f, 0.0f };
    Arrows a;
    float x0, y0;
    int i;

    test_world_cleared(&s_w);
    arrows_init(&a);
    arrow_fire(&a, 0.5f, 40.0f, 0.5f, east);
    x0 = a.a[0].x;
    y0 = a.a[0].y;
    for (i = 0; i < 10; i++)
        arrows_step(&a, &s_w, NULL, NULL, &SURV, 0.1f, NULL);
    CHECK_EQ_INT(arrows_live(&a), 1);
    CHECK_EQ_INT(a.a[0].x - x0 > 30.0f && a.a[0].x - x0 < 37.0f, 1); /* a second at 36 blocks a second */
    CHECK_EQ_INT(y0 - a.a[0].y > 3.0f && y0 - a.a[0].y < 5.5f, 1);    /* and it fell about 4 */
    CHECK_NEAR(a.a[0].z, 0.5f, 1e-4);                                 /* straight on */
    arrows_init(&a); /* fired up it is gone by its time, in the air, not before */
    arrow_fire(&a, 0.5f, 40.0f, 0.5f, up);
    for (i = 0; i < 59; i++)
        arrows_step(&a, &s_w, NULL, NULL, &SURV, 0.1f, NULL);
    CHECK_EQ_INT(arrows_live(&a), 1);
    for (i = 0; i < 3; i++)
        arrows_step(&a, &s_w, NULL, NULL, &SURV, 0.1f, NULL);
    CHECK_EQ_INT(arrows_live(&a), 0);
    arrows_init(&a); /* fired down it falls out of the world and is gone */
    {
        const float down[3] = { 0.0f, -1.0f, 0.0f };

        arrow_fire(&a, 0.5f, 3.0f, 0.5f, down);
        for (i = 0; i < 5; i++)
            arrows_step(&a, &s_w, NULL, NULL, &SURV, 0.1f, NULL);
        CHECK_EQ_INT(arrows_live(&a), 0);
    }
}

static void bow_t_block(void)
{
    static const float east[3] = { 1.0f, 0.0f, 0.0f };
    Arrows a;
    Creature *c;
    int y, z, hit;

    test_world_cleared(&s_w);
    for (y = 0; y < 3; y++)
        for (z = -1; z <= 2; z++)
            world_set(&s_w, 3, y, z, BLOCK_STONE);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    c = animal(0, CREATURE_PIG, 6.0f, 0.0f, 0.5f); /* behind the wall */
    arrows_init(&a);
    arrow_fire(&a, 0.5f, 0.8f, 0.5f, east);
    hit = arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, NULL);
    CHECK_EQ_INT(hit, 0);
    CHECK_EQ_INT(arrows_live(&a), 0); /* the wall stopped it */
    CHECK_EQ_INT(c->harm, 0);
    CHECK_EQ_INT(c->live, 1);
    world_set(&s_w, 3, 0, 0, BLOCK_AIR); /* the same shot through a hole: it reaches */
    world_set(&s_w, 3, 1, 0, BLOCK_AIR);
    world_set(&s_w, 3, 2, 0, BLOCK_AIR);
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 0.8f, 0.5f, east);
    hit = arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, NULL);
    CHECK_EQ_INT(hit, 1);
    CHECK_EQ_INT(c->harm, ARROW_HALF / 2);
}

static void bow_t_hit(void)
{
    static const float east[3] = { 1.0f, 0.0f, 0.0f };
    Arrows a;
    Creature *c;
    int xp = 0;

    test_world_cleared(&s_w);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    c = animal(0, CREATURE_PIG, 4.0f, 0.0f, 0.5f);
    arrows_init(&a);
    CHECK_EQ_INT(arrow_fire(&a, 0.5f, 0.8f, 0.5f, east), 1);
    CHECK_EQ_INT(arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, &xp), 1);
    CHECK_EQ_INT(arrows_live(&a), 0); /* it stops in what it hit */
    CHECK_EQ_INT(c->harm, 6);         /* 6 of a pig's 10 */
    CHECK_EQ_INT(c->live, 1);
    CHECK_EQ_INT(xp, 0);
    CHECK_EQ_INT(c->vx > 0.0f, 1); /* knocked away from the shooter */
    c->x = 4.0f;
    c->y = 0.0f;
    c->hurt = 0.0f; /* its flash worn off: the second kills it */
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 0.8f, 0.5f, east);
    CHECK_EQ_INT(arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, &xp), 1);
    CHECK_EQ_INT(c->live, 0);
    CHECK_EQ_INT(xp, XP_KILL_ANIMAL);
    CHECK_EQ_INT(dropped_of(ITEM_RAW_PORK) >= 1, 1);
    /* in a flash it takes none: the arrow is spent on it all the same */
    creatures_init(&s_cs);
    c = animal(0, CREATURE_PIG, 4.0f, 0.0f, 0.5f);
    c->hurt = 0.4f;
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 0.8f, 0.5f, east);
    arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, NULL);
    CHECK_EQ_INT(c->harm, 0);
    CHECK_EQ_INT(arrows_live(&a), 0);
    /* a miss: over its back, beside it, away from it */
    creatures_init(&s_cs);
    c = animal(0, CREATURE_PIG, 4.0f, 0.0f, 0.5f);
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 2.5f, 0.5f, east);
    arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, NULL);
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 0.8f, 3.5f, east);
    arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, NULL);
    a.cool = 0.0f;
    arrow_fire(&a, 8.5f, 0.8f, 0.5f, east);
    arrows_step(&a, &s_w, &s_cs, &s_d, &SURV, 0.2f, NULL);
    CHECK_EQ_INT(c->harm, 0);
    /* creative: it dies to two, drops nothing, gives no experience */
    creatures_init(&s_cs);
    dropped_init(&s_d);
    xp = 0;
    c = animal(0, CREATURE_PIG, 4.0f, 0.0f, 0.5f);
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 0.8f, 0.5f, east);
    arrows_step(&a, &s_w, &s_cs, &s_d, &CREA, 0.2f, &xp);
    c->hurt = 0.0f;
    c->x = 4.0f;
    a.cool = 0.0f;
    arrow_fire(&a, 0.5f, 0.8f, 0.5f, east);
    arrows_step(&a, &s_w, &s_cs, &s_d, &CREA, 0.2f, &xp);
    CHECK_EQ_INT(c->live, 0);
    CHECK_EQ_INT(xp, 0);
    CHECK_EQ_INT(dropped_of(ITEM_RAW_PORK), 0);
}

static void bow_t_build(void)
{
    static MeshVertex v[ARROW_VERTS_MAX];
    static const float east[3] = { 1.0f, 0.0f, 0.0f }, toward[3] = { 0.0f, 0.0f, 1.0f };
    Camera cam = { 0.0f, 0.0f, 10.0f, 0.0f, 0.0f }; /* looking down -z */
    Arrows a;
    float uv[4];
    int i, n;

    arrows_init(&a);
    CHECK_EQ_INT(arrows_build(&a, &cam, 1.0f, v), 0);
    arrow_fire(&a, 0.0f, 0.0f, -3.0f, east);
    a.cool = 0.0f;
    arrow_fire(&a, 0.0f, 0.0f, -3.0f, east);
    n = arrows_build(&a, &cam, 0.7f, v);
    CHECK_EQ_INT(n, 2 * MESH_FACE_VERTS);
    blocktex_tile_uv(TILE_ARROW_FLIGHT, uv);
    for (i = 0; i < n; i++) {
        CHECK_EQ_INT(fabsf(v[i].z - (-3.0f)) < 1e-3f, 1);                 /* in the plane facing the camera */
        CHECK_EQ_INT(v[i].u >= uv[0] - 1e-5f && v[i].u <= uv[2] + 1e-5f, 1); /* the picture's own tile */
        CHECK_EQ_INT(v[i].v >= uv[1] - 1e-5f || v[i].v >= uv[3] - 1e-5f, 1);
        CHECK_NEAR(v[i].t, 0.7f, 1e-6);
        CHECK_EQ_INT(fabsf(v[i].x - a.a[0].x) <= ARROW_SIZE * 0.5f + 1e-3f, 1); /* round the arrow */
        CHECK_EQ_INT(fabsf(v[i].y - a.a[0].y) <= ARROW_SIZE * 0.5f + 1e-3f, 1);
    }
    arrows_init(&a); /* straight at the camera: no width to draw, nothing drawn */
    arrow_fire(&a, 0.0f, 0.0f, 0.0f, toward);
    CHECK_EQ_INT(arrows_build(&a, &cam, 1.0f, v), 0);
}

static void bow_t_world(void)
{
    static const float east[3] = { 1.0f, 0.0f, 0.0f };
    SurviveWorld *sw = &g_survive_world;

    survive_world_reset();
    arrow_fire(&sw->arrows, 0.0f, 40.0f, 0.0f, east);
    CHECK_EQ_INT(arrows_live(&sw->arrows), 1);
    survive_world_reset(); /* a new world: none in the air, ready to shoot */
    CHECK_EQ_INT(arrows_live(&sw->arrows), 0);
    CHECK_EQ_INT(arrow_fire(&sw->arrows, 0.0f, 40.0f, 0.0f, east), 1);
    survive_world_reset();
}

void test_bow(void)
{
    bow_t_items();
    bow_t_recipes();
    bow_t_feathers();
    bow_t_flint();
    bow_t_ammo();
    bow_t_fire();
    bow_t_flight();
    bow_t_block();
    bow_t_hit();
    bow_t_build();
    bow_t_world();
}
