#include "break.h"

#include "block.h"
#include "cane.h"
#include "shape_world.h"

bool break_cell(World *w, int x, int y, int z, HandBroke *br)
{
    int b, above, above_n, hung, f;

    br->block = BLOCK_AIR;
    br->above = BLOCK_AIR;
    br->above_n = 0;
    br->hung = 0;
    b = world_get(w, x, y, z);
    above = world_get(w, x, y + 1, z);
    above_n = above == BLOCK_SUGAR_CANE ? cane_stalk(w, x, y + 1, z) : 1; /* itm- */
    hung = world_hung(w, x, y, z);
    br->state = world_shape_state(w, x, y, z); /* fxs- */
    if (!world_break(w, x, y, z))
        return false;
    br->block = b;
    br->x = x;
    br->y = y;
    br->z = z;
    if ((above == BLOCK_TORCH || above == BLOCK_LANTERN || block_is_plant(above) || block_is_rail(above) || /* rails: row 6-06 */
         block_is_circ_part(above) || /* circ- */
         (block_is_door(above) && !block_door_upper(above))) &&
        world_get(w, x, y + 1, z) != above) { /* a door stood on it: row 5-10 */
        br->above = above;
        br->above_n = above_n;
    }
    for (f = 0; f < FACE_COUNT; f++) { /* row 5-10: the ladders that fell (dye-: and cocoa pods) */
        int lx = x + block_face_dx(f), lz = z + block_face_dz(f);

        if ((hung & ((1 | 1 << WORLD_HUNG_COCOA) << f)) && world_get(w, lx, y, lz) == BLOCK_AIR)
            br->hung |= hung & ((1 | 1 << WORLD_HUNG_COCOA | 1 << WORLD_HUNG_RIPE) << f);
    }
    return true;
}
