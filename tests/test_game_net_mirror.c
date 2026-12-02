#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "game_net.h"
#include "test.h"
#include "world_coords.h"

/* Row 9-15: the server's animals and drops copied into the game's, slot
 * for slot: where netclient draws them, a kind or an id that is not one
 * turned away, gone ones gone, local ones (a drop the game popped itself)
 * not left lying about. */

static NetClient g_nc;
static Creatures g_cs;
static Dropped g_d;

static void thing(NetThing *t, int kind, int count, float x, float y, float z)
{
    memset(t, 0, sizeof *t);
    t->live = true;
    t->kind = (uint16_t)kind;
    t->count = (uint8_t)count;
    netclient_lerp_to(&t->lerp, g_nc.now, x, y, z, 1.0f, true);
}

void test_game_net_mirror(void)
{
    World *w = calloc(1, sizeof *w);

    if (!w) {
        CHECK_EQ_INT(1, 0);
        return;
    }
    world_init(w, 2026u);
    memset(&g_nc, 0, sizeof g_nc);
    creatures_init(&g_cs);
    dropped_init(&g_d);
    thing(&g_nc.creature[3], CREATURE_COW, 0, 10.0f, 70.0f, -4.0f);
    g_nc.creature[3].flags = NET_T_WALK;
    thing(&g_nc.creature[4], CREATURE_KINDS, 0, 1.0f, 70.0f, 1.0f); /* no such kind */
    thing(&g_nc.drop[2], BLOCK_PLANKS, 5, 2.0f, 71.0f, 2.0f);
    thing(&g_nc.drop[5], 0, 1, 2.0f, 71.0f, 2.0f); /* empty */
    thing(&g_nc.drop[6], NET_ITEM_MAX + 1, 1, 2.0f, 71.0f, 2.0f); /* no such id */
    g_cs.c[9].live = true; /* the game's own: not the server's */
    g_d.d[0].live = true;
    game_net_mirror(&g_nc, w, &g_cs, &g_d, 0.03f);

    CHECK_EQ_INT(g_cs.c[3].live, 1);
    CHECK_EQ_INT(g_cs.c[3].kind, CREATURE_COW);
    CHECK_EQ_INT((int)(g_cs.c[3].x * 100.0f + 0.5f), 1000);
    CHECK_EQ_INT((int)(g_cs.c[3].z * 100.0f - 0.5f), -400);
    CHECK_EQ_INT(g_cs.c[3].walking, 1);
    CHECK_EQ_INT(g_cs.c[3].t < 0.0f, 1); /* its chunk is not loaded: no light yet */
    CHECK_EQ_INT(g_cs.c[4].live, 0);
    CHECK_EQ_INT(g_cs.c[9].live, 0);
    CHECK_EQ_INT(creatures_live(&g_cs), 1);
    CHECK_EQ_INT(g_d.d[2].live, 1);
    CHECK_EQ_INT(g_d.d[2].id, BLOCK_PLANKS);
    CHECK_EQ_INT(g_d.d[2].count, 5);
    CHECK_EQ_INT(g_d.d[0].live, 0);
    CHECK_EQ_INT(g_d.d[5].live, 0);
    CHECK_EQ_INT(g_d.d[6].live, 0);
    CHECK_EQ_INT(dropped_live(&g_d), 1);

    /* the chunk loaded: the light is worked out */
    world_load(w, block_to_chunk(10), block_to_chunk(-4));
    game_net_mirror(&g_nc, w, &g_cs, &g_d, 0.03f);
    CHECK_EQ_INT(g_cs.c[3].t >= 0.0f, 1);

    /* gone on the server: gone here */
    g_nc.creature[3].live = false;
    g_nc.drop[2].live = false;
    game_net_mirror(&g_nc, w, &g_cs, &g_d, 0.03f);
    CHECK_EQ_INT(creatures_live(&g_cs), 0);
    CHECK_EQ_INT(dropped_live(&g_d), 0);
    world_release(w);
    free(w);
}
