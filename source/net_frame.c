#include "net_frame.h"

#include <string.h>

/* mp-: frames back out of a byte stream (net_frame.h). */

void netrx_init(NetRx *rx)
{
    rx->n = 0;
    rx->bad = false;
}

int netrx_push(NetRx *rx, const uint8_t *data, int n)
{
    int k = NET_RX_CAP - rx->n;

    if (rx->bad || n <= 0)
        return 0;
    if (k > n)
        k = n;
    memcpy(rx->buf + rx->n, data, (size_t)k);
    rx->n += k;
    return k;
}

/* The length of the frame at the front, or -1 for a bad one. */
static int front_len(NetRx *rx)
{
    int len = rx->buf[0] | (rx->buf[1] << 8);

    if (len < 1 || len > NET_FRAME_MAX) {
        rx->bad = true;
        return -1;
    }
    return len;
}

int netrx_frame(NetRx *rx, const uint8_t **payload)
{
    int len;

    *payload = NULL;
    if (rx->bad)
        return -1;
    if (rx->n < 2)
        return 0;
    len = front_len(rx);
    if (len < 0)
        return -1;
    if (rx->n < 2 + len)
        return 0;
    *payload = rx->buf + 2;
    return len;
}

void netrx_pop(NetRx *rx)
{
    int len;

    if (rx->bad || rx->n < 2)
        return;
    len = front_len(rx);
    if (len < 0 || rx->n < 2 + len)
        return;
    memmove(rx->buf, rx->buf + 2 + len, (size_t)(rx->n - 2 - len));
    rx->n -= 2 + len;
}
