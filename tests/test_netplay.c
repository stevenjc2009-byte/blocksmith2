#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "game_net.h"
#include "netplay.h"
#include "shape_world.h"
#include "srvbots.h"
#include "test.h"
#include "world_coords.h"

/* Row 9-15: two games joined to the real server core (srvbots.h's
 * server; the pipe is a memcpy): what one places the other's world shows,
 * a state alone goes too, a chunk loaded later gets it, a kick, a lost
 * server and no answer end the game with the reason, small moves wait. */

typedef struct {
    int id;
    bool open;
    bool never; /* poll() never connects */
} Pipe;

static Pipe g_pipe[3];
static NetPlay g_np[3];
static World *g_w[2];
static int g_edited[3];

static int p_poll(void *ctx)
{
    Pipe *p = ctx;

    return p->never ? 0 : p->open ? 1 : -1;
}

static int p_recv(void *ctx, uint8_t *buf, int cap)
{
    Pipe *p = ctx;
    const uint8_t *d;
    int n;

    if (!p->open)
        return -1;
    n = srv_output(g_srv, p->id, &d);
    if (n > cap)
        n = cap;
    if (n > 0) {
        memcpy(buf, d, (size_t)n);
        srv_sent(g_srv, p->id, n);
        return n;
    }
    if (srv_closing(g_srv, p->id)) {
        srv_closed(g_srv, p->id);
        p->open = false;
        return -1;
    }
    return 0;
}

static int p_send(void *ctx, const uint8_t *d, int n)
{
    Pipe *p = ctx;

    if (!p->open)
        return -1;
    srv_input(g_srv, p->id, d, n);
    return n;
}

static void p_close(void *ctx)
{
    Pipe *p = ctx;

    if (p->open && !p->never)
        srv_closed(g_srv, p->id);
    p->open = false;
}

static void on_edited(void *ctx, int x, int y, int z)
{
    (void)x, (void)y, (void)z;
    g_edited[*(int *)ctx]++;
}

static void start(int i, const char *name, bool never)
{
    NetPipe pipe = {p_poll, p_recv, p_send, p_close, &g_pipe[i]};
    uint8_t id[NET_ID_BYTES] = {(uint8_t)(0x40 + i), 9, 8, 7, 6, 5, 4, 3}, outfit[NET_OUTFIT] = {0};

    g_pipe[i].never = never;
    g_pipe[i].id = never ? -1 : srv_accept(g_srv, 0x0A000001u + (uint32_t)i, g_now);
    g_pipe[i].open = g_pipe[i].id >= 0;
    netplay_begin(&g_np[i], &pipe, id, name, outfit);
}

static void run(double secs)
{
    static int who[3] = {0, 1, 2};
    int i;

    for (; secs > 0.0; secs -= SRV_TICK) {
        g_now += SRV_TICK;
        srv_tick(g_srv, g_now);
        for (i = 0; i < 3; i++) {
            NetPlayHooks h = {on_edited, NULL, NULL, &who[i]};

            netplay_pump(&g_np[i], (float)SRV_TICK, &h);
        }
    }
}

/* Game i's world from the welcome's seed, the chunks round the spawn
 * loaded, standing at the spawn. */
static void enter(int i)
{
    const NetWelcome *wl = &g_np[i].nc.welcome;
    NetState st;
    int cx = block_to_chunk(wl->pos.x / NET_POS_ONE), cz = block_to_chunk(wl->pos.z / NET_POS_ONE), a, b;

    g_w[i] = calloc(1, sizeof *g_w[i]);
    if (!g_w[i])
        return;
    world_init(g_w[i], wl->seed);
    netplay_attach(&g_np[i], g_w[i]);
    for (a = -1; a <= 1; a++)
        for (b = -1; b <= 1; b++)
            world_load(g_w[i], cx + a, cz + b);
    memset(&st, 0, sizeof st);
    st.pos = wl->pos;
    st.health = 20;
    netplay_move(&g_np[i], &st);
}

static void two_worlds(void)
{
    const NetPos *at = &g_np[0].nc.welcome.pos;
    int x = at->x / NET_POS_ONE + 3, y = at->y / NET_POS_ONE + 1, z = at->z / NET_POS_ONE;
    int cx = block_to_chunk(x), cz = block_to_chunk(z);

    while (y < at->y / NET_POS_ONE + 5 && world_get(g_w[0], x, y, z) != BLOCK_AIR)
        y++;
    CHECK_EQ_INT(world_get(g_w[0], x, y, z), BLOCK_AIR);
    CHECK_EQ_INT(world_get(g_w[1], x, y, z), BLOCK_AIR);

    /* A places a block: B's world shows it (and B redraws round it) */
    world_set(g_w[0], x, y, z, BLOCK_PLANKS);
    run(0.5);
    CHECK_EQ_INT(world_get(&g_srv->dim[0].world, x, y, z), BLOCK_PLANKS);
    CHECK_EQ_INT(world_get(g_w[1], x, y, z), BLOCK_PLANKS);
    CHECK_EQ_INT(g_edited[1] >= 1, 1);
    CHECK_EQ_INT(g_np[1].pend_n, 0); /* a server edit is not sent back */

    /* the state alone changes: it goes too */
    world_set_shape(g_w[0], x, y, z, BLOCK_PLANKS, 3);
    run(0.5);
    CHECK_EQ_INT(world_shape_state(g_w[1], x, y, z), 3);

    /* B breaks it: A's world loses it */
    world_set(g_w[1], x, y, z, BLOCK_AIR);
    run(0.5);
    CHECK_EQ_INT(world_get(g_w[0], x, y, z), BLOCK_AIR);

    /* B's chunk away while A places again: B gets it when it loads */
    world_unload(g_w[1], cx, cz);
    world_set(g_w[0], x, y, z, BLOCK_COBBLESTONE);
    run(0.5);
    world_load(g_w[1], cx, cz);
    CHECK_EQ_INT(world_get(g_w[1], x, y, z), BLOCK_COBBLESTONE);
}

