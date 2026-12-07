#include "netclient.h"

#include <math.h>
#include <string.h>

/* The v0.4.0 picks, the client's side (netclient.h). */

#define BODY_HALF 0.3f   /* a player's body: 0.6 wide, */
#define BODY_TALL 1.8f   /* 1.8 tall from the feet */

static void send(NetClient *nc, NetW *w)
{
    if (w->err)
        nc->broken = true; /* the server is not reading: give up */
    else
        nc->out_n += w->n;
}

void netclient_mark(NetClient *nc, const NetMark *m)
{
    NetW w;

    if (nc->phase != NETC_PLAYING)
        return;
    netw_init(&w, nc->out + nc->out_n, NETC_OUT_CAP - nc->out_n);
    net_put_mark(&w, NET_C_MARK, m);
    send(nc, &w);
}

void netclient_pvp(NetClient *nc, int slot)
{
    NetW w;

    if (nc->phase != NETC_PLAYING || slot < 0 || slot >= NET_SLOTS)
        return;
    netw_init(&w, nc->out + nc->out_n, NETC_OUT_CAP - nc->out_n);
    net_put_pvp(&w, (unsigned)slot);
    send(nc, &w);
}

/* Where along the ray (o + d * s) it enters the slab lo..hi of one axis:
 * narrows *in and *out; false once they cross (as creature_ray()'s). */
static bool slab(float o, float d, float lo, float hi, float *in, float *out)
{
    float a, b;

    if (fabsf(d) < 1e-6f)
        return o >= lo && o <= hi;
    a = (lo - o) / d;
    b = (hi - o) / d;
    if (a > b) {
        float t = a;
        a = b;
        b = t;
    }
    *in = a > *in ? a : *in;
    *out = b < *out ? b : *out;
    return *in <= *out;
}

int netclient_player_ray(const NetClient *nc, float ox, float oy, float oz, float dx, float dy, float dz,
                         float reach, float *dist)
{
    float len = sqrtf(dx * dx + dy * dy + dz * dz), best = reach;
    int i, found = -1;

    if (len <= 0.0f)
        return -1;
    dx /= len;
    dy /= len;
    dz /= len;
    for (i = 0; i < NET_SLOTS; i++) {
        NetPose p;
        float in = 0.0f, out = best;

        if ((nc->remote[i].flags & NET_F_DEAD) || !netclient_remote_pose(nc, i, &p))
            continue;
        if (slab(ox, dx, p.x - BODY_HALF, p.x + BODY_HALF, &in, &out) &&
            slab(oy, dy, p.y, p.y + BODY_TALL, &in, &out) &&
            slab(oz, dz, p.z - BODY_HALF, p.z + BODY_HALF, &in, &out) && in <= best) {
            best = in;
            found = i;
        }
    }
    if (found >= 0 && dist)
        *dist = best;
    return found;
}
