#include <3ds.h>
#include <math.h>

#include "block.h"
#include "camera.h"
#include "creature.h"
#include "game_net.h"
#include "hand.h"
#include "raycast.h"
#include "survival.h"

/* MP-1: R on another player on a server (game_net.h). 3DS only. */

static uint8_t s_health[NET_SLOTS]; /* each remote's health last frame, for the hit mark */

/* R pressed on a player nearer than any block or animal there: the server
 * is told (it alone says whether it hurt), the arm swings. */
static void strike(NetClient *nc, const SurviveParts *sp)
{
    RayHit hit = { 0 };
    float f[3], dist, block = hand_looked_at(sp->world, sp->cam, &hit) ? hit.dist : (float)RAY_REACH;
    float animal = (float)RAY_REACH + 1.0f;
    int slot;

    camera_forward(sp->cam, f);
    if (creature_ray(survive_animals(), sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2],
                     (float)RAY_REACH, &animal) < 0)
        animal = (float)RAY_REACH + 1.0f;
    slot = netclient_player_ray(nc, sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2], (float)RAY_REACH, &dist);
    if (slot >= 0 && dist <= block && dist < animal) {
        netclient_pvp(nc, slot);
        hand_dig();
    }
}

void game_net_pvp(const SurviveParts *sp, uint32_t down)
{
    NetClient *nc = game_net_client();
    int i;

    if (!nc)
        return;
    if ((down & KEY_R) && !survival_dead(sp->survival))
        strike(nc, sp);
    for (i = 0; i < NET_SLOTS; i++) { /* a player whose health fell: a red mark on them */
        const NetRemote *r = &nc->remote[i];
        NetPose at;

        if (r->present && r->seen && r->health < s_health[i] && netclient_remote_pose(nc, i, &at))
            hand_hit_mark(sp->world, at.x, at.y + 1.0f, at.z);
        s_health[i] = r->present && r->seen ? r->health : 0;
    }
}