/* Row 9-16: bob as alice's game draws him, over the real server: the
 * name he chose, where he stands; alice herself not drawn. */
static void others(void)
{
    static RemotePlayers rps;
    static NetRemoteSync s;
    const NetPos *at = &g_np[1].moved.pos;
    const RemotePlayer *p;

    memset(&s, 0, sizeof s);
    remotes_clear(&rps);
    game_net_remotes_sync(&s, &g_np[0].nc, &rps);
    CHECK_EQ_INT(remotes_get(&rps, g_np[0].nc.welcome.slot) == NULL, 1);
    p = remotes_get(&rps, g_np[1].nc.welcome.slot);
    CHECK_EQ_INT(p != NULL, 1);
    if (!p)
        return;
    CHECK_EQ_INT(strcmp(p->name, "BOB"), 0);
    CHECK_NEAR(p->x, net_unfix(at->x), 0.05f);
    CHECK_NEAR(p->y, net_unfix(at->y), 0.05f);
    CHECK_NEAR(p->z, net_unfix(at->z), 0.05f);
}

static void small_moves(void)
{
    NetState st = g_np[0].moved;
    unsigned long n;

    st.pos.z += NP_MOVE_EPS + 1; /* a step: goes, and the clock starts again */
    netplay_move(&g_np[0], &st);
    n = g_np[0].frames_sent;
    st.pos.x += NP_MOVE_EPS; /* a sway: waits */
    netplay_move(&g_np[0], &st);
    CHECK_EQ_INT((int)(g_np[0].frames_sent - n), 0);
    st.pos.x += 1; /* past it: goes */
    netplay_move(&g_np[0], &st);
    CHECK_EQ_INT((int)(g_np[0].frames_sent - n), 1);
    st.pos.x += 1; /* small again: waits, but not for ever */
    netplay_move(&g_np[0], &st);
    CHECK_EQ_INT((int)(g_np[0].frames_sent - n), 1);
    run(NP_MOVE_EVERY + 0.1);
    netplay_move(&g_np[0], &st);
    CHECK_EQ_INT((int)(g_np[0].frames_sent - n), 2);
    st.pitch = 20; /* a look goes at once */
    netplay_move(&g_np[0], &st);
    CHECK_EQ_INT((int)(g_np[0].frames_sent - n), 3);
}

static void endings(void)
{
    /* kicked: the game ends with why */
    CHECK_EQ_INT(srv_kick(g_srv, g_np[0].nc.welcome.slot, "BE NICE"), 1);
    run(0.3);
    CHECK_EQ_INT(g_np[0].phase, NP_ENDED);
    CHECK_EQ_INT(strcmp(g_np[0].reason, "BE NICE"), 0);

    /* the server gone */
    srv_closed(g_srv, g_pipe[1].id);
    g_pipe[1].open = false;
    run(0.1);
    CHECK_EQ_INT(g_np[1].phase, NP_ENDED);
    CHECK_EQ_INT(strcmp(g_np[1].reason, "THE SERVER WENT AWAY"), 0);

    /* another version's land: turned away */
    g_srv->gen_crc ^= 1u;
    start(2, "other", false);
    run(1.0);
    CHECK_EQ_INT(g_np[2].phase, NP_ENDED);
    CHECK_EQ_INT(strcmp(g_np[2].reason, "ANOTHER GAME VERSION"), 0);
    g_srv->gen_crc ^= 1u;
    netplay_free(&g_np[2]);

    /* nobody there */
    start(2, "nobody", true);
    run(NP_CONNECT_SECS - 1.0f);
    CHECK_EQ_INT(g_np[2].phase, NP_CONNECTING);
    run(2.0);
    CHECK_EQ_INT(g_np[2].phase, NP_ENDED);
    CHECK_EQ_INT(strcmp(g_np[2].reason, "COULD NOT CONNECT"), 0);
}

void test_netplay(void)
{
    int i;

    memset(g_np, 0, sizeof g_np);
    CHECK_EQ_INT(bots_server(true), 1);
    start(0, "alice", false);
    start(1, "bob", false);
    run(1.0);
    CHECK_EQ_INT(g_np[0].phase, NP_PLAYING);
    CHECK_EQ_INT(g_np[1].phase, NP_PLAYING);
    CHECK_EQ_INT((int)(g_np[0].nc.welcome.seed == 2026u), 1);
    if (g_np[0].phase == NP_PLAYING && g_np[1].phase == NP_PLAYING) {
        enter(0);
        enter(1);
        run(1.0);
        if (g_w[0] && g_w[1]) {
            others();
            two_worlds();
            small_moves();
        }
        endings();
    }
    for (i = 0; i < 3; i++)
        netplay_free(&g_np[i]);
    for (i = 0; i < 2; i++) {
        if (g_w[i]) {
            world_release(g_w[i]);
            free(g_w[i]);
        }
        g_w[i] = NULL;
    }
    bots_server_stop();
}
