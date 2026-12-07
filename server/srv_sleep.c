#include "srv.h"

#include <math.h>
#include <stdio.h>

#include "bed.h"
#include "sky.h"
#include "under.h"

/* MP-3: the night slept by server.cfg's "sleep" percent of the players
 * (srv_more.h). Counted: alive, above, not crossing between the worlds;
 * in bed: one of those whose moves say so (NET_F_SLEEP, netsleep.h), at
 * night by the server's clock. */

static bool counted(const SrvConn *c)
{
    return c && !c->dead && c->dim == UNDER_OVER && !c->crossing;
}

void srv_sleep_step(Server *s)
{
    bool night = bed_night(s->daytime);
    int i, in = 0, asleep = 0, need, pct = s->cfg.sleep < 1 ? 1 : s->cfg.sleep > 100 ? 100 : s->cfg.sleep;
    char text[NET_CHAT_MAX + 1];

    for (i = 0; i < NET_SLOTS; i++)
        if (counted(s->player[i])) {
            in++;
            if (night && (s->player[i]->st.flags & NET_F_SLEEP))
                asleep++;
        }
    need = (in * pct + 99) / 100;
    if (need < 1)
        need = 1;
    for (i = 0; i < NET_SLOTS; i++) {
        SrvConn *c = s->player[i];
        bool bed = counted(c) && night && (c->st.flags & NET_F_SLEEP);

        if (!c)
            continue;
        if (bed && !c->ex.in_bed) {
            snprintf(text, sizeof text, "%s IS IN BED (%d OF %d)", c->name, asleep, need);
            srv_chat_all(s, NET_FROM_SERVER, text);
        }
        c->ex.in_bed = bed;
    }
    if (asleep > 0 && asleep >= need) {
        s->daytime = sky_advance(floorf(s->daytime) + 1.0f + BED_MORNING, 0.0f);
        srv_times(s);
        srv_chat_all(s, NET_FROM_SERVER, "THE NIGHT WAS SLEPT AWAY");
        srv_log(s, "the night was slept away (%d of %d in bed)", asleep, in);
    }
}
