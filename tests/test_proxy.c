#include <stdio.h>
#include <string.h>

#include "srvbots.h"
#include "test.h"

/* mp-: a server behind a local tunnel (playit.gg). Its PROXY header gives
 * the player's own address; it is read only with proxy_protocol on AND from
 * 127.x; a bad one closes the connection; 127.x itself is never banned or
 * counted by address. */

#define IP(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))
#define LOOP IP(127, 0, 0, 1)

enum { A, B, C, D };

static const uint8_t SIG[12] = {'\r', '\n', '\r', '\n', 0, '\r', '\n', 'Q', 'U', 'I', 'T', '\n'};

/* A v2 TCP4 header from src into h: 28 bytes. */
static int v2(uint8_t *h, uint32_t src)
{
    memcpy(h, SIG, 12);
    h[12] = 0x21, h[13] = 0x11, h[14] = 0, h[15] = 12;
    h[16] = (uint8_t)(src >> 24), h[17] = (uint8_t)(src >> 16), h[18] = (uint8_t)(src >> 8), h[19] = (uint8_t)src;
    h[20] = 10, h[21] = 0, h[22] = 0, h[23] = 1;
    h[24] = 0x30, h[25] = 0x39, h[26] = 0x63, h[27] = 0xE2;
    return 28;
}

static void parser(void)
{
    uint8_t h[64], m[64];
    uint32_t ip = 0;
    int n = v2(h, IP(1, 2, 3, 4)), i;
    const char *v1 = "PROXY TCP4 5.6.7.8 10.0.0.1 4000 25570\r\n";

    CHECK_EQ_INT(srv_proxy_parse(h, n, &ip), n);
    CHECK_EQ_INT(ip == IP(1, 2, 3, 4), 1);
    for (i = 0; i < n; i++) /* every cut short: "more please", never a verdict */
        CHECK_EQ_INT(srv_proxy_parse(h, i, &ip), 0);
    /* bytes after it are not its */
    memcpy(m, h, (size_t)n);
    m[n] = 0x77;
    CHECK_EQ_INT(srv_proxy_parse(m, n + 1, &ip), n);
    /* v1 */
    ip = 0;
    CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)v1, (int)strlen(v1), &ip), (int)strlen(v1));
    CHECK_EQ_INT(ip == IP(5, 6, 7, 8), 1);
    for (i = 0; i < (int)strlen(v1); i++)
        CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)v1, i, &ip), 0);
    ip = 99;
    CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)"PROXY UNKNOWN\r\n", 15, &ip), 15);
    CHECK_EQ_INT(ip == 99, 1); /* no address given: unchanged */
    CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)"PROXY TCP4 1.2.3.999 1.1.1.1 1 2\r\n", 34, &ip), -1);
    CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)"PROXY TCP4 1.2.3.4 1.1.1.1 99999 2\r\n", 36, &ip), -1);
    CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)"PROXY TCP9 1.2.3.4 1.1.1.1 1 2\r\n", 32, &ip), -1);
    CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)"PRAXY TCP4", 10, &ip), -1);
    {
        char longv1[200];

        memset(longv1, 'x', sizeof longv1);
        memcpy(longv1, "PROXY ", 6); /* no end of line, ever */
        CHECK_EQ_INT(srv_proxy_parse((const uint8_t *)longv1, 200, &ip), -1);
    }
    /* LOCAL: the tunnel's own check, no address */
    memcpy(m, h, (size_t)n);
    m[12] = 0x20, m[13] = 0, m[14] = 0, m[15] = 0;
    ip = 55;
    CHECK_EQ_INT(srv_proxy_parse(m, 16, &ip), 16);
    CHECK_EQ_INT(ip == 55, 1);
    /* IPv6: a v4-mapped one is its IPv4; another is folded off 127.x */
    memset(m, 0, sizeof m);
    memcpy(m, SIG, 12);
    m[12] = 0x21, m[13] = 0x21, m[15] = 36;
    m[26] = 0xFF, m[27] = 0xFF, m[28] = 9, m[29] = 8, m[30] = 7, m[31] = 6;
    CHECK_EQ_INT(srv_proxy_parse(m, 52, &ip), 52);
    CHECK_EQ_INT(ip == IP(9, 8, 7, 6), 1);
    m[26] = 0, m[27] = 0, m[16] = 0x20, m[17] = 0x01;
    CHECK_EQ_INT(srv_proxy_parse(m, 52, &ip), 52);
    CHECK_EQ_INT((ip >> 28) == 0xF, 1);
    CHECK_EQ_INT(srv_loopback(ip), 0);
    /* refused */
    memcpy(m, h, (size_t)n);
    m[0] ^= 1;
    CHECK_EQ_INT(srv_proxy_parse(m, n, &ip), -1); /* signature */
    memcpy(m, h, (size_t)n);
    m[12] = 0x31;
    CHECK_EQ_INT(srv_proxy_parse(m, n, &ip), -1); /* version */
    memcpy(m, h, (size_t)n);
    m[12] = 0x22;
    CHECK_EQ_INT(srv_proxy_parse(m, n, &ip), -1); /* command */
    memcpy(m, h, (size_t)n);
    m[13] = 0x12;
    CHECK_EQ_INT(srv_proxy_parse(m, n, &ip), -1); /* UDP */
    memcpy(m, h, (size_t)n);
    m[14] = 0x10; /* a length of 4096: more than the server will hold */
    CHECK_EQ_INT(srv_proxy_parse(m, n, &ip), -1);
    CHECK_EQ_INT(srv_loopback(IP(127, 255, 0, 3)), 1);
    CHECK_EQ_INT(srv_loopback(IP(128, 0, 0, 1)), 0);
    CHECK_EQ_INT(srv_loopback(IP(126, 255, 255, 255)), 0);
}

