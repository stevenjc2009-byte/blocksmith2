#include "game_net.h"

#include "under.h"
#include "under_link.h"
#include "under_play.h"

/* und-: the underworld on a server, the game's side (game_net.h). The
 * server times the rift and says when a player crosses (NETC_EV_DIM); the
 * game then swaps its world as single play does (under_net_cross()). Out
 * of game_net.c (400-line rule). 3DS only. */

static bool s_pending; /* dead below, RESPAWN tapped: up first, then survive_respawn() */
static int s_view;

void game_net_dim_join(const SurviveParts *sp, int dim)
{
    under_reset(); /* nothing of single play's link or sky light left */
    s_pending = false;
    if (dim != DIM_HOME && dim_ok(dim))
        (void)under_switch(sp->world, NULL, dim); /* no chunk loaded yet: the dimension and sky light */
}

void game_net_dim_free(void)
{
    under_reset();
    s_pending = false;
}

void game_net_dim(const SurviveParts *sp, const NetEvent *ev)
{
    float pos[3];

    pos[0] = net_unfix(ev->pos.x);
    pos[1] = net_unfix(ev->pos.y);
    pos[2] = net_unfix(ev->pos.z);
    (void)under_net_cross(sp, ev->slot, pos); /* a mesh short of memory streams again */
    if (s_pending && ev->slot == DIM_HOME) {
        s_pending = false;
        (void)survive_respawn(sp, s_view);
    }
}

bool game_net_respawn(const SurviveParts *sp, int view)
{
    if (!s_pending)
        game_net_spill(sp); /* what the player held, to the server's ground where they died */
    if (sp->world->dim == DIM_HOME)
        return survive_respawn(sp, view);
    /* Below: the server takes them up (NETC_EV_DIM), then the respawn.
     * Asked again on another tap while waiting. */
    s_pending = true;
    s_view = view;
    netclient_dim(game_net_client(), DIM_HOME);
    return true;
}
