#include <math.h>
#include <stddef.h>

#include "place.h"

#include "blk.h"
#include "block.h"
#include "cane.h"
#include "hopper.h"
#include "item.h"
#include "more_blk.h"
#include "piston.h"
#include "rail.h"
#include "sapling.h"
#include "shape.h"
#include "shape_face.h"
#include "shape_world.h"
#include "vine.h"

/* The same touching-is-not-overlapping margin as player.c. */
#define EPS 1e-4f

static int down(float v)
{
    return (int)floorf(v);
}

void place_spot(const RayHit *hit, int *x, int *y, int *z)
{
    *x = hit->x + (hit->face == FACE_POS_X) - (hit->face == FACE_NEG_X);
    *y = hit->y + (hit->face == FACE_POS_Y) - (hit->face == FACE_NEG_Y);
    *z = hit->z + (hit->face == FACE_POS_Z) - (hit->face == FACE_NEG_Z);
}

/* The blocks the body covers along one axis run from down(lo + EPS) to
 * down(hi - EPS), as in player.c's box_hits(). */
static bool covers(float lo, float hi, int b)
{
    return b >= down(lo + EPS) && b <= down(hi - EPS);
}

bool place_hits_player(const Player *p, int x, int y, int z)
{
    return covers(p->x - PLAYER_HALF, p->x + PLAYER_HALF, x) &&
           covers(p->y, p->y + PLAYER_HEIGHT, y) &&
           covers(p->z - PLAYER_HALF, p->z + PLAYER_HALF, z);
}

/* Does a block put down take b's place: a plant, but not a crop (row
 * 6-03: a block aimed at wheat goes beside it, as in Minecraft) nor
 * sugar cane (itm-: Minecraft's too)? */
static bool soft(int b)
{
    return block_is_plant(b) && !block_is_crop(b) && b != BLOCK_SUGAR_CANE;
}

bool place_full_top(const World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z);

    return block_solid(b) &&
           (shape_kind(b) == SHAPE_NONE || shape_face_full(b, world_shape_state(w, x, y, z), FACE_POS_Y));
}

bool place_needs_top(int b)
{
    return block_is_rail(b) || block_is_plant(b) || (block_is_door(b) && !block_door_upper(b)) ||
           block_is_circ_part(b) || b == BLOCK_SNOW_LAYER; /* circ-; WORLD-3 */
}

/* fxs-: may plant b (not a crop) go on ground, as in Minecraft? A sapling,
 * short grass, a fern or a flower on grass, snowy grass, dirt or
 * farmland (sapling_ground_ok()); a dead bush on sand, red sand,
 * terracotta, grass, snowy grass or dirt. */
static bool soil_ok(int b, int ground)
{
    if (b == BLOCK_DEAD_BUSH)
        return ground == BLOCK_SAND || ground == BLOCK_RED_SAND ||
               (ground >= BLOCK_TERRACOTTA && ground <= BLOCK_TERRACOTTA_BROWN) ||
               (ground != BLOCK_FARMLAND && sapling_ground_ok(ground));
    return sapling_ground_ok(ground);
}

/* BLK-21: a lily pad goes on the top of still water (a source with air over
 * it), aimed at the water or at what lies under it; the cell is *x, *y, *z. */
static bool pad_spot(const World *w, const RayHit *hit, int *x, int *y, int *z)
{
    *x = hit->x;
    *y = hit->y;
    *z = hit->z;
    if (!block_is_water(world_get(w, *x, *y, *z)))
        place_spot(hit, x, y, z);
    if (*y < 1 || *y + 1 >= WORLD_HEIGHT || world_chunk(w, block_to_chunk(*x), block_to_chunk(*z)) == NULL ||
        !block_is_water(world_get(w, *x, *y, *z)))
        return false;
    while (*y + 2 < WORLD_HEIGHT && block_is_water(world_get(w, *x, *y + 1, *z)))
        (*y)++;
    if (world_get(w, *x, *y, *z) != BLOCK_WATER || world_get(w, *x, *y + 1, *z) != BLOCK_AIR)
        return false;
    (*y)++;
    return true;
}

