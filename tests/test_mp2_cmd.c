#include <math.h>
#include <stdio.h>
#include <string.h>

#include "chatinput.h"
#include "srvbots.h"
#include "test.h"
#include "test_mp.h"

/* MP-2: commands typed in chat on a server. '/' or '!' first; the answer
 * goes to the one who typed it only; the admin ones only for an admin,
 * made on the server's own console (srv_admin "O NAME"), kept in ops.txt;
 * homes kept in homes.txt. */

enum { A, B };

static SrvConn *conn(const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (g_srv->player[i] && !strcmp(g_srv->player[i]->name, name))
            return g_srv->player[i];
    return NULL;
}

/* Bot b types line; what it was told back. */
static const char *say(int b, const char *line)
{
    g_bot[A].last_text[0] = g_bot[B].last_text[0] = 0;
    netclient_chat(&g_bot[b].nc, line);
    bots_run(0.3);
    return g_bot[b].last_text;
}

static int close_to(float a, float b)
{
    return fabsf(a - b) < 0.01f;
}

/* What chatinput_submit() sent of typed, as the server reads it. */
static void typed(const char *line, const char *sent)
{
    NetClient nc;
    NetChat m;
    const uint8_t *data;
    int n;

    memset(&nc, 0, sizeof nc);
    nc.phase = NETC_PLAYING;
    CHECK_EQ_INT(chatinput_submit(&nc, true, line), 1);
    n = netclient_out(&nc, &data);
    CHECK_EQ_INT(n > 2 && net_get_chat(data + 2, n - 2, NET_C_CHAT, &m), 1);
    CHECK_EQ_INT(strcmp(m.text, sent), 0);
}

/* A typed '/' first goes as '!'; anywhere else dropped as ever. */
static void slash(void)
{
    typed("/day", "!DAY");
    typed("a/b", "AB");
    typed("!tp bob", "!TP BOB");
}

