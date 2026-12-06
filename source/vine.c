#include "vine.h"

#include "block.h"

static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };

int vine_walls(const World *w, int x, int y, int z)
{
    int i, walls = 0;

    for (i = 0; i < 4; i++)
        if (block_solid(world_get(w, x + block_face_dx(k_sides[i]), y, z + block_face_dz(k_sides[i]))))
            walls |= 1 << k_sides[i];
    return walls;
}

bool vine_walled(const World *w, int x, int y, int z)
{
    return vine_walls(w, x, y, z) != 0;
}

void vine_settle(World *w, int x, int y, int z)
{
    int i;

    for (i = 0; i < 4; i++) {
        int vx = x + block_face_dx(k_sides[i]), vz = z + block_face_dz(k_sides[i]);

        if (world_get(w, vx, y, vz) == BLOCK_VINE && !vine_walled(w, vx, y, vz))
            world_set(w, vx, y, vz, BLOCK_AIR);
    }
}
