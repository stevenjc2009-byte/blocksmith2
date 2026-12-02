#ifndef NETSOCK_H
#define NETSOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hostaddr.h"
#include "netplay.h"

/* Row 9-15: the 3DS's end of a NetPipe (netplay.h): one TCP socket
 * through soc:u, never blocking (connect, read and write all return at
 * once). The socket service starts on the first open and stays up until
 * netsock_exit() (the update check's own start then finds it up). A host
 * name is looked up on a thread of its own (the resolver blocks), while
 * the pipe's poll() says "not yet"; netplay.h's NP_CONNECT_SECS gives up
 * on the lot. 3DS only (netsock_3ds.c), so not in the PC tests. */

/* Start connecting to a (an address, or a name to look up first). False
 * (with *why) if the socket service or a socket could not be had. */
bool netsock_open(NetPipe *out, const HostAddr *a, const char **why);
/* Why the pipe failed when it knows something better than "could not
 * connect" (a name not found, a lookup too slow); NULL otherwise. */
const char *netsock_why(void);
/* At the game's end: the socket service down. */
void netsock_exit(void);

#endif
