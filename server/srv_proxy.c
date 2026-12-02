#include <stdio.h>
#include <string.h>

#include "srv.h"

/* mp-: the PROXY protocol header (srv.h's srv_proxy_parse): what a tunnel
 * (playit.gg) puts first on each connection so the server learns the
 * player's own address instead of the tunnel's 127.0.0.1. Version 2 is
 * binary, version 1 one line of text. */

static const uint8_t k_sig[12] = {'\r', '\n', '\r', '\n', 0, '\r', '\n', 'Q', 'U', 'I', 'T', '\n'};

bool srv_loopback(uint32_t ip)
{
    return (ip >> 24) == 127;
}

/* An IPv6 address as one address that is not 127.x and not anyone's IPv4:
 * a v4-mapped one is its IPv4; else a hash into 240.0.0.0/4 (reserved), so
 * each stays its own player's address for the per-address count and bans. */
static uint32_t fold6(const uint8_t a[16])
{
    static const uint8_t mapped[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
    uint32_t h = 2166136261u;
    int i;

    if (!memcmp(a, mapped, 12))
        return ((uint32_t)a[12] << 24) | ((uint32_t)a[13] << 16) | ((uint32_t)a[14] << 8) | a[15];
    for (i = 0; i < 16; i++)
        h = (h ^ a[i]) * 16777619u;
    return 0xF0000000u | (h & 0x0FFFFFFFu);
}

static int parse_v2(const uint8_t *p, int n, uint32_t *ip)
{
    int len, total;

    if (n < 16)
        return 0;
    if ((p[12] >> 4) != 2 || (p[12] & 15) > 1)
        return -1;
    len = (p[14] << 8) | p[15];
    total = 16 + len;
    if (total > SRV_PROXY_MAX)
        return -1;
    if (n < total)
        return 0;
    if ((p[12] & 15) == 0)
        return total; /* LOCAL: the tunnel itself (a health check), no address */
    if (p[13] == 0x11 && len >= 12) /* TCP over IPv4: source, destination, two ports */
        *ip = ((uint32_t)p[16] << 24) | ((uint32_t)p[17] << 16) | ((uint32_t)p[18] << 8) | p[19];
    else if (p[13] == 0x21 && len >= 36) /* TCP over IPv6 */
        *ip = fold6(p + 16);
    else if (p[13] != 0x00)
        return -1; /* UDP, unix sockets: not for a TCP game */
    return total;
}

static int parse_v1(const uint8_t *p, int n, uint32_t *ip)
{
    static const char head[] = "PROXY ";
    char line[110];
    unsigned a, b, c, d, sp, dp;
    int i, end = -1, m = n < 6 ? n : 6;

    if (memcmp(p, head, (size_t)m))
        return -1;
    for (i = 0; i + 1 < n && i < 107; i++)
        if (p[i] == '\r' && p[i + 1] == '\n') {
            end = i;
            break;
        }
    if (end < 0)
        return n >= 107 ? -1 : 0;
    memcpy(line, p, (size_t)end);
    line[end] = '\0';
    if (!strcmp(line, "PROXY UNKNOWN") || !strncmp(line, "PROXY UNKNOWN ", 14))
        return end + 2;
    if (sscanf(line, "PROXY TCP4 %u.%u.%u.%u %*u.%*u.%*u.%*u %u %u", &a, &b, &c, &d, &sp, &dp) != 6 ||
        a > 255 || b > 255 || c > 255 || d > 255 || sp > 65535 || dp > 65535)
        return -1;
    *ip = (a << 24) | (b << 16) | (c << 8) | d;
    return end + 2;
}

int srv_proxy_parse(const uint8_t *p, int n, uint32_t *ip)
{
    int m;

    if (n <= 0)
        return 0;
    if (p[0] == 'P')
        return parse_v1(p, n, ip);
    m = n < 12 ? n : 12;
    if (memcmp(p, k_sig, (size_t)m))
        return -1;
    return parse_v2(p, n, ip);
}

/* Bytes of a tunnel's connection before its PROXY header is whole: the
 * header gives the player's own address (c->ip), which then gets the checks
 * srv_accept() could not make. False if it is bad (the connection is closed)
 * or not whole yet; true with data and n moved past it. */
bool srv_proxy_take(Server *s, SrvConn *c, const uint8_t **data, int *n)
{
    int room = SRV_PROXY_MAX - c->phead_n, k = *n < room ? *n : room, used, i, from_ip = 0;
    uint32_t ip = c->ip;

    memcpy(c->phead + c->phead_n, *data, (size_t)k);
    c->phead_n += k;
    used = srv_proxy_parse(c->phead, c->phead_n, &ip);
    if (used < 0 || (used == 0 && c->phead_n >= SRV_PROXY_MAX)) {
        srv_drop_conn(s, c, "BAD PROXY HEADER");
        return false;
    }
    if (used == 0)
        return false; /* all of it kept; more to come (SRV_HELLO_WAIT bounds the wait) */
    k = used - (c->phead_n - k); /* of this call's bytes, the ones the header took */
    *data += k;
    *n -= k;
    c->proxy = false;
    c->ip = ip;
    for (i = 0; i < SRV_CONNS; i++)
        if (&s->conn[i] != c && s->conn[i].phase != SRV_FREE && !s->conn[i].proxy && s->conn[i].ip == ip)
            from_ip++;
    if ((!srv_loopback(ip) && from_ip >= SRV_PER_IP) || srv_banned(s, NULL, ip)) {
        srv_drop_conn(s, c, "REFUSED");
        return false;
    }
    return true;
}
