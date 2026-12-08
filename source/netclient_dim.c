#include "netclient.h"
#include "dim.h" /* DIM-1: DIM_COUNT */

#include <stdlib.h>
#include <string.h>

/* und-: the underworld on a server, the client's side (netclient.h). */

bool netclient_on_dim(NetClient *nc, const uint8_t *p, int n)
{
    NetDim m;
    NetEvent ev;
    NetW w;
    int i;

    if (!net_get_dim(p, n, NET_S_DIM, &m))
        return false;
    /* Everything kept of the world left goes: its chunks' edits, who and
     * what was near, the box open, and edits not sent yet (for that world). */
    for (i = 0; i < NETC_CHUNKS; i++) {
        free(nc->chunks[i].e);
        memset(&nc->chunks[i], 0, sizeof nc->chunks[i]);
    }
    nc->chunk_count = 0;
    for (i = 0; i < NET_SLOTS; i++)
        nc->remote[i].seen = false;
    for (i = 0; i < NETC_CREATURES; i++)
        nc->creature[i].live = false;
    for (i = 0; i < NETC_DROPS; i++)
        nc->drop[i].live = false;
    nc->box_open = false;
    nc->edits_n = 0;
    nc->dim = m.dim;
    /* Taken: the server may listen again. Out now, ahead of anything the
     * game does in the new world. */
    netw_init(&w, nc->out + nc->out_n, NETC_OUT_CAP - nc->out_n);
    net_put_dim(&w, NET_C_DIM, &m); /* the dim alone */
    if (w.err)
        return false;
    nc->out_n += w.n;
    memset(&ev, 0, sizeof ev);
    ev.type = NETC_EV_DIM;
    ev.slot = m.dim;
    ev.pos = m.pos;
    netclient_push_event(nc, &ev);
    return true;
}

void netclient_dim(NetClient *nc, int dim)
{
    NetDim m;
    NetW w;

    if (nc->phase != NETC_PLAYING || !dim_ok(dim))
        return;
    memset(&m, 0, sizeof m);
    m.dim = (uint8_t)dim;
    netw_init(&w, nc->out + nc->out_n, NETC_OUT_CAP - nc->out_n);
    net_put_dim(&w, NET_C_DIM, &m);
    if (w.err)
        nc->broken = true;
    else
        nc->out_n += w.n;
}
