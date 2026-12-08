#include <string.h>

#include "block.h"
#include "dim.h"
#include "monster.h"
#include "survival.h"
#include "test.h"
#include "test_dim1.h"

/* DIM-14: each dimension's row says what lives there (land animals,
 * squid and fish, monsters) and the monsters' mix. The overworld and the
 * underworld keep what they had: everything, ghouls two in three. */

static World s_w;
static Creatures s_cs;
static Monsters s_m;
static GameRules s_r;

static void rows(void)
{
    int d;

    for (d = 0; d <= DIM_UNDER; d++) { /* the Glasswild's own: test_dim5.c */
        CHECK_EQ_INT(dim_info(d)->spawn, DIM_SPAWN_ALL);
        CHECK_EQ_INT(dim_info(d)->ghoul_in_three, MONSTER_GHOUL_IN_THREE);
    }
    CHECK_EQ_INT(dim_spawns(DIM_UNDER, DIM_SPAWN_MONSTERS | DIM_SPAWN_WATER), 1);
    CHECK_EQ_INT(dim_spawns(DIM_COUNT, DIM_SPAWN_WILD), 1); /* not a row: home's */
}

/* 600 tries at night on a stone floor in dimension dim: how many made,
 * and how many ghouls. */
static void night(int dim, int *made, int *ghouls)
{
    int tries, x, z, k;

    test_world_cleared(&s_w);
    s_w.dim = dim;
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, BLOCK_STONE);
    creatures_init(&s_cs);
    monsters_init(&s_m, 7u);
    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
    *made = *ghouls = 0;
    for (tries = 0; tries < 600; tries++) {
        if (monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, 0.35f, MONSTER_TRY_EVERY) == 0)
            continue;
        for (k = 0; k < CREATURE_MAX; k++)
            if (s_cs.c[k].live && monster_is(s_cs.c[k].kind)) {
                (*made)++;
                *ghouls += s_cs.c[k].kind == CREATURE_GHOUL;
                s_cs.c[k].live = false;
            }
    }
    s_w.dim = DIM_HOME;
}

static void monsters(void)
{
    int hm, hg, um, ug;

    night(DIM_HOME, &hm, &hg);
    night(DIM_UNDER, &um, &ug);
    CHECK_EQ_INT(hm > 100 && um > 100, 1);
    CHECK_EQ_INT(hm == um && hg == ug, 1); /* the underworld: as before, the same seed, the same ones */
    CHECK_EQ_INT(ug * 3 > um * 2 - um / 6 && ug * 3 < um * 2 + um / 6, 1);
    night(DIM_GLASS, &um, &ug); /* DIM-5: crawlers there, but never a ghoul */
    CHECK_EQ_INT(um > 100 && ug == 0, 1);
}

void test_dim_spawn(void)
{
    rows();
    monsters();
}
