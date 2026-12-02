#include "cocoa.h"

#include "block.h"

/* Cocoa pods growing (cocoa.h). */

bool cocoa_grow(World *w, int x, int y, int z, int at[3])
{
    int b = world_get(w, x, y, z), next = block_cocoa_next(b), f = block_cocoa_face(b);

    if (next == BLOCK_AIR ||
        world_get(w, x - block_face_dx(f), y, z - block_face_dz(f)) != BLOCK_JUNGLE_LOG)
        return false;
    world_set(w, x, y, z, next);
    at[0] = x;
    at[1] = y;
    at[2] = z;
    return true;
}