static uint32_t g_rng = 99;

static unsigned rnd(void)
{
    g_rng = g_rng * 1103515245u + 12345u;
    return g_rng >> 8;
}

/* Whatever is sent, the answer is -1, 0 or a length within what was given. */
static void fuzz(void)
{
    uint8_t h[300], good[64];
    uint32_t ip;
    int i, k, n, r, gn = v2(good, IP(1, 2, 3, 4));

    for (i = 0; i < 20000; i++) {
        n = (int)(rnd() % 300);
        if (i % 3 == 0) { /* a good start, then noise */
            memcpy(h, good, 28);
            for (k = 0; k < 1 + (int)(rnd() % 4); k++)
                h[rnd() % 28] = (uint8_t)rnd();
            for (k = 28; k < 300; k++)
                h[k] = (uint8_t)rnd();
        } else if (i % 3 == 1) { /* the signature, then noise */
            memcpy(h, good, 12);
            for (k = 12; k < 300; k++)
                h[k] = (uint8_t)rnd();
        } else {
            for (k = 0; k < 300; k++)
                h[k] = (uint8_t)rnd();
            if (i % 2)
                memcpy(h, "PROXY ", 6);
        }
        ip = 0;
        r = srv_proxy_parse(h, n, &ip);
        CHECK_EQ_INT(r >= -1 && r <= n, 1);
    }
    /* and a truncated good header is only ever "more please" */
    for (i = 0; i < gn; i++)
        CHECK_EQ_INT(srv_proxy_parse(good, i, &ip), 0);
}

static void gone(int b)
{
    CHECK_EQ_INT(g_bot[b].open, 0);
    CHECK_EQ_INT(g_bot[b].closed_by_server, 1);
}

/* One connection from the tunnel that sent hdr (n bytes) and nothing more:
 * true if the server still holds it. */
static bool tunnel_conn(uint32_t fake, bool *refused)
{
    uint8_t h[64];
    int id = srv_accept(g_srv, LOOP, g_now), n = v2(h, fake);

    if (id < 0)
        return false;
    srv_input(g_srv, id, h, n);
    *refused = srv_closing(g_srv, id);
    return !*refused;
}