static void anyone(void)
{
    float t0 = g_srv->daytime;

    CHECK_EQ_INT(g_bot[B].last_text[0] == 0, 1);
    say(B, "!HELP");
    CHECK_EQ_INT(g_bot[B].last_text[0] == '!' && !strstr(g_bot[B].last_text, "ADMIN"), 1);
    CHECK_EQ_INT(g_bot[A].last_text[0], 0); /* to the one who typed it only */
    CHECK_EQ_INT(strcmp(say(B, "!WHO"), "ON: ALICE BOB"), 0);
    CHECK_EQ_INT(strncmp(say(B, "!TIME"), "DAY 1, ", 7), 0);
    CHECK_EQ_INT(strcmp(say(B, "!JUMP"), "NO SUCH COMMAND: TRY !HELP"), 0);
    CHECK_EQ_INT(strcmp(say(B, "HELLO"), "HELLO"), 0); /* plain chat as ever, to all */
    CHECK_EQ_INT(strcmp(g_bot[A].last_text, "HELLO"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!!!"), "!!!"), 0); /* no word: chat */
    CHECK_EQ_INT(strcmp(g_bot[A].last_text, "!!!"), 0);
    /* an admin's, not an admin */
    CHECK_EQ_INT(strcmp(say(B, "!NIGHT"), "ONLY AN ADMIN CAN"), 0);
    CHECK_EQ_INT(g_srv->daytime - t0 < 0.1f, 1);
    CHECK_EQ_INT(strcmp(say(B, "!RAIN"), "ONLY AN ADMIN CAN"), 0);
    CHECK_EQ_INT(g_srv->weather.raining, 0);
    CHECK_EQ_INT(strcmp(say(B, "!PVP ON"), "ONLY AN ADMIN CAN"), 0);
    CHECK_EQ_INT(g_srv->ex.pvp, 0);
    CHECK_EQ_INT(strcmp(say(B, "!TP ALICE"), "ONLY AN ADMIN CAN"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!KICK ALICE"), "ONLY AN ADMIN CAN"), 0);
    CHECK_EQ_INT(conn("ALICE") != NULL, 1);
}

static void admin(void)
{
    SrvConn *a = conn("ALICE"), *b = conn("BOB");
    char text[512];
    float t0;
    int i;

    CHECK_EQ_INT(srv_admin(g_srv, "o alice", text, sizeof text), 1); /* the console makes one */
    CHECK_EQ_INT(srv_is_op(g_srv, a->hello.id), 1);
    CHECK_EQ_INT(srv_is_op(g_srv, b->hello.id), 0);
    CHECK_EQ_INT(srv_admin(g_srv, "o nobody", text, sizeof text), 0);
    CHECK_EQ_INT(strstr(say(A, "!HELP"), "ADMIN") != NULL, 1);
    t0 = g_srv->daytime;
    say(A, "!NIGHT");
    CHECK_EQ_INT(strcmp(g_bot[B].last_text, "ALICE MADE IT NIGHT"), 0);
    CHECK_EQ_INT(close_to(g_srv->daytime - floorf(g_srv->daytime), 0.55f), 1);
    CHECK_EQ_INT(g_srv->daytime > t0, 1);
    t0 = g_srv->daytime;
    say(A, "!DAY"); /* forward to the next morning, never back */
    CHECK_EQ_INT(close_to(g_srv->daytime - floorf(g_srv->daytime), 0.06f), 1);
    CHECK_EQ_INT(close_to(floorf(g_srv->daytime), floorf(t0) + 1.0f), 1);
    say(A, "!RAIN");
    CHECK_EQ_INT(g_srv->weather.raining, 1);
    CHECK_EQ_INT(g_srv->weather.left > 60.0f, 1); /* and it stays a while */
    say(A, "!CLEAR");
    CHECK_EQ_INT(g_srv->weather.raining, 0);
    say(A, "!PVP ON");
    CHECK_EQ_INT(g_srv->ex.pvp, 1);
    CHECK_EQ_INT(strcmp(g_bot[B].last_text, "PVP IS NOW ON"), 0);
    say(A, "!PVP OFF");
    CHECK_EQ_INT(g_srv->ex.pvp, 0);
    CHECK_EQ_INT(strcmp(say(A, "!PVP"), "!PVP ON OR !PVP OFF"), 0);
    CHECK_EQ_INT(g_srv->ex.pvp, 0);
    CHECK_EQ_INT(strcmp(say(A, "!TP NOBODY"), "NO PLAYER NOBODY"), 0);
    say(A, "!TP BOB");
    CHECK_EQ_INT(close_to(a->x, b->x) && close_to(a->z, b->z), 1);
    b->dim = 1; /* in the other world: out of reach */
    CHECK_EQ_INT(strcmp(say(A, "!TP BOB"), "BOB IS OUT OF REACH"), 0);
    b->dim = 0;
    b->dead = true;
    CHECK_EQ_INT(strcmp(say(A, "!TP BOB"), "BOB IS OUT OF REACH"), 0);
    b->dead = false;
    CHECK_EQ_INT(strcmp(say(A, "!KICK ALICE"), "NOT YOURSELF"), 0);
    CHECK_EQ_INT(conn("ALICE") != NULL, 1);
    /* no room for more admins */
    for (i = g_srv->ex.ops_n; i < SRV_OPS_MAX; i++) {
        memset(g_srv->ex.ops[i], 0xE0 + i, NET_ID_BYTES);
        g_srv->ex.op_name[i][0] = 0;
    }
    g_srv->ex.ops_n = SRV_OPS_MAX;
    CHECK_EQ_INT(srv_admin(g_srv, "o bob", text, sizeof text), 0);
    CHECK_EQ_INT(srv_is_op(g_srv, b->hello.id), 0);
    g_srv->ex.ops_n = 1;
}

static void homes(float x, float y, float z)
{
    SrvConn *b = conn("BOB");
    int n;

    bots_move(B, x + 5.0f, y, z + 2.0f);
    bots_run(0.5);
    CHECK_EQ_INT(strncmp(say(B, "!HOME"), "NO HOME YET", 11), 0);
    CHECK_EQ_INT(strncmp(say(B, "!SETHOME"), "HOME SET AT ", 12), 0);
    CHECK_EQ_INT(g_srv->ex.homes_dirty, 1);
    b->x = x + 9.0f; /* went off */
    bots_clear(B);
    say(B, "!HOME");
    CHECK_EQ_INT(close_to(b->x, x + 5.0f) && close_to(b->z, z + 2.0f), 1);
    CHECK_EQ_INT(bots_events(B, NETC_EV_TELEPORT), 1); /* told: put back there */
    bots_clear(B);
    say(B, "!SPAWN");
    CHECK_EQ_INT(close_to(b->x, (float)g_srv->spawn_x + 0.5f) && close_to(b->z, (float)g_srv->spawn_z + 0.5f), 1);
    CHECK_EQ_INT(bots_events(B, NETC_EV_TELEPORT), 1);
    b->dim = 1;
    CHECK_EQ_INT(strcmp(say(B, "!HOME"), "YOUR HOME IS IN THE OTHER WORLD"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!SPAWN"), "NOT FROM THE UNDERWORLD"), 0);
    b->dim = 0;
    b->dead = true;
    CHECK_EQ_INT(strcmp(say(B, "!HOME"), "NOT WHILE DEAD"), 0);
    b->dead = false;
    b->crossing = true;
    CHECK_EQ_INT(strcmp(say(B, "!SPAWN"), "NOT NOW"), 0);
    b->crossing = false;
    bots_move_flags(B, b->x, b->y, b->z, NET_F_RIDE); /* in a cart or boat */
    bots_run(0.3);
    CHECK_EQ_INT(strcmp(say(B, "!HOME"), "GET OFF FIRST"), 0);
    bots_move(B, b->x, b->y, b->z);
    bots_run(0.3);
    /* no room for more homes: a new one refused, the old one kept */
    n = g_srv->ex.homes_n;
    g_srv->ex.homes_n = SRV_HOMES_MAX;
    CHECK_EQ_INT(strcmp(say(A, "!SETHOME"), "NO ROOM FOR MORE HOMES"), 0);
    g_srv->ex.homes_n = n;
    CHECK_EQ_INT(srv_home(g_srv, conn("ALICE")->hello.id, false) == NULL, 1);
}

static void players(void)
{
    float x, y, z;

    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->ex.ops_n, 0);
    CHECK_EQ_INT(bots_connect(A, 0x7F000061u, "ALICE", 61), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000062u, "BOB", 62), 1);
    x = net_unfix(g_bot[A].nc.welcome.pos.x);
    y = net_unfix(g_bot[A].nc.welcome.pos.y);
    z = net_unfix(g_bot[A].nc.welcome.pos.z);
    bots_move(A, x, y, z);
    bots_move(B, x + 3.0f, y, z);
    bots_run(0.5);
    g_bot[A].last_text[0] = g_bot[B].last_text[0] = 0;
    CHECK_EQ_INT(conn("ALICE") && conn("BOB"), 1);
    if (!conn("ALICE") || !conn("BOB"))
        return;
    anyone();
    admin();
    homes(x, y, z);
    say(A, "!KICK BOB");
    bots_run(0.5);
    CHECK_EQ_INT(conn("BOB") == NULL, 1);
    bots_server_stop();
}

/* ops.txt and homes.txt through a restart; none or junk: none. */
static void kept(void)
{
    static const uint8_t alice[NET_ID_BYTES] = {61, 0x5A, 1, 2, 3, 4, 5, 6};
    static const uint8_t bob[NET_ID_BYTES] = {62, 0x5A, 1, 2, 3, 4, 5, 6};
    char text[512], path[300];
    FILE *f;

    CHECK_EQ_INT(bots_server(false), 1); /* the world players() left */
    CHECK_EQ_INT(srv_is_op(g_srv, alice), 1);
    CHECK_EQ_INT(srv_is_op(g_srv, bob), 0);
    CHECK_EQ_INT(srv_home(g_srv, bob, false) != NULL, 1);
    CHECK_EQ_INT(srv_home(g_srv, alice, false) == NULL, 1);
    CHECK_EQ_INT(g_srv->ex.homes_dirty, 0);
    CHECK_EQ_INT(srv_admin(g_srv, "o", text, sizeof text), 1);
    CHECK_EQ_INT(strcmp(text, "ALICE\n"), 0);
    CHECK_EQ_INT(bots_connect(A, 0x7F000061u, "ALICE", 61), 1);
    bots_run(0.3);
    CHECK_EQ_INT(srv_admin(g_srv, "o ALICE", text, sizeof text), 1); /* again: no longer */
    CHECK_EQ_INT(srv_is_op(g_srv, alice), 0);
    CHECK_EQ_INT(srv_admin(g_srv, "o", text, sizeof text), 1);
    CHECK_EQ_INT(strcmp(text, "no admins\n"), 0);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(srv_is_op(g_srv, alice), 0);
    bots_server_stop();
    /* junk lines are passed over, a line twice is one */
    snprintf(path, sizeof path, "%s/ops.txt", BOTS_ROOT);
    f = fopen(path, "w");
    CHECK_EQ_INT(f != NULL, 1);
    if (f) {
        fputs("nothex ALICE\n3d5a010203\n3d5a010203040506 ALICE\n3d5a010203040506 ALICE\n", f);
        fclose(f);
    }
    snprintf(path, sizeof path, "%s/homes.txt", BOTS_ROOT);
    f = fopen(path, "w");
    CHECK_EQ_INT(f != NULL, 1);
    if (f) {
        fputs("3e5a010203040506 9 1 2 3\n3e5a010203040506 0 nan 2 3\nzz\n3e5a010203040506 0 1\n", f);
        fclose(f);
    }
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->ex.ops_n, 1);
    CHECK_EQ_INT(srv_is_op(g_srv, alice), 1);
    CHECK_EQ_INT(g_srv->ex.homes_n, 0); /* no world 9, no nan, too short */
    bots_server_stop();
    CHECK_EQ_INT(bots_server(true), 1); /* wiped: none */
    CHECK_EQ_INT(g_srv->ex.ops_n, 0);
    CHECK_EQ_INT(g_srv->ex.homes_n, 0);
    bots_server_stop();
}

void test_mp2_cmd(void)
{
    slash();
    players();
    kept();
}