bool place_block(World *w, const Player *p, const RayHit *hit, int b, int *x, int *y, int *z)
{
    int here;
    bool ladder, door, bed, cocoa, stands;

    if (b == ITEM_COCOA_BEANS) /* dye-: beans planted are a pod */
        b = BLOCK_COCOA_SMALL; /* cocoa-: a beans' pod starts small */
    ladder = block_is_ladder(b), door = block_is_door(b), bed = block_is_bed(b);
    cocoa = block_is_cocoa(b);
    stands = b == BLOCK_TORCH || block_is_plant(b) || ladder || block_is_rail(b) || /* rails: row 6-06 */
             b == BLOCK_LANTERN || cocoa; /* blk-; dye- */

    place_spot(hit, x, y, z);
    /* Row 4-03: aimed at a plant, the block takes the plant's place (as in
     * Minecraft), not the cell beside it. */
    if (soft(world_get(w, hit->x, hit->y, hit->z))) {
        *x = hit->x;
        *y = hit->y;
        *z = hit->z;
    }
    if (b <= BLOCK_AIR || b >= BLOCK_COUNT || block_is_water(b))
        return false;
    if (b == BLOCK_VINE) { /* BLK-20: in air (or a plant's place), against the side of a solid block */
        if (*y < 0 || *y >= WORLD_HEIGHT || world_chunk(w, block_to_chunk(*x), block_to_chunk(*z)) == NULL)
            return false;
        here = world_get(w, *x, *y, *z);
        if ((here != BLOCK_AIR && !soft(here)) || !vine_walled(w, *x, *y, *z))
            return false;
        world_set(w, *x, *y, *z, b);
        return true;
    }
    if (b == BLOCK_LILY_PAD) { /* BLK-21 */
        if (!pad_spot(w, hit, x, y, z))
            return false;
        world_set(w, *x, *y, *z, b);
        return true;
    }
    /* Row 5-10: a ladder hangs on the side it was put against, facing out
     * of it; never on a top or a bottom. */
    if (ladder && (b = block_ladder_facing(hit->face)) == BLOCK_AIR)
        return false;
    if (cocoa && (b = block_cocoa_facing_stage(hit->face, block_cocoa_stage(b))) == BLOCK_AIR) /* dye-: as a ladder, on a side */
        return false;
    if (door) /* row 5-10: put down shut, its lower half, facing as turned */
        b = block_door_first(b) + ((b - block_door_first(b)) & 3); /* shp-: any door kind */
    if (bed) /* row 5-10: put down as its foot, facing as turned */
        b = BLOCK_BED + ((b - BLOCK_BED) & 3);
    if (*y < 0 || *y >= WORLD_HEIGHT || world_chunk(w, block_to_chunk(*x), block_to_chunk(*z)) == NULL)
        return false;
    here = world_get(w, *x, *y, *z);
    /* Row 4-01: a block takes water's place; a torch does not go under water.
     * Row 4-03: anything takes a plant's place. Row 5-03: nor does a plant
     * (the creative picker hands them out). */
    if (here != BLOCK_AIR && !soft(here) && (!block_is_water(here) || stands))
        return false;
    /* A torch stands on a solid block and does not get in the way, so it
     * may go where the player is (row 3-03); a plant too (row 5-03). */
    if (ladder || cocoa) { /* its wall, one step back from the way it faces, is solid (row 5-10) */
        int f = ladder ? block_ladder_face(b) : block_cocoa_face(b);
        int wall = world_get(w, *x - block_face_dx(f), *y, *z - block_face_dz(f));

        if (cocoa ? wall != BLOCK_JUNGLE_LOG : !block_solid(wall)) /* dye-: a pod, on a jungle log only */
            return false;
    } else if (door) { /* row 5-10: two cells high, on solid ground, both clear of the player */
        int up = *y + 1 < WORLD_HEIGHT ? world_get(w, *x, *y + 1, *z) : BLOCK_STONE;

        if (block_is_water(here) || (up != BLOCK_AIR && !soft(up)) ||
            !place_full_top(w, *x, *y - 1, *z) || place_hits_player(p, *x, *y, *z) || /* fxs- */
            place_hits_player(p, *x, *y + 1, *z))
            return false;
        world_set(w, *x, *y + 1, *z, block_door_other(b));
    } else if (bed) { /* row 5-10: two cells long, the head one on, both on solid ground and clear */
        int f = block_bed_face(b), hx = *x + block_face_dx(f), hz = *z + block_face_dz(f);
        int head = world_get(w, hx, *y, hz);

        if (block_is_water(here) || world_chunk(w, block_to_chunk(hx), block_to_chunk(hz)) == NULL ||
            (head != BLOCK_AIR && !soft(head)) || !place_full_top(w, *x, *y - 1, *z) || /* fxs- */
            !place_full_top(w, hx, *y - 1, hz) || place_hits_player(p, *x, *y, *z) ||
            place_hits_player(p, hx, *y, hz))
            return false;
        world_set(w, hx, *y, hz, block_bed_other(b));
    } else if (b == BLOCK_SUGAR_CANE) { /* itm-: on ground by water, or on cane (cane.h) */
        if (!cane_soil_ok(w, *x, *y, *z))
            return false;
    } else if (block_is_plant(b) && !block_is_crop(b) && !soil_ok(b, world_get(w, *x, *y - 1, *z))) {
        return false; /* blk-: a sapling on its soil; fxs-: every plant */
    } else if (stands ? !block_solid(world_get(w, *x, *y - 1, *z)) : place_hits_player(p, *x, *y, *z)) {
        return false;
    } else if (place_needs_top(b) && !place_full_top(w, *x, *y - 1, *z)) {
        return false; /* fxs-: a rail or a plant on a whole top, as in Minecraft */
    }
    world_set(w, *x, *y, *z, b);
    return true;
}

bool place_hit(World *w, const Player *p, const Camera *cam, const RayHit *hit, int b, int *x, int *y, int *z)
{
    if (!(shape_kind(b) != SHAPE_NONE ? shape_place(w, p, cam, hit, b, x, y, z) /* shp- */
                                      : place_block(w, p, hit, block_turned(b, cam->yaw), x, y, z)))
        return false;
    if (b == BLOCK_PILLAR && mor_pillar_state(hit->face) != MOR_UPRIGHT) /* BLK-8: no room in the chunk: upright */
        world_set_shape(w, *x, *y, *z, b, mor_pillar_state(hit->face));
    if (piston_is_base(b) || b == BLOCK_DROPPER) /* BUILD-5: its front towards the player (BUILD-6: a dropper's too) */
        world_set_shape(w, *x, *y, *z, b, piston_place_state(cam->yaw, cam->pitch));
    if (b == BLOCK_HOPPER) /* BUILD-6: into the block it was put against, or down */
        world_set_shape(w, *x, *y, *z, b, hopper_place_state(hit->face));
    if (block_is_rail(b)) /* row 6-06: it joins the rails round it, and they it */
        rail_lay(w, *x, *y, *z, cam->yaw);
    return true;
}
