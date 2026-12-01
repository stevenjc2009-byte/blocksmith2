#ifndef INVITE_H
#define INVITE_H

#include <stdbool.h>
#include <stdint.h>

/* mp-: invite codes (roadmap L-3 / P-10): a server's IPv4 address and
 * port as a short code a friend can type on the join screen. Pure C.
 *
 * The letters are Crockford's base 32 (0-9 and A-Z without I, L, O, U),
 * so nothing reads two ways: typing O is taken as 0, I and L as 1, small
 * letters as capitals, and dashes and spaces are skipped. A server on
 * the usual port (NET_PORT) gets 8 letters, the address's 32 bits and an
 * 8-bit CRC; any other port 12 letters, address, port and a 12-bit CRC.
 * Either CRC catches every single mistyped letter (any burst of errors
 * no longer than its width), so a typo is turned away, not sent to some
 * other address. Shown as XXXX-XXXX or XXXX-XXXX-XXXX.
 *
 * Addresses are a.b.c.d as the number (a << 24) | (b << 16) | (c << 8) | d. */

#define INVITE_TEXT 16 /* the longest code with its dashes, and the NUL */
#define INVITE_ADDR_TEXT 22 /* "255.255.255.255:65535" and the NUL */

/* The code for ip and port (1 .. 65535). */
void invite_make(uint32_t ip, int port, char out[INVITE_TEXT]);

/* Read a code: true, with the address and port, if it is one and its
 * CRC is right. */
bool invite_read(const char *code, uint32_t *ip, int *port);

/* What the join screen takes: an invite code, or a.b.c.d with an
 * optional :port (the usual port if none). */
bool invite_parse(const char *text, uint32_t *ip, int *port);

/* a.b.c.d (and :port when port is not 0) into out. */
void invite_addr_text(uint32_t ip, int port, char out[INVITE_ADDR_TEXT]);

#endif
