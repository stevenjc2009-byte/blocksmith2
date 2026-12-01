#include "invite.h"

#include <stdio.h>

#include "net_msg.h"

/* mp-: invite codes (invite.h). */

static const char k_letters[33] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

/* A CRC of `bits` bits (polynomial poly, no reflection, starting at 0)
 * over the top `nbits` bits of v. */
static unsigned crc_bits(uint64_t v, int nbits, int bits, unsigned poly)
{
    unsigned crc = 0, top = 1u << (bits - 1), mask = (1u << bits) - 1u;
    int i;

    for (i = nbits - 1; i >= 0; i--) {
        unsigned in = (unsigned)(v >> i) & 1u;
        unsigned fb = ((crc & top) ? 1u : 0u) ^ in;

        crc = (crc << 1) & mask;
        if (fb)
            crc ^= poly;
    }
    return crc & mask;
}

/* CRC-8 (0x07) and CRC-12 (0x80F): both catch every burst of errors no
 * longer than their width, so any one wrong letter (5 bits) is caught. */
#define CRC8(v, n) crc_bits((v), (n), 8, 0x07u)
#define CRC12(v, n) crc_bits((v), (n), 12, 0x80Fu)

void invite_make(uint32_t ip, int port, char out[INVITE_TEXT])
{
    uint64_t v;
    int letters, i, o = 0;

    if (port == NET_PORT) {
        v = ((uint64_t)ip << 8) | CRC8(ip, 32);
        letters = 8;
    } else {
        uint64_t body = ((uint64_t)ip << 16) | (uint16_t)port;

        v = (body << 12) | CRC12(body, 48);
        letters = 12;
    }
    for (i = 0; i < letters; i++) {
        if (i > 0 && i % 4 == 0)
            out[o++] = '-';
        out[o++] = k_letters[(v >> (5 * (letters - 1 - i))) & 31];
    }
    out[o] = '\0';
}

/* A typed letter's value, -1 for one to skip, -2 for one that is wrong. */
static int letter_value(char c)
{
    int i;

    if (c == '-' || c == ' ')
        return -1;
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    if (c == 'O')
        c = '0';
    if (c == 'I' || c == 'L')
        c = '1';
    for (i = 0; i < 32; i++)
        if (k_letters[i] == c)
            return i;
    return -2;
}

bool invite_read(const char *code, uint32_t *ip, int *port)
{
    uint64_t v = 0;
    int letters = 0, i;

    for (i = 0; code[i]; i++) {
        int k = letter_value(code[i]);

        if (k == -2 || i > 40)
            return false;
        if (k < 0)
            continue;
        if (++letters > 12)
            return false;
        v = (v << 5) | (uint64_t)k;
    }
    if (letters == 8) {
        uint32_t a = (uint32_t)(v >> 8);

        if ((unsigned)(v & 0xFF) != CRC8(a, 32))
            return false;
        *ip = a;
        *port = NET_PORT;
        return true;
    }
    if (letters == 12) {
        uint64_t body = v >> 12;

        if ((unsigned)(v & 0xFFF) != CRC12(body, 48) || (body & 0xFFFF) == 0)
            return false;
        *ip = (uint32_t)(body >> 16);
        *port = (int)(body & 0xFFFF);
        return true;
    }
    return false;
}

/* a.b.c.d[:port]: true with the address and port (NET_PORT if none). */
static bool read_addr(const char *t, uint32_t *ip, int *port)
{
    uint32_t a = 0;
    int part, i = 0, p = 0;

    for (part = 0; part < 4; part++) {
        int v = 0, digits = 0;

        while (t[i] >= '0' && t[i] <= '9') {
            v = v * 10 + (t[i++] - '0');
            if (++digits > 3 || v > 255)
                return false;
        }
        if (digits == 0 || (part < 3 && t[i++] != '.'))
            return false;
        a = (a << 8) | (uint32_t)v;
    }
    if (t[i] == ':') {
        int digits = 0;

        i++;
        while (t[i] >= '0' && t[i] <= '9') {
            p = p * 10 + (t[i++] - '0');
            if (++digits > 5 || p > 65535)
                return false;
        }
        if (digits == 0 || p == 0)
            return false;
    } else {
        p = NET_PORT;
    }
    if (t[i] != '\0')
        return false;
    *ip = a;
    *port = p;
    return true;
}

bool invite_parse(const char *text, uint32_t *ip, int *port)
{
    char t[48];
    int i = 0, o = 0;

    while (text[i] == ' ')
        i++;
    while (text[i] && o < (int)sizeof t - 1)
        t[o++] = text[i++];
    if (text[i])
        return false; /* far too long for either */
    while (o > 0 && t[o - 1] == ' ')
        o--;
    t[o] = '\0';
    return read_addr(t, ip, port) || invite_read(t, ip, port);
}

void invite_addr_text(uint32_t ip, int port, char out[INVITE_ADDR_TEXT])
{
    if (port > 0 && port <= 65535)
        snprintf(out, INVITE_ADDR_TEXT, "%u.%u.%u.%u:%d", (unsigned)(ip >> 24), (unsigned)(ip >> 16) & 255,
                 (unsigned)(ip >> 8) & 255, (unsigned)ip & 255, port);
    else
        snprintf(out, INVITE_ADDR_TEXT, "%u.%u.%u.%u", (unsigned)(ip >> 24), (unsigned)(ip >> 16) & 255,
                 (unsigned)(ip >> 8) & 255, (unsigned)ip & 255);
}
