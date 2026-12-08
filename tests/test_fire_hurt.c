#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "creature.h"
#include "dropped.h"
#include "fire.h"
#include "item.h"
#include "recipe.h"
#include "survival.h"
#include "survive_world.h"
#include "test.h"
#include "tool.h"

/* PLAY-3: fire (fire.h, fire_hurt.c): the player catching, burning on and
 * put out by water (and nothing taken in a creative world); a creature
 * burning to death and dropping, put out by water; flint and steel: its
 * recipe, picture, uses and wear; a world reset and a rift crossed putting
 * it all out; the flames' pictures. */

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

static void fire_t_player(void)
{
    float burning = 0.0f, wait = 0.0f, t;
    int hurt = 0;
    Fires f;
    Survival s;

    CHECK_EQ_INT(fire_player_burn(&burning, &wait, false, false, 0.1f), 0); /* not on fire */
    CHECK_EQ_INT(fire_player_burn(&burning, &wait, true, false, 0.1f), FIRE_HURT_HALF); /* catches: at once */
    for (t = 0.0f; t < 0.85f; t += 0.1f)
        hurt += fire_player_burn(&burning, &wait, true, false, 0.1f);
    CHECK_EQ_INT(hurt, 0); /* not again within the second */
    hurt = 0;
    for (t = 0.0f; t < 0.3f; t += 0.1f)
        hurt += fire_player_burn(&burning, &wait, true, false, 0.1f);
    CHECK_EQ_INT(hurt, FIRE_HURT_HALF); /* the next second's */
    hurt = 0; /* stepped out: burns on FIRE_CATCH_S, then stops */
    for (t = 0.0f; t < FIRE_CATCH_S + 3.0f; t += 0.1f)
        hurt += fire_player_burn(&burning, &wait, false, false, 0.1f);
    CHECK_EQ_INT(hurt >= (int)FIRE_CATCH_S - 1 && hurt <= (int)FIRE_CATCH_S + 1, 1);
    CHECK_EQ_INT(burning <= 0.0f, 1);
    fire_player_burn(&burning, &wait, true, false, 0.1f); /* water: out at once */
    CHECK_EQ_INT(burning > 0.0f, 1);
    CHECK_EQ_INT(fire_player_burn(&burning, &wait, false, true, 0.1f), 0);
    CHECK_EQ_INT(burning <= 0.0f, 1);
    hurt = 0;
    for (t = 0.0f; t < 3.0f; t += 0.1f)
        hurt += fire_player_burn(&burning, &wait, false, false, 0.1f);
    CHECK_EQ_INT(hurt, 0);
    CHECK_EQ_INT(fire_player_burn(&burning, &wait, true, true, 0.1f), 0); /* touching it under water: nothing */
    survival_init(&s, 10.0f); /* the burn goes through survival_hurt(): creative is never hurt */
    CHECK_EQ_INT(survival_hurt(&s, &CREA, FIRE_HURT_HALF), 0);
    CHECK_EQ_INT(survival_hurt(&s, &SURV, FIRE_HURT_HALF), FIRE_HURT_HALF);
    test_world_cleared(&s_w); /* touching: within reach of a burning block's sides */
    fires_init(&f);
    world_set(&s_w, 3, 5, 3, BLOCK_PLANKS);
    fire_light(&f, &s_w, 3, 5, 3);
    CHECK_EQ_INT(fire_touching(&f, 3.2f, 6.0f, 3.2f, 3.8f, 7.8f, 3.8f), 1);  /* standing on it */
    CHECK_EQ_INT(fire_touching(&f, 4.02f, 5.0f, 3.2f, 4.6f, 6.8f, 3.8f), 1); /* against its side */
    CHECK_EQ_INT(fire_touching(&f, 4.2f, 5.0f, 3.2f, 4.8f, 6.8f, 3.8f), 0);  /* a step away */
    CHECK_EQ_INT(fire_touching(&f, 3.2f, 6.2f, 3.2f, 3.8f, 7.8f, 3.8f), 0);  /* jumped off it */
}

static Creature *animal(int i, int kind, float x, float y, float z)
{
    Creature *c = &s_cs.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = y;
    c->z = z;
    c->t = -1.0f;
    c->rng = 777u + (uint32_t)i;
    return c;
}

/* fire_mobs() over dt, the red flash wearing off as creatures_step() does. */
static int mobs(Fires *f, const GameRules *r, float dt)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++)
        if (s_cs.c[k].hurt > 0.0f)
            s_cs.c[k].hurt -= dt;
    return fire_mobs(f, &s_w, &s_cs, &s_d, r, dt);
}

