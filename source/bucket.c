#include "bucket.h"

#include "block.h"
#include "item.h"
#include "place.h"
#include "under_portal.h"
#include "world_coords.h"

/* bkt- group: buckets (bucket.h). */

bool bucket_is(int id)
{
    return id == ITEM_BUCKET || id == ITEM_WATER_BUCKET || id == ITEM_LAVA_BUCKET;
}

int bucket_of(int b)
{
    return b == BLOCK_WATER ? ITEM_WATER_BUCKET : b == BLOCK_LAVA ? ITEM_LAVA_BUCKET : BLOCK_AIR;
}

int bucket_fluid(int id)
{
    return id == ITEM_WATER_BUCKET ? BLOCK_WATER : id == ITEM_LAVA_BUCKET ? BLOCK_LAVA : BLOCK_AIR;
}

bool bucket_aim(const World *w, int id, float ox, float oy, float oz, float dx, float dy, float dz,
                RayHit *hit)
{
    int mode = id == ITEM_BUCKET         ? RAY_SOURCES
               : id == ITEM_WATER_BUCKET ? RAY_PAST_WATER
               : id == ITEM_LAVA_BUCKET  ? RAY_PAST_LAVA
                                         : -1;

    if (mode < 0)
        return false;
    return raycast_fluid(w, ox, oy, oz, dx, dy, dz, RAY_REACH, mode, hit);
}

/* Does a poured source take b's place: a plant, but not a crop (as
 * place_block()'s rule)? */
static bool soft(int b)
{
    return block_is_plant(b) && !block_is_crop(b);
}

/* Is the slot holding id anywhere in the hotbar? */
static bool held(const Hotbar *hb, int id)
{
    int s;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb->block[s] == id)
            return true;
    return false;
}

/* The empty bucket in the chosen slot takes up the source at the hit cell. */
static int take(World *w, Hotbar *hb, Bag *bag, Dropped *d, const GameRules *r, const Player *p,
                const RayHit *hit, int at[3])
{
    int full = bucket_of(world_get(w, hit->x, hit->y, hit->z)), c = hb->chosen, s;

    if (full == BLOCK_AIR)
        return BUCKET_NONE;
    world_set(w, hit->x, hit->y, hit->z, BLOCK_AIR);
    if (world_get(w, hit->x, hit->y + 1, hit->z) == BLOCK_LILY_PAD) /* BLK-21: it rested on that water */
        world_set(w, hit->x, hit->y + 1, hit->z, BLOCK_AIR);
    if (r->mode == GAMEMODE_CREATIVE) { /* the empty one stays; one full one to hand */
        for (s = 0; s < HOTBAR_SLOTS && !held(hb, full); s++)
            if (hb->block[s] == BLOCK_AIR || hb->count[s] <= 0) {
                hb->block[s] = full;
                hb->count[s] = 1;
            }
    } else if (hb->count[c] <= 1) { /* the last one fills where it is */
        hb->block[c] = full;
        hb->count[c] = 1;
    } else {
        hb->count[c]--;
        if (item_give_n(hb, bag, full, 1) == 0)
            dropped_pop(d, p->x, p->y, p->z, full, 1);
    }
    at[0] = hit->x;
    at[1] = hit->y;
    at[2] = hit->z;
    return BUCKET_TOOK;
}

/* The full bucket in the chosen slot pours its source out. */
static int pour(World *w, Hotbar *hb, const GameRules *r, const Player *p, const RayHit *hit,
                int at[3])
{
    int id = hotbar_block(hb), fluid = bucket_fluid(id), x, y, z, here;

    place_spot(hit, &x, &y, &z);
    if (soft(world_get(w, hit->x, hit->y, hit->z))) {
        x = hit->x;
        y = hit->y;
        z = hit->z;
    }
    if (y < 0 || y >= WORLD_HEIGHT || world_chunk(w, block_to_chunk(x), block_to_chunk(z)) == NULL)
        return BUCKET_NONE;
    here = world_get(w, x, y, z);
    if (here != BLOCK_AIR && !soft(here) &&
        !(fluid == BLOCK_WATER ? block_is_water(here) : block_is_lava(here)))
        return BUCKET_NONE;
    if (fluid == BLOCK_LAVA && place_hits_player(p, x, y, z)) /* lava is solid here */
        return BUCKET_NONE;
    world_set(w, x, y, z, fluid);
    if (fluid == BLOCK_LAVA) /* und-: lava in an obsidian frame lights a rift */
        under_portal_light(w, x, y, z);
    if (r->mode != GAMEMODE_CREATIVE) {
        hb->block[hb->chosen] = ITEM_BUCKET;
        hb->count[hb->chosen] = 1;
    }
    at[0] = x;
    at[1] = y;
    at[2] = z;
    return BUCKET_POURED;
}

int bucket_use(World *w, Hotbar *hb, Bag *bag, Dropped *d, const GameRules *r, const Player *p,
               const RayHit *hit, int at[3])
{
    int id = hotbar_block(hb);

    if (id == ITEM_BUCKET)
        return take(w, hb, bag, d, r, p, hit, at);
    if (id == ITEM_WATER_BUCKET || id == ITEM_LAVA_BUCKET)
        return pour(w, hb, r, p, hit, at);
    return BUCKET_NONE;
}
