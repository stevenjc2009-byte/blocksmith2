#include <stdbool.h>

#include "block.h"
#include "gamemode.h"
#include "lava.h"
#include "light.h"
#include "player.h"
#include "survival.h"
#include "test.h"

/* cav- group: lava (lava.h). It stops the body as stone does; touching it
 * (standing on it, against its side, under it) burns LAVA_HURT at once and
 * again every LAVA_EVERY seconds, in a survival world only; and it shines
 * as a torch does, at LIGHT_TORCH. */

static World s_w;
static Chunk s_c;
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };

static void test_lava_solid(void)
{
    Player p;

    CHECK_EQ_INT(block_solid(BLOCK_LAVA) && block_opaque(BLOCK_LAVA), 1);
    CHECK_EQ_INT(block_is_water(BLOCK_LAVA) || block_is_plant(BLOCK_LAVA), 0);
    test_world_cleared(&s_w);
    world_set(&s_w, 3, 40, 3, BLOCK_LAVA);
    CHECK_EQ_INT(player_solid(&s_w, 3, 40, 3), 1);
    CHECK_EQ_INT(player_fits(&s_w, 3.5f, 40.5f, 3.5f), 0); /* never walked through */
    player_spawn(&p, &s_w, 3, 3);
    CHECK_EQ_INT(p.y == 41.0f, 1); /* stood on */
}

static void test_lava_touch(void)
{
    Player p = { 3.5f, 41.0f, 3.5f, 0.0f, true };

    test_world_cleared(&s_w);
    world_set(&s_w, 3, 40, 3, BLOCK_LAVA);
    CHECK_EQ_INT(lava_touching(&s_w, &p), 1); /* standing on it */
    p.y = 41.2f;
    CHECK_EQ_INT(lava_touching(&s_w, &p), 0); /* just over it */
    p.y = 40.0f;
    p.x = 4.0f + PLAYER_HALF + 0.01f; /* against its +x side */
    CHECK_EQ_INT(lava_touching(&s_w, &p), 1);
    p.x = 4.0f + PLAYER_HALF + 0.2f;
    CHECK_EQ_INT(lava_touching(&s_w, &p), 0);
    p.x = 3.5f;
    p.y = 40.0f - PLAYER_HEIGHT - 0.01f; /* under it, head up against it */
    CHECK_EQ_INT(lava_touching(&s_w, &p), 1);
    p.y = 40.0f - PLAYER_HEIGHT - 0.2f;
    CHECK_EQ_INT(lava_touching(&s_w, &p), 0);
    world_set(&s_w, 3, 40, 3, BLOCK_STONE);
    p.y = 41.0f;
    CHECK_EQ_INT(lava_touching(&s_w, &p), 0); /* stone does not burn */
}

static void test_lava_burn(void)
{
    Survival s;
    GameRules r;
    float wait = 0.0f;
    int i, hurt = 0;

    CHECK_EQ_INT(lava_burn(&wait, true, 0.01f), LAVA_HURT); /* at once */
    CHECK_EQ_INT(lava_burn(&wait, true, LAVA_EVERY / 2), 0);
    CHECK_EQ_INT(lava_burn(&wait, true, LAVA_EVERY / 2 + 0.01f), LAVA_HURT);
    CHECK_EQ_INT(lava_burn(&wait, false, 0.01f), 0);
    CHECK_EQ_INT(lava_burn(&wait, true, 0.01f), LAVA_HURT); /* stepped off and back: at once */
    wait = 0.0f;
    for (i = 0; i < 100; i++) /* two seconds' touch: a burn every half second */
        hurt += lava_burn(&wait, true, 0.02f);
    CHECK_EQ_INT(hurt, LAVA_HURT * 4);
    CHECK_EQ_INT(LAVA_HURT, 4); /* two hearts */
    gamerules_new(&r);
    r.mode = GAMEMODE_SURVIVAL;
    survival_init(&s, 0.0f);
    wait = 0.0f;
    CHECK_EQ_INT(survival_hurt(&s, &r, lava_burn(&wait, true, 0.02f)), LAVA_HURT);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - LAVA_HURT);
    r.mode = GAMEMODE_CREATIVE; /* creative: no harm */
    survival_init(&s, 0.0f);
    wait = 0.0f;
    CHECK_EQ_INT(survival_hurt(&s, &r, lava_burn(&wait, true, 0.02f)), 0);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
}

static void test_lava_light(void)
{
    CHECK_EQ_INT(block_emits_light(BLOCK_LAVA), 1);
    CHECK_EQ_INT(block_emits_light(BLOCK_COAL_ORE), 0);
    test_world_cleared(&s_w);
    world_set(&s_w, 3, 40, 3, BLOCK_LAVA);
    CHECK_EQ_INT(light_world_level(&s_w, 3, 41, 3), LIGHT_TORCH - 1); /* a torch's, the brightest there is */
    CHECK_EQ_INT(light_world_level(&s_w, 3, 43, 3), LIGHT_TORCH - 3);
    CHECK_EQ_INT(light_world_level(&s_w, 6, 40, 3), LIGHT_TORCH - 3);
    world_set(&s_w, 3, 40, 3, BLOCK_STONE);
    CHECK_EQ_INT(light_world_level(&s_w, 3, 41, 3), 0);
    chunk_clear(&s_c); /* and as the mesh lights it (light_build()) */
    chunk_set(&s_c, 5, 40, 5, BLOCK_LAVA);
    CHECK_EQ_INT(light_build(&s_c, k_none, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(5, 41, 5), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_level(7, 40, 5), LIGHT_TORCH - 2);
}

void test_lava(void)
{
    test_lava_solid();
    test_lava_touch();
    test_lava_burn();
    test_lava_light();
}