static void server(void)
{
    uint8_t h[64];
    int n, i;
    char text[2048];

    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.proxy_protocol = true;

    /* the header's address is the player's: whole, or a byte at a time */
    n = v2(h, IP(1, 2, 3, 4));
    CHECK_EQ_INT(bots_connect_pre(A, LOOP, h, n, false, "alice", 1), 1);
    CHECK_EQ_INT(g_bot[A].open, 1);
    CHECK_EQ_INT(srv_conn(g_srv, g_bot[A].id)->ip == IP(1, 2, 3, 4), 1);
    CHECK_EQ_INT(srv_players(g_srv), 1);
    n = v2(h, IP(5, 6, 7, 8));
    CHECK_EQ_INT(bots_connect_pre(B, LOOP, h, n, true, "bob", 2), 1);
    CHECK_EQ_INT(g_bot[B].open, 1);
    CHECK_EQ_INT(srv_conn(g_srv, g_bot[B].id)->ip == IP(5, 6, 7, 8), 1);
    CHECK_EQ_INT(srv_players(g_srv), 2);

    /* no header at all from a tunnel with the setting on: not a game client */
    CHECK_EQ_INT(bots_connect(C, LOOP, "carol", 3), 1);
    gone(C);
    CHECK_EQ_INT(srv_players(g_srv), 2);
    /* a bad header, whole or by bytes: closed */
    n = v2(h, IP(9, 9, 9, 9));
    h[3] ^= 0xFF;
    CHECK_EQ_INT(bots_connect_pre(C, LOOP, h, n, false, "carol", 3), 1);
    gone(C);
    CHECK_EQ_INT(bots_connect_pre(C, LOOP, h, n, true, "carol", 3), 1);
    gone(C);
    n = v2(h, IP(9, 9, 9, 9));
    h[13] = 0x12;
    CHECK_EQ_INT(bots_connect_pre(C, LOOP, h, n, false, "carol", 3), 1);
    gone(C);
    CHECK_EQ_INT(srv_players(g_srv), 2);

    /* a header cut short that never finishes: the hello wait ends it */
    n = v2(h, IP(9, 9, 9, 9));
    i = srv_accept(g_srv, LOOP, g_now);
    CHECK_EQ_INT(i >= 0, 1);
    srv_input(g_srv, i, h, 10);
    CHECK_EQ_INT(srv_closing(g_srv, i), 0);
    g_now += SRV_HELLO_WAIT + 1.0;
    srv_tick(g_srv, g_now);
    CHECK_EQ_INT(srv_closing(g_srv, i), 1);
    {
        const uint8_t *p;

        while (srv_output(g_srv, i, &p) > 0)
            srv_sent(g_srv, i, 1);
        srv_closed(g_srv, i);
    }

    /* from a real address the header is not trusted: the address stays, and
     * a header there is not a hello */
    n = v2(h, IP(1, 1, 1, 1));
    CHECK_EQ_INT(bots_connect_pre(C, IP(203, 0, 113, 9), h, n, false, "carol", 3), 1);
    CHECK_EQ_INT(srv_conn(g_srv, g_bot[C].id)->ip == IP(203, 0, 113, 9), 1);
    CHECK_EQ_INT(srv_players(g_srv), 2); /* nobody joined on a header's word */
    CHECK_EQ_INT(bots_connect(C, IP(203, 0, 113, 9), "carol", 3), 1);
    CHECK_EQ_INT(g_bot[C].open, 1);
    CHECK_EQ_INT(srv_conn(g_srv, g_bot[C].id)->ip == IP(203, 0, 113, 9), 1);

    /* a ban of a tunnelled player: stored by id (ip 0), not by 127.0.0.1 */
    CHECK_EQ_INT(srv_ban(g_srv, g_bot[A].nc.welcome.slot), 1);
    CHECK_EQ_INT(g_srv->bans_n, 1);
    CHECK_EQ_INT(g_srv->bans[0].ip == IP(1, 2, 3, 4), 1); /* his own address, not the tunnel's */
    bots_pump();
    gone(A);
    /* that address with a new id: refused through the tunnel too */
    n = v2(h, IP(1, 2, 3, 4));
    CHECK_EQ_INT(bots_connect_pre(D, LOOP, h, n, false, "alias", 9), 1);
    gone(D);
    {
        bool refused;

        CHECK_EQ_INT(tunnel_conn(IP(1, 2, 3, 4), &refused), 0); /* shut as the header ends, before any hello */
        CHECK_EQ_INT(refused, 1);
    }
    /* a ban of a real (not tunnelled) address: shut at once, as before */
    CHECK_EQ_INT(srv_ban(g_srv, g_bot[C].nc.welcome.slot), 1);
    CHECK_EQ_INT(g_srv->bans[1].ip == IP(203, 0, 113, 9), 1);
    bots_pump();
    CHECK_EQ_INT(bots_connect(D, IP(203, 0, 113, 9), "dave", 4), 0);
    /* the same id through the tunnel from another address: refused */
    n = v2(h, IP(1, 2, 3, 77));
    CHECK_EQ_INT(bots_connect_pre(A, LOOP, h, n, false, "alice", 1), 1);
    CHECK_EQ_INT(g_bot[A].nc.reject_code, NET_REJ_BANNED);
    bots_run(0.2);
    CHECK_EQ_INT(g_bot[A].open, 0);
    /* another player at the same tunnel is not caught by it */
    n = v2(h, IP(8, 8, 8, 8));
    CHECK_EQ_INT(bots_connect_pre(D, LOOP, h, n, false, "dave", 4), 1);
    CHECK_EQ_INT(g_bot[D].open, 1);
    CHECK_EQ_INT(g_bot[D].nc.reject_code != NET_REJ_BANNED, 1);
    CHECK_EQ_INT(g_bot[B].open, 1); /* and Bob still plays */
    CHECK_EQ_INT(srv_admin(g_srv, "u", text, sizeof text), 1);
    CHECK_EQ_INT(strstr(text, "127.0.0.1") == NULL, 1); /* the ban list shows no 127.0.0.1 */
    bots_server_stop();
}

