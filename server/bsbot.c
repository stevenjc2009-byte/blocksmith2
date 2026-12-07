#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsbot.h"
#include "hostaddr.h"
#include "invite.h"

/* mp-: bsbot (bsbot.h), for tools/mp-bots.sh and by hand:
 *
 *   bsbot [--host IP|CODE|NAME:PORT] [--port N] [--proxy A.B.C.D] play BOTS SECONDS [far]
 *        bots join, stand, walk, dig, fill a chest, throw a lever that
 *        lights a lamp, chat; each checks it
 *        saw the others; "far" adds one that walks 150 blocks off and must
 *        hear nothing of them. Prints bytes a second idle and walking.
 *   bsbot hold ID NAME SECONDS   stay on; exit 0 once kicked, 3 if never
 *   bsbot reject ID NAME         exit 0 if the server turns it away
 *   bsbot check ID X Y Z BLOCK   exit 0 if the server sent that edit
 *   bsbot rift ID NAME           lights a rift and stands in it: exit 0
 *                                once the server took it below (und-)
 *   bsbot below ID NAME          exit 0 if it joins below (und-)
 *   bsbot pvp ID on|off          two bots, one hits the other: exit 0 if it
 *                                hurt (on) or did not (off) (MP-1)
 *   bsbot cmd ID op|no           types !WHO, !NIGHT: exit 0 if told who is on
 *                                and night made (op) or refused (no) (MP-2)
 *   bsbot sleep ID               two bots (ID an admin): !NIGHT, both to bed:
 *                                exit 0 if the night was slept (MP-3)
 *   bsbot claim ID               two bots: one claims, the other digs there:
 *                                exit 0 if refused and told whose (MP-5)
 *
 * Exit 1 means a check failed, 2 bad arguments, 4 no server. */

uint32_t g_bs_ip = 0x7F000001u;
int g_bs_port = NET_PORT;
uint32_t g_bs_proxy; /* --proxy: every connection starts with a PROXY v2 header naming this player address */

/* The header a tunnel sends: v2, PROXY, TCP over IPv4, from src to 127.0.0.1:port. */
static void proxy_header(uint32_t src, int port, uint8_t h[28])
{
    static const uint8_t sig[12] = {'\r', '\n', '\r', '\n', 0, '\r', '\n', 'Q', 'U', 'I', 'T', '\n'};
    int i;

    memcpy(h, sig, 12);
    h[12] = 0x21;
    h[13] = 0x11;
    h[14] = 0;
    h[15] = 12;
    for (i = 0; i < 4; i++)
        h[16 + i] = (uint8_t)(src >> (24 - 8 * i));
    h[20] = 127;
    h[21] = h[22] = 0;
    h[23] = 1;
    h[24] = 0x9C; /* source port 40000 */
    h[25] = 0x40;
    h[26] = (uint8_t)(port >> 8);
    h[27] = (uint8_t)port;
}

static bool send_proxy(Sock s)
{
    uint8_t h[28];
    int done = 0, tries = 0;

    proxy_header(g_bs_proxy, g_bs_port, h);
    while (done < 28 && tries++ < 1000) {
        int k = sock_write(s, h + done, 28 - done);

        if (k < 0)
            return false;
        done += k;
        if (k == 0)
            sock_sleep_ms(1);
    }
    return done == 28;
}

bool bsbot_open(BsBot *b, uint8_t id0, const char *name)
{
    uint8_t id[NET_ID_BYTES] = {id0, 0xB0, 0x75, 1, 2, 3, 4, 5}, outfit[NET_OUTFIT];
    int i;

    memset(b, 0, sizeof *b);
    for (i = 0; i < NET_OUTFIT; i++)
        outfit[i] = (uint8_t)(id0 * 3 + i);
    b->s = sock_connect(g_bs_ip, g_bs_port);
    if (b->s == SOCK_NONE)
        return false;
    if (g_bs_proxy && !send_proxy(b->s)) {
        sock_close(b->s);
        return false;
    }
    netclient_init(&b->nc, id, name, outfit);
    netclient_start(&b->nc);
    return true;
}

void bsbot_close(BsBot *b)
{
    if (!b->gone) {
        const uint8_t *p;
        int n;

        netclient_bye(&b->nc);
        if ((n = netclient_out(&b->nc, &p)) > 0)
            sock_write(b->s, p, n);
        sock_close(b->s);
    }
    b->gone = true;
    netclient_free(&b->nc);
}

