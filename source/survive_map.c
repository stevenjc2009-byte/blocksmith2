#include "block.h"
#include "hand.h"
#include "maptouch.h"
#include "sfx.h"
#include "sound.h"
#include "survive.h"

/* Row 9-11: the edits the map's touches queued (maptouch.h), made with the
 * normal hand's rules; the bits, the sounds and the rebuilds are the hand's. */

bool survive_map_edits(const SurviveParts *sp, MapTab *m)
{
    MapTouchCtx c = { sp->world, sp->player, sp->cam, sp->hotbar, sp->rules, sp->survival,
                      survive_drops() };
    int i;
    bool ok = true;

    for (i = 0; i < m->qn && ok && !(sp->rules->mode == GAMEMODE_SURVIVAL && sp->survival->health <= 0);
         i++) {
        MapTouchResult r = maptouch_apply(&c, m->brk, m->qx[i], m->qz[i]);

        if (r.kind == MAPTOUCH_BROKE) {
            sound_play(SFX_BREAK_STONE + sfx_material(r.broke.block), 1.0f);
            ok = hand_broke_after(sp->world, &r.broke);
        } else if (r.kind == MAPTOUCH_PLACED) {
            sound_play(SFX_PLACE, 0.8f);
            ok = hand_placed_after(sp->world, r.x, r.y, r.z);
        }
    }
    m->qn = 0;
    return ok;
}
