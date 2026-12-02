#include "door.h"

#include "block.h"
#include "place.h"
#include "shape_world.h"

bool door_toggle(World *w, const Player *p, int x, int y, int z)
{
    int b = world_get(w, x, y, z), low, oy, other, keep;
    bool open;

    if (!block_is_door(b))
        return false;
    low = block_door_upper(b) ? y - 1 : y;
    oy = block_door_upper(b) ? low : low + 1; /* its other half's cell */
    other = world_get(w, x, oy, z);
    open = !block_door_open(b);
    if (!open && (place_hits_player(p, x, low, z) || place_hits_player(p, x, low + 1, z)))
        return false; /* it would shut on the player */
    keep = world_shape_state(w, x, low, z); /* circ-: whether power holds it */
    world_set(w, x, y, z, block_door_with_open(b, open));
    if (other == block_door_other(b))
        world_set(w, x, oy, z, block_door_with_open(other, open));
    if (keep != 0)
        world_set_shape(w, x, low, z, world_get(w, x, low, z), keep);
    return true;
}
