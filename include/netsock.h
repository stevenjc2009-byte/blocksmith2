#ifndef NETSOCK_H
#define NETSOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "netplay.h"

/* Row 9-15: the 3DS's end of a NetPipe (netplay.h): one TCP socket
 * through soc:u, never blocking (connect, read and write all return at
 * once). The socket service starts on the first open and stays up until
 * netsock_exit() (the update check's own start then finds it up). 3DS
 * only (netsock_3ds.c), so not in the PC tests. */

/* Start connecting to ip:port (ip as invite.h gives it). False (with
 * *why) if the socket service or a socket could not be had. */
bool netsock_open(NetPipe *out, uint32_t ip, int port, const char **why);
/* At the game's end: the socket service down. */
void netsock_exit(void);

#endif