static void events(BsBot *b)
{
    NetEvent ev;

    while (netclient_event(&b->nc, &ev))
        switch (ev.type) {
        case NETC_EV_KICKED:
        case NETC_EV_REJECTED:
            if (ev.type == NETC_EV_KICKED)
                b->kicked = true;
            else
                b->rejected = true;
            snprintf(b->why, sizeof b->why, "%s", ev.text);
            break;
        case NETC_EV_EDIT:
            b->edits_seen++;
            if (ev.x == b->edit_at[0] && ev.y == b->edit_at[1] && ev.z == b->edit_at[2]) {
                b->edit_hits++;
                b->edit_block = ev.block;
            }
            break;
        case NETC_EV_CHAT:
            b->chats_seen++;
            snprintf(b->last_chat, sizeof b->last_chat, "%s", ev.text);
            break;
        case NETC_EV_HURT:
            b->hurts_seen++;
            break;
        case NETC_EV_MARK:
            b->marks_seen++;
            b->last_mark = b->nc.mark_ring[ev.slot % NETC_MARK_RING];
            break;
        case NETC_EV_BOX:
            b->boxes_seen++;
            break;
        case NETC_EV_TELEPORT:
        case NETC_EV_DIM: /* und-: taken across, to the far rift */
            b->x = net_unfix(ev.pos.x);
            b->y = net_unfix(ev.pos.y);
            b->z = net_unfix(ev.pos.z);
            bsbot_move(b, b->x, b->y, b->z, 0.0f);
            break;
        }
}

static void pump(BsBot *b, float dt)
{
    static uint8_t buf[16384];
    const uint8_t *p;
    int n, k;

    if (b->gone)
        return;
    while ((n = sock_read(b->s, buf, sizeof buf)) > 0)
        if (!netclient_feed(&b->nc, buf, n)) {
            n = -1;
            break;
        }
    if (n < 0) { /* closed by the server, or it sent something broken */
        sock_close(b->s);
        b->gone = true;
        events(b);
        return;
    }
    netclient_tick(&b->nc, dt);
    if ((n = netclient_out(&b->nc, &p)) > 0 && (k = sock_write(b->s, p, n)) > 0)
        netclient_sent(&b->nc, k);
    events(b);
}

void bsbot_run(BsBot *bots, int n, double secs)
{
    double until = sock_now() + secs, last = sock_now();

    do {
        Sock wait[BSBOT_MAX];
        double now;
        int i, m = 0;

        for (i = 0; i < n; i++)
            if (!bots[i].gone)
                wait[m++] = bots[i].s;
        sock_wait(wait, NULL, m, 20);
        now = sock_now();
        for (i = 0; i < n; i++)
            pump(&bots[i], (float)(now - last));
        last = now;
    } while (sock_now() < until);
}

void bsbot_move(BsBot *b, float x, float y, float z, float yaw)
{
    NetState st = b->nc.state;

    b->x = x;
    b->y = y;
    b->z = z;
    st.pos.x = net_fix(x);
    st.pos.y = net_fix(y);
    st.pos.z = net_fix(z);
    st.yaw = (uint8_t)(int)(yaw * 256.0f / 6.2831853f);
    st.health = 20;
    netclient_set_state(&b->nc, &st);
}

bool bsbot_join_all(BsBot *bots, int n, double secs)
{
    double until = sock_now() + secs;
    int i, in;

    do {
        bsbot_run(bots, n, 0.05);
        for (in = 0, i = 0; i < n; i++) {
            if (bots[i].gone || bots[i].rejected)
                return false;
            in += bots[i].nc.phase == NETC_PLAYING;
        }
    } while (in < n && sock_now() < until);
    for (i = 0; i < n; i++)
        bsbot_move(&bots[i], net_unfix(bots[i].nc.welcome.pos.x), net_unfix(bots[i].nc.welcome.pos.y),
                   net_unfix(bots[i].nc.welcome.pos.z), 0.0f);
    return in == n;
}

static int hold(uint8_t id, const char *name, double secs)
{
    static BsBot b;
    double until = sock_now() + secs;

    if (!bsbot_open(&b, id, name))
        return 4;
    if (!bsbot_join_all(&b, 1, 5.0)) {
        printf("bsbot: %s could not join (%s)\n", name, b.why);
        return 1;
    }
    printf("bsbot: %s joined as %s\n", name, b.nc.welcome.name);
    fflush(stdout);
    while (!b.gone && sock_now() < until)
        bsbot_run(&b, 1, 0.1);
    printf("bsbot: %s %s%s%s\n", name, b.kicked ? "kicked: " : b.gone ? "closed" : "still on", b.why,
           b.gone ? ", socket closed" : "");
    bsbot_close(&b);
    return b.kicked ? 0 : 3;
}

