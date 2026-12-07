#ifndef SERVER_NET_H
#define SERVER_NET_H

#include <signal.h>
#include <stdbool.h>

#include "sock.h"
#include "srv.h"

/* mp-: the admin channel of bs2server (server_admin.c): text lines on
 * 127.0.0.1 at the game port + 1, so only someone on the machine itself
 * (the console, a script) can kick, ban or stop. A line is srv_admin()'s
 * (K, B, U, I, O, S, Q, P) or D for the dashboard's screen; each answer ends
 * with a line holding only ".". */

#define SRV_ADMINS 4
#define SRV_ADMIN_IN 256
#define SRV_ADMIN_OUT 16384

typedef struct {
    Sock s;
    char in[SRV_ADMIN_IN];
    int in_n;
    char out[SRV_ADMIN_OUT];
    int out_n;
} SrvAdminConn;

typedef struct {
    Sock listen;
    SrvAdminConn a[SRV_ADMINS];
} SrvAdmin;

bool srv_admin_open(SrvAdmin *ad, int port);
void srv_admin_close(SrvAdmin *ad);
/* Its sockets for sock_wait(); how many it put in wait[] and want[]. */
int srv_admin_socks(const SrvAdmin *ad, Sock *wait, bool *want);
/* New admins, their lines answered, the answers sent. */
void srv_admin_poll(SrvAdmin *ad, Server *s);

/* The client side: one line sent to the server on game port port, its
 * answer printed (0), or 1 if no server answered. */
int srv_admin_send(int port, const char *line);
/* The console: the screen every 2 seconds, typed lines sent, until *stop. */
int srv_dash_run(int port, volatile sig_atomic_t *stop);

#endif