static void off_and_limits(void)
{
    uint8_t h[64];
    int n, i, ok = 0;
    bool refused;

    /* setting off (the default): the header is not read, so it is no hello */
    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->cfg.proxy_protocol, 0);
    n = v2(h, IP(1, 2, 3, 4));
    CHECK_EQ_INT(bots_connect_pre(A, LOOP, h, n, false, "alice", 1), 1);
    CHECK_EQ_INT(srv_conn(g_srv, g_bot[A].id)->ip == LOOP, 1);
    CHECK_EQ_INT(srv_players(g_srv), 0);
    /* a plain loopback player keeps 127.0.0.1 and is never banned by it */
    CHECK_EQ_INT(bots_connect(A, LOOP, "alice", 1), 1);
    CHECK_EQ_INT(srv_conn(g_srv, g_bot[A].id)->ip == LOOP, 1);
    CHECK_EQ_INT(bots_connect(B, LOOP, "bob", 2), 1);
    CHECK_EQ_INT(g_bot[B].open, 1);
    CHECK_EQ_INT(srv_ban(g_srv, g_bot[A].nc.welcome.slot), 1);
    CHECK_EQ_INT(g_srv->bans[0].ip, 0);
    bots_pump();
    CHECK_EQ_INT(bots_connect(C, LOOP, "carol", 3), 1); /* the same 127.0.0.1, another id */
    CHECK_EQ_INT(g_bot[C].open, 1);
    CHECK_EQ_INT(g_bot[C].nc.reject_code != NET_REJ_BANNED, 1);
    CHECK_EQ_INT(bots_connect(A, LOOP, "alice", 1), 1); /* the banned id: still refused */
    CHECK_EQ_INT(g_bot[A].nc.reject_code, NET_REJ_BANNED);
    /* a ban written with a local address (an old bans.txt): not matched by address */
    g_srv->bans[g_srv->bans_n].ip = LOOP, g_srv->bans[g_srv->bans_n].id[0] = 77, g_srv->bans[g_srv->bans_n++].name[0] = 'X';
    CHECK_EQ_INT(bots_connect(D, LOOP, "dave", 4), 1);
    CHECK_EQ_INT(g_bot[D].open, 1);
    CHECK_EQ_INT(g_bot[D].nc.reject_code != NET_REJ_BANNED, 1);
    bots_server_stop();

    /* the per-address limit: never for 127.x, still for a real address */
    CHECK_EQ_INT(bots_server(true), 1);
    for (i = 0; i < SRV_PER_IP + 4; i++)
        if (srv_accept(g_srv, LOOP, g_now) >= 0)
            ok++;
    CHECK_EQ_INT(ok, SRV_PER_IP + 4);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(true), 1);
    for (i = ok = 0; i < SRV_PER_IP + 4; i++)
        if (srv_accept(g_srv, IP(203, 0, 113, 9), g_now) >= 0)
            ok++;
    CHECK_EQ_INT(ok, SRV_PER_IP);
    bots_server_stop();
    /* behind a tunnel: nine from one fake address, the ninth is dropped;
     * twelve different fake addresses are all fine */
    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.proxy_protocol = true;
    for (i = ok = 0; i < SRV_PER_IP + 1; i++)
        if (tunnel_conn(IP(44, 0, 0, 1), &refused))
            ok++;
    CHECK_EQ_INT(ok, SRV_PER_IP);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.proxy_protocol = true;
    for (i = ok = 0; i < SRV_PER_IP + 4; i++)
        if (tunnel_conn(IP(44, 0, 0, (unsigned)(i + 1)), &refused))
            ok++;
    CHECK_EQ_INT(ok, SRV_PER_IP + 4);
    bots_server_stop();
    /* a header that itself names a local address (the tunnel's own check) is not counted either */
    CHECK_EQ_INT(bots_server(true), 1);
    g_srv->cfg.proxy_protocol = true;
    for (i = ok = 0; i < SRV_PER_IP + 4; i++)
        if (tunnel_conn(IP(127, 0, 0, 2), &refused))
            ok++;
    CHECK_EQ_INT(ok, SRV_PER_IP + 4);
    bots_server_stop();
}

void test_proxy(void)
{
    parser();
    fuzz();
    server();
    off_and_limits();
}
