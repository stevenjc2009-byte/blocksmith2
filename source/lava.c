#include "lava.h"

#include <math.h>

#include "block.h"

/* Lava's touch and burn (lava.h). */

bool lava_touching(const World *w, const Player *p)
{
    int x0 = (int)floorf(p->x - PLAYER_HALF - LAVA_REACH), x1 = (int)floorf(p->x + PLAYER_HALF + LAVA_REACH);
    int y0 = (int)floorf(p->y - LAVA_REACH), y1 = (int)floorf(p->y + PLAYER_HEIGHT + LAVA_REACH);
    int z0 = (int)floorf(p->z - PLAYER_HALF - LAVA_REACH), z1 = (int)floorf(p->z + PLAYER_HALF + LAVA_REACH);
    int x, y, z;

    for (y = y0 < 0 ? 0 : y0; y <= y1 && y < WORLD_HEIGHT; y++)
        for (z = z0; z <= z1; z++)
            for (x = x0; x <= x1; x++)
                if (block_is_lava(world_get(w, x, y, z))) /* fxi-: flowing too */
                    return true;
    return false;
}

int lava_burn(float *wait, bool touching, float dt)
{
    if (!touching) {
        *wait = 0.0f;
        return 0;
    }
    *wait -= dt;
    if (*wait > 0.0f)
        return 0;
    *wait = LAVA_EVERY;
    return LAVA_HURT;
}
