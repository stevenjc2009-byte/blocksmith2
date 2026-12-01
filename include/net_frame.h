#ifndef NET_FRAME_H
#define NET_FRAME_H

#include <stdbool.h>
#include <stdint.h>

#include "net_msg.h"

/* mp-: bytes from a stream socket gathered back into whole frames
 * (net_msg.h: a u16 length, then that many bytes). Bytes arrive in any
 * pieces; netrx_push() takes what fits, netrx_frame() hands out a whole
 * frame once it is all there. A length of 0 or past NET_FRAME_MAX is a
 * broken or hostile peer: bad is set and the connection must close. */

#define NET_RX_CAP (2 * (NET_FRAME_MAX + 2))

typedef struct {
    uint8_t buf[NET_RX_CAP];
    int n;    /* bytes held */
    bool bad;
} NetRx;

void netrx_init(NetRx *rx);

/* Take up to n bytes; returns how many were taken (fewer when full: hand
 * out the frames, then push the rest). */
int netrx_push(NetRx *rx, const uint8_t *data, int n);

/* The next whole frame's payload in *payload: its length, 0 if no whole
 * frame is here yet, -1 if the stream is bad. netrx_pop() lets it go. */
int netrx_frame(NetRx *rx, const uint8_t **payload);
void netrx_pop(NetRx *rx);

#endif
