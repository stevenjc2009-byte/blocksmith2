#include "maptab.h"

/* The MAP tab's state and hit test (maptab.h, row 7-04). */

void maptab_init(MapTab *m)
{
    m->open = false;
    m->x = 0.0f;
    m->z = 0.0f;
    m->yaw = 0.0f;
    m->y = 0.0f;
    mapstore_init(&m->store);
}

void maptab_start(MapTab *m, World *w)
{
    maptab_init(m);
    world_set_map(w, &m->store);
}

bool maptab_hit(int x, int y)
{
    return x >= MAP_TAB_X && x < MAP_TAB_X + MAP_TAB_W && y >= MAP_TAB_Y &&
           y < MAP_TAB_Y + MAP_TAB_H;
}

void maptab_follow(MapTab *m, float x, float z, float yaw)
{
    m->x = x;
    m->z = z;
    m->yaw = yaw;
}

void maptab_height(MapTab *m, float y)
{
    m->y = y;
}