static int reject(uint8_t id, const char *name)
{
    static BsBot b;
    bool in;

    if (!bsbot_open(&b, id, name)) {
        printf("bsbot: %s: connection refused at once\n", name);
        return 0;
    }
    in = bsbot_join_all(&b, 1, 5.0);
    printf("bsbot: %s %s%s\n", name, in ? "JOINED (should not)" : "turned away: ", in ? "" : b.why[0] ? b.why : "closed");
    bsbot_close(&b);
    return in ? 1 : 0;
}

static int check(uint8_t id, int x, int y, int z, int block)
{
    static BsBot b;
    const NetCellEdit *e;
    int n, i, cell = net_cell(x & 15, y, z & 15);
    bool found = false;

    if (!bsbot_open(&b, id, "CHECKER"))
        return 4;
    if (!bsbot_join_all(&b, 1, 5.0))
        return 1;
    bsbot_run(&b, 1, 1.0);
    n = netclient_chunk_edits(&b.nc, x >> 4, z >> 4, &e);
    for (i = 0; i < n; i++)
        found |= e[i].cell == cell && e[i].block == block;
    printf("bsbot: edit %d %d %d = %d %s (%d edits in that chunk)\n", x, y, z, block, found ? "kept" : "MISSING", n);
    bsbot_close(&b);
    return found ? 0 : 1;
}

int main(int argc, char **argv)
{
    int i = 1, rc = 2;

    while (i + 1 < argc && argv[i][0] == '-') {
        if (!strcmp(argv[i], "--host")) {
            HostAddr a;

            if (!hostaddr_parse(argv[i + 1], &a))
                return 2;
            if (a.named) {
                if (!sock_start() || !sock_resolve(a.host, &a.ip))
                    return 4;
                sock_stop();
            }
            g_bs_ip = a.ip;
            if (a.port != NET_PORT)
                g_bs_port = a.port;
        } else if (!strcmp(argv[i], "--proxy")) {
            int port;

            if (!invite_parse(argv[i + 1], &g_bs_proxy, &port))
                return 2;
        } else if (!strcmp(argv[i], "--port")) {
            g_bs_port = atoi(argv[i + 1]);
        } else {
            return 2;
        }
        i += 2;
    }
    if (i >= argc || !sock_start())
        return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!strcmp(argv[i], "play") && i + 2 < argc)
        rc = bsbot_play(atoi(argv[i + 1]), atof(argv[i + 2]), i + 3 < argc && !strcmp(argv[i + 3], "far")) ? 0 : 1;
    else if (!strcmp(argv[i], "hold") && i + 3 < argc)
        rc = hold((uint8_t)atoi(argv[i + 1]), argv[i + 2], atof(argv[i + 3]));
    else if (!strcmp(argv[i], "reject") && i + 2 < argc)
        rc = reject((uint8_t)atoi(argv[i + 1]), argv[i + 2]);
    else if (!strcmp(argv[i], "check") && i + 5 < argc)
        rc = check((uint8_t)atoi(argv[i + 1]), atoi(argv[i + 2]), atoi(argv[i + 3]), atoi(argv[i + 4]),
                   atoi(argv[i + 5]));
    else if (!strcmp(argv[i], "rift") && i + 2 < argc)
        rc = bsbot_rift((uint8_t)atoi(argv[i + 1]), argv[i + 2]);
    else if (!strcmp(argv[i], "pvp") && i + 2 < argc)
        rc = bsbot_pvp((uint8_t)atoi(argv[i + 1]), !strcmp(argv[i + 2], "on"));
    else if (!strcmp(argv[i], "cmd") && i + 2 < argc)
        rc = bsbot_cmd((uint8_t)atoi(argv[i + 1]), !strcmp(argv[i + 2], "op"));
    else if (!strcmp(argv[i], "sleep") && i + 1 < argc)
        rc = bsbot_sleep((uint8_t)atoi(argv[i + 1]));
    else if (!strcmp(argv[i], "claim") && i + 1 < argc)
        rc = bsbot_claim((uint8_t)atoi(argv[i + 1]));
    else if (!strcmp(argv[i], "mark") && i + 1 < argc)
        rc = bsbot_mark((uint8_t)atoi(argv[i + 1]));
    else if (!strcmp(argv[i], "below") && i + 2 < argc)
        rc = bsbot_below((uint8_t)atoi(argv[i + 1]), argv[i + 2]);
    sock_stop();
    return rc;
}
