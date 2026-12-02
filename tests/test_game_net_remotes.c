#include <string.h>

#include "game_net.h"
#include "test.h"

/* Row 9-15 into 9-16: the other players netclient hears about reach the
 * table remoteplayer.h draws: the name they chose (cleaned), where they
 * are and look, what they hold, sneaking, a swing; gone ones leave, the
 * player's own slot is never drawn, someone new in a slot is a new body. */

static NetClient g_nc;
static RemotePlayers g_rps;
static NetRemoteSync g_s;

static void heard(int slot, const char *name, float x, float y, float z, float at)
{
    NetRemote *r = &g_nc.remote[slot];

    r->present = r->seen = true;
    strncpy(r->name, name, NET_NAME_MAX);
    r->pos.x = net_fix(x);
    r->pos.y = net_fix(y);
    r->pos.z = net_fix(z);
    r->yaw = net_yaw(1.5707963f); /* facing +x */
    r->pitch_f = 0.25f;
    r->lerp.at = at;
}

static int live(void)
{
    int k, n = 0;

    for (k = 0; k < REMOTE_MAX; k++)
        n += g_rps.p[k].live;
    return n;
}

void test_game_net_remotes(void)
{
    RemotePlayer *p;

    memset(&g_nc, 0, sizeof g_nc);
    memset(&g_s, 0, sizeof g_s);
    remotes_clear(&g_rps);
    g_nc.welcome.slot = 0;
    heard(0, "me", 1.0f, 64.0f, 1.0f, 0.5f); /* the player: not drawn */
    heard(5, "steve x", 10.5f, 70.0f, -4.25f, 1.0f);
    g_nc.remote[5].held = 3;
    g_nc.remote[5].flags = NET_F_SNEAK;
    game_net_remotes_sync(&g_s, &g_nc, &g_rps);
    CHECK_EQ_INT(live(), 1);
    CHECK_EQ_INT(remotes_get(&g_rps, 0) == NULL, 1);
    p = remotes_get(&g_rps, 5);
    CHECK_EQ_INT(p != NULL, 1);
    if (!p)
        return;
    CHECK_EQ_INT(strcmp(p->name, "STEVE X"), 0); /* their own name, as the font draws it */
    CHECK_EQ_INT(p->have, 1);
    CHECK_NEAR(p->x, 10.5f, 0.01f);
    CHECK_NEAR(p->y, 70.0f, 0.01f);
    CHECK_NEAR(p->z, -4.25f, 0.01f);
    CHECK_NEAR(p->head_yaw, 1.5707963f, 0.03f);
    CHECK_NEAR(p->pitch, 0.25f, 0.01f);
    CHECK_EQ_INT(p->held, 3);
    CHECK_EQ_INT(p->sneak, 1);
    CHECK_NEAR(p->swing, 0.0f, 0.0001f); /* nothing hit yet */

    /* a step: eased to (remoteplayer.c), not jumped */
    heard(5, "steve x", 11.5f, 70.0f, -4.25f, 1.1f);
    g_nc.remote[5].hits = 1; /* and a swing */
    g_nc.remote[5].flags = 0;
    remotes_step(&g_rps, 0.05f);
    game_net_remotes_sync(&g_s, &g_nc, &g_rps);
    CHECK_NEAR(p->to.x, 11.5f, 0.01f);
    CHECK_EQ_INT(p->swing > 0.0f, 1);
    CHECK_EQ_INT(p->sneak, 0);
    remotes_step(&g_rps, 1.0f);
    CHECK_NEAR(p->x, 11.5f, 0.01f);

    /* nothing new heard: no new update (the ease is not started again) */
    p->since = 0.7f;
    game_net_remotes_sync(&g_s, &g_nc, &g_rps);
    CHECK_NEAR(p->since, 0.7f, 0.0001f);

    /* someone else in the slot: a new body there at once, their name */
    heard(5, "bob", 12.0f, 70.0f, -4.0f, 1.2f);
    game_net_remotes_sync(&g_s, &g_nc, &g_rps);
    p = remotes_get(&g_rps, 5);
    CHECK_EQ_INT(p != NULL && strcmp(p->name, "BOB") == 0, 1);
    CHECK_EQ_INT(p != NULL && p->x > 11.99f && p->x < 12.01f, 1);

    /* gone (netclient's roster clears the slot): leaves the table */
    memset(&g_nc.remote[5], 0, sizeof g_nc.remote[5]);
    game_net_remotes_sync(&g_s, &g_nc, &g_rps);
    CHECK_EQ_INT(live(), 0);
}