static void fire_t_mobs(void)
{
    Fires f;
    Creature *pig, *cow, *far;
    float t;
    int burned = 0;

    test_world_cleared(&s_w);
    fires_init(&f);
    creatures_init(&s_cs);
    dropped_init(&s_d);
    world_set(&s_w, 3, 5, 3, BLOCK_PLANKS);
    fire_light(&f, &s_w, 3, 5, 3);
    pig = animal(0, CREATURE_PIG, 3.5f, 6.0f, 3.5f);  /* on the burning block */
    far = animal(1, CREATURE_COW, 12.5f, 6.0f, 12.5f); /* nowhere near */
    for (t = 0.0f; t < 2.05f; t += 0.05f)
        burned += mobs(&f, &SURV, 0.05f);
    CHECK_EQ_INT(burned >= 2, 1);
    CHECK_EQ_INT(pig->harm >= 2 && pig->burn > 0.0f, 1); /* burning, hurt */
    CHECK_EQ_INT(far->harm == 0 && far->burn <= 0.0f, 1);
    for (t = 0.0f; t < 12.0f && pig->live; t += 0.05f)
        mobs(&f, &SURV, 0.05f);
    CHECK_EQ_INT(pig->live, 0); /* burned to death */
    CHECK_EQ_INT(dropped_of(ITEM_RAW_PORK) >= 1, 1); /* and dropped as a kill */
    fires_init(&f); /* caught, then into water: out, hurt no more */
    cow = animal(2, CREATURE_COW, 3.5f, 6.0f, 3.5f);
    world_set(&s_w, 3, 5, 3, BLOCK_PLANKS);
    fire_light(&f, &s_w, 3, 5, 3);
    mobs(&f, &CREA, 1.0f);
    CHECK_EQ_INT(cow->burn > 0.0f, 1);
    fires_init(&f);
    cow->x = 20.5f;
    world_set(&s_w, 20, 6, 3, BLOCK_WATER);
    cow->harm = 0;
    for (t = 0.0f; t < 5.0f; t += 0.1f)
        mobs(&f, &CREA, 0.1f);
    CHECK_EQ_INT(cow->burn <= 0.0f && cow->harm == 0, 1);
    CHECK_EQ_INT(dropped_of(ITEM_RAW_BEEF), 0);
}

static void fire_t_flint(void)
{
    int g[9] = { ITEM_IRON_INGOT, ITEM_FLINT, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR };
    const Recipe *r = recipe_match(g);
    Hotbar hb;
    Fires f;
    int t;

    CHECK_EQ_INT(ITEM_FLINT_STEEL == ITEM_FLINT + 1 && ITEM_CARROT == ITEM_FLINT_STEEL + 1, 1); /* PLAY-7's items after it */
    CHECK_EQ_INT(r != NULL && r->out == ITEM_FLINT_STEEL && r->n == TOOL_FLINT_STEEL_USES, 1);
    g[0] = ITEM_FLINT; /* turned round: the same */
    g[1] = ITEM_IRON_INGOT;
    CHECK_EQ_INT(recipe_match(g) != NULL && recipe_match(g)->out == ITEM_FLINT_STEEL, 1);
    g[1] = ITEM_FLINT; /* two flints: not it */
    CHECK_EQ_INT(recipe_match(g) == NULL || recipe_match(g)->out != ITEM_FLINT_STEEL, 1);
    CHECK_EQ_INT(item_is(ITEM_FLINT_STEEL) && tool_is(ITEM_FLINT_STEEL), 1);
    CHECK_EQ_INT(tool_kind(ITEM_FLINT_STEEL), TOOL_NONE);
    CHECK_EQ_INT(tool_uses(ITEM_FLINT_STEEL), TOOL_FLINT_STEEL_USES);
    CHECK_EQ_INT(item_count_max(ITEM_FLINT_STEEL), TOOL_FLINT_STEEL_USES);
    CHECK_EQ_INT(tool_wooden(ITEM_FLINT_STEEL) && tool_kind(ITEM_FLINT_STEEL) != TOOL_NONE, 0); /* no fuel */
    CHECK_EQ_INT(item_tile(ITEM_FLINT_STEEL), TILE_FLINT_STEEL);
    CHECK_EQ_INT(blocktex_fire_rows_ok(), 1);
    for (t = TILE_FIRE_FIRST; t < TILE_FIRE_END; t++) {
        int x, y, solid = 0;

        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                solid += (blocktex_fire_texel(t, x, y) & 0xFFu) != 0;
        CHECK_EQ_INT(solid >= 20 && solid <= 200, 1);
    }
    CHECK_EQ_INT(blocktex_fire_texel(TILE_FIRE_FIRST - 1, 7, 7), 0u);
    CHECK_EQ_INT(blocktex_fire_texel(TILE_FIRE_END, 7, 7), 0u);
    test_world_cleared(&s_w); /* L: lights, a use worn in survival */
    fires_init(&f);
    hotbar_init(&hb);
    hb.block[0] = ITEM_FLINT_STEEL;
    hb.count[0] = 10;
    hb.chosen = 0;
    world_set(&s_w, 2, 5, 2, BLOCK_LOG);
    world_set(&s_w, 2, 5, 4, BLOCK_STONE);
    CHECK_EQ_INT(fire_strike(&f, &s_w, &hb, &SURV, 2, 5, 4), 0); /* stone: nothing, nothing worn */
    CHECK_EQ_INT(hb.count[0], 10);
    CHECK_EQ_INT(fire_strike(&f, &s_w, &hb, &SURV, 2, 5, 2), 1);
    CHECK_EQ_INT(fire_at(&f, 2, 5, 2) && hb.count[0] == 9, 1);
    world_set(&s_w, 2, 5, 6, BLOCK_LOG);
    CHECK_EQ_INT(fire_strike(&f, &s_w, &hb, &CREA, 2, 5, 6), 1); /* creative: wears nothing */
    CHECK_EQ_INT(hb.count[0], 9);
    hb.count[0] = 1; /* the last use: used up */
    world_set(&s_w, 2, 5, 8, BLOCK_LOG);
    CHECK_EQ_INT(fire_strike(&f, &s_w, &hb, &SURV, 2, 5, 8), 1);
    CHECK_EQ_INT(hb.block[0], BLOCK_AIR);
    world_set(&s_w, 2, 5, 10, BLOCK_LOG); /* no flint and steel in the hand: nothing */
    hb.block[0] = ITEM_FLINT;
    hb.count[0] = 5;
    CHECK_EQ_INT(fire_strike(&f, &s_w, &hb, &SURV, 2, 5, 10), 0);
    CHECK_EQ_INT(fire_at(&f, 2, 5, 10) == 0 && hb.count[0] == 5, 1);
}

