#include <string.h>

#include "game_net.h"

/* Row 9-15 with 9-16: the other players netclient hears about, into the
 * table remoteplayer.h draws (game_net.h). Pure C, so the PC tests run it. */

void game_net_remotes_sync(NetRemoteSync *s, const NetClient *nc, RemotePlayers *rps)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++) {
        const NetRemote *r = &nc->remote[i];
        bool want = r->present && r->seen && i != nc->welcome.slot;
        RemotePlayer *p;

        if (!want) {
            if (s->in[i])
                remotes_leave(rps, i);
            s->in[i] = false;
            continue;
        }
        if (!s->in[i] || strcmp(s->name[i], r->name) != 0) { /* came, or another in the slot */
            if (s->in[i])
                remotes_leave(rps, i); /* someone else: a new body, not a walk from the last one's */
            s->in[i] = false;
            if (!remotes_join(rps, i, r->name, r->outfit))
                continue; /* every slot taken: not drawn */
            memcpy(s->name[i], r->name, sizeof s->name[i]);
            s->in[i] = true;
            s->at[i] = -1.0f;
            s->hits[i] = r->hits;
        }
        p = remotes_get(rps, i);
        if (!p)
            continue;
        if (r->lerp.at != s->at[i]) { /* a new place came: remoteplayer.c eases to it */
            RemoteAt at;

            at.x = net_unfix(r->pos.x);
            at.y = net_unfix(r->pos.y);
            at.z = net_unfix(r->pos.z);
            at.yaw = net_unyaw(r->yaw);
            at.pitch = r->pitch_f;
            remote_update(p, &at);
            s->at[i] = r->lerp.at;
        }
        if (r->hits != s->hits[i]) /* a hit or a place */
            remote_swing(p);
        s->hits[i] = r->hits;
        p->held = r->held;
        p->sneak = (r->flags & NET_F_SNEAK) != 0;
    }
}
