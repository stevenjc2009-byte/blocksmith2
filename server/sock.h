#ifndef SOCK_H
#define SOCK_H

#include <stdbool.h>
#include <stdint.h>

/* mp-: the few TCP calls the server and the PC bots need, the same on
 * Linux (POSIX sockets) and on Windows (winsock), all non-blocking, with
 * TCP_NODELAY on. Addresses are a.b.c.d in one uint32_t (invite.h). */

#ifdef _WIN32
typedef uintptr_t Sock;
#else
typedef int Sock;
#endif
#define SOCK_NONE ((Sock)-1)

bool sock_start(void);
void sock_stop(void);
/* Listen on port at ip (0: every address). */
Sock sock_listen(uint32_t ip, int port);
/* A waiting connection, and where from; SOCK_NONE if none. */
Sock sock_accept(Sock l, uint32_t *ip);
/* host's first IPv4 address (the PC's normal resolver); false if it has none. */
bool sock_resolve(const char *host, uint32_t *ip);
/* Start a connection (it finishes in the background: sock_wait()). */
Sock sock_connect(uint32_t ip, int port);
/* Bytes read (0: none yet), or -1 when it closed or failed. */
int sock_read(Sock s, void *buf, int n);
/* Bytes written (0: try later), or -1 when it failed. */
int sock_write(Sock s, const void *buf, int n);
void sock_close(Sock s);
/* Wait up to ms for any of the n sockets to be readable (or, for those
 * want_write marks, writable). */
void sock_wait(const Sock *s, const bool *want_write, int n, int ms);
/* This machine's IPv4 addresses (not 127.x), up to max; how many. */
int sock_local_addrs(uint32_t *out, int max);
/* Seconds from some start, for clocks. */
double sock_now(void);
void sock_sleep_ms(int ms);

#endif