static void fire_t_reset(void)
{
    SurviveWorld *sw = &g_survive_world;

    test_world_cleared(&s_w);
    survive_world_reset();
    world_set(&s_w, 1, 5, 1, BLOCK_PLANKS);
    CHECK_EQ_INT(fire_light(&sw->fires, &s_w, 1, 5, 1), 1);
    sw->burning = 2.0f;
    survive_world_reset(); /* a new world: nothing burns */
    CHECK_EQ_INT(sw->fires.n == 0 && sw->burning == 0.0f, 1);
    CHECK_EQ_INT(fire_light(&sw->fires, &s_w, 1, 5, 1), 1);
    sw->burning = 2.0f;
    survive_world_move_drops(DIM_HOME, DIM_UNDER); /* the rift crossed: the fire left behind is out */
    CHECK_EQ_INT(sw->fires.n == 0 && sw->burning == 0.0f, 1);
    survive_world_move_drops(DIM_UNDER, DIM_HOME);
    survive_world_reset();
}

static void fire_t_build(void)
{
    MeshVertex v[FIRE_VERTS_MAX];
    Camera cam;
    Fires f;
    float cx = 0.0f, cz = 0.0f;
    int n, k;

    test_world_cleared(&s_w);
    fires_init(&f);
    memset(&cam, 0, sizeof cam);
    CHECK_EQ_INT(fire_build(&f, &cam, v), 0);
    world_set(&s_w, 5, 5, 0, BLOCK_PLANKS);
    world_set(&s_w, 5, 5, 3, BLOCK_PLANKS);
    fire_light(&f, &s_w, 5, 5, 0);
    fire_light(&f, &s_w, 5, 5, 3);
    cam.x = 0.5f; /* west of them, looking east */
    cam.y = 6.0f;
    cam.z = 0.5f;
    cam.yaw = 1.5707964f;
    n = fire_build(&f, &cam, v);
    CHECK_EQ_INT(n, 2 * MESH_FACE_VERTS);
    for (k = 0; k < MESH_FACE_VERTS; k++) { /* the first: in front of its block's west face, full light */
        cx += v[k].x / MESH_FACE_VERTS;
        cz += v[k].z / MESH_FACE_VERTS;
        CHECK_EQ_INT(v[k].t == 1.0f && v[k].r == 1.0f, 1);
        CHECK_EQ_INT(v[k].y >= 4.9f && v[k].y <= 6.2f, 1);
    }
    CHECK_EQ_INT(cx < 5.0f && cx > 4.0f && fabsf(cz - 0.5f) < 0.2f, 1);
}

void test_fire_hurt(void)
{
    fire_t_player();
    fire_t_mobs();
    fire_t_flint();
    fire_t_reset();
    fire_t_build();
}
