#ifndef HOSTADDR_H
#define HOSTADDR_H

#include <stdbool.h>
#include <stdint.h>

/* A server named by a host name and port ("foo-bar.gl.at.ply.gg:12345"),
 * for a server reached through a tunnel (docs/multiplayer.md). Pure C: only
 * the typed text is checked here; looking the name up is the platform's
 * (netsock_3ds.c on the 3DS, sock_resolve() on the PC). */

#define HOSTADDR_HOST_MAX 80 /* characters in the name (DNS allows 253; 63 is one label) */
#define HOSTADDR_TEXT 96     /* the longest typed address (name, ':', 5 digits) and the NUL */

typedef struct {
    bool named;                     /* true: look host up; false: ip is the address */
    uint32_t ip;                    /* a.b.c.d as invite.h, when not named */
    int port;
    char host[HOSTADDR_HOST_MAX + 1]; /* lower case, when named */
} HostAddr;

/* host.name:port as typed: letters, digits, dots and dashes, labels of 1 to
 * 63 characters that do not start or end with a dash, at least one letter
 * in the name (so a.b.c.d:port is never taken for one), and a port 1 to
 * 65535 that must be there. True, with host (lower case) and port, if it is
 * one; spaces round it are skipped. */
bool hostaddr_parse_name(const char *text, char host[HOSTADDR_HOST_MAX + 1], int *port);

/* What the join screen takes: an invite code, a.b.c.d[:port], or
 * host.name:port. */
bool hostaddr_parse(const char *text, HostAddr *out);

/* The address to show or share: a.b.c.d[:port] or host:port. */
void hostaddr_text(const HostAddr *a, char out[HOSTADDR_TEXT]);

#endif
