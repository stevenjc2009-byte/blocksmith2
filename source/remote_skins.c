#include <string.h>

#include "blocktex.h"
#include "remote_skins.h"
#include "skin.h"

/* Other players' looks in the atlas (remote_skins.h). */

_Static_assert(REMOTE_MAX <= TILE_REMOTE_SKINS, "every player of the table has skin tiles");

void remote_skins_reset(RemoteSkins *s)
{
    memset(s, 0, sizeof *s);
}

bool remote_skins_sync(RemoteSkins *s, const RemotePlayers *rps, uint32_t *atlas)
{
    bool painted = false;
    int k;

    for (k = 0; k < REMOTE_MAX; k++) {
        const RemotePlayer *rp = &rps->p[k];
        SkinLook look;

        if (!rp->live) {
            s->has[k] = false; /* the next to come has to be painted */
            continue;
        }
        if (s->has[k] && memcmp(s->painted[k], rp->outfit, OUTFIT_PARTS) == 0)
            continue;
        outfit_look(rp->outfit, &look);
        skin_paint_at(atlas, &look, skin_first_tile(k + 1));
        memcpy(s->painted[k], rp->outfit, OUTFIT_PARTS);
        s->has[k] = true;
        painted = true;
    }
    return painted;
}
