#include "test.h"
#include "test_mech.h"

#include <string.h>

#include "block.h"
#include "mech_rules.h"
#include "monster.h"

/* MECH-8: nothing is made near a bed (mech_near_bed(), monsters_step()). */

static World s_w;
static Creatures s_cs;
static Monsters s_m;
static GameRules s_r;

#define NIGHT 0.35f
#define LO (SMALL_MIN * CHUNK_SIZE)
#define HI ((SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE)

static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = LO; z < HI; z++)
        for (x = LO; x < HI; x++)
            world_set(&s_w, x, 10, z, BLOCK_STONE);
    creatures_init(&s_cs);
    monsters_init(&s_m, 7u);
    gamerules_new(&s_r);
    s_r.mode = GAMEMODE_SURVIVAL;
}

static int most_about(void)
{
    int k, most = 0;

    for (k = 0; k < 600; k++) {
        monsters_step(&s_m, &s_cs, &s_w, &s_r, 0.5f, 11.0f, 0.5f, NIGHT, MONSTER_TRY_EVERY);
        if (monsters_live(&s_cs) > most)
            most = monsters_live(&s_cs);
    }
    return most;
}

void test_mech_safe(void)
{
    int x, z;

    mech_rules_reset();
    floor_world();
    world_set(&s_w, 3, 11, 3, BLOCK_BED);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3, 11, 3), 1);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3 + MECH_BED_SAFE, 11, 3 - MECH_BED_SAFE), 1); /* the corner of the box */
    CHECK_EQ_INT(mech_near_bed(&s_w, 3 - MECH_BED_SAFE, 11, 3 + MECH_BED_SAFE), 1); /* and the other corner */
    CHECK_EQ_INT(mech_near_bed(&s_w, 3 + MECH_BED_SAFE + 1, 11, 3), 0);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3, 11, 3 - MECH_BED_SAFE - 1), 0);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3, 11 + MECH_BED_SAFE_UP, 3), 1);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3, 11 + MECH_BED_SAFE_UP + 1, 3), 0);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3, 11 - MECH_BED_SAFE_UP, 3), 1);
    world_set(&s_w, 3, 11, 3, BLOCK_AIR);
    world_set(&s_w, 20, 11, 20, BLOCK_BED_END); /* the last turned half counts too */
    CHECK_EQ_INT(mech_near_bed(&s_w, 22, 11, 22), 1);
    CHECK_EQ_INT(mech_near_bed(&s_w, 3, 11, 3), 0);

    /* Monsters come at night with no bed; beds every 9 blocks leave no spot for one. */
    floor_world();
    CHECK_EQ_INT(most_about() > 0, 1);
    floor_world();
    for (z = LO; z < HI; z += 9)
        for (x = LO; x < HI; x += 9)
            world_set(&s_w, x, 11, z, BLOCK_BED);
    CHECK_EQ_INT(most_about(), 0);
}
