#include "snow.h"

#include <stddef.h>

#include "block.h"
#include "item.h"
#include "place.h"
#include "shape.h"
#include "shape_world.h"

/* WORLD-3: snow layers and snowballs (snow.h). */

_Static_assert(SNOW_LAYER_TOP + 2 == SNOW_LAYERS_MAX, "the top state is one layer short of a block");

int snow_layers(int block, int state)
{
    return block == BLOCK_SNOW_LAYER ? (state & 7) + 1 : 0;
}

bool snow_layer_add(World *w, const Player *p, int x, int y, int z)
{
    int state = world_shape_state(w, x, y, z);

    if (world_get(w, x, y, z) != BLOCK_SNOW_LAYER || (p != NULL && place_hits_player(p, x, y, z)))
        return false;
    if (state >= SNOW_LAYER_TOP) /* the last layer: a whole block */
        return world_set_shape(w, x, y, z, BLOCK_SNOW, 0);
    if (world_set_shape(w, x, y, z, BLOCK_SNOW_LAYER, state + 1))
        return true;
    world_set_shape(w, x, y, z, BLOCK_SNOW_LAYER, state); /* no room for the state: as it was */
    return false;
}

int snow_layer_hide(int state, const int nb_block[6], const int nb_state[6])
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int hide = 0, i;

    for (i = 0; i < 4; i++) {
        int f = k_sides[i];

        if (nb_block[f] == BLOCK_SNOW_LAYER && (nb_state[f] & 7) >= (state & 7))
            hide |= 1 << f;
    }
    return hide;
}

void snow_layers_apply(Chunk *c, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    int x, z;

    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int y = col[z][x].height, k;

            if (y < 0 || y + 1 >= WORLD_HEIGHT || c->blocks[y][z][x] != BLOCK_SNOWY_GRASS)
                continue;
            for (k = y + 1; k < WORLD_HEIGHT && c->blocks[k][z][x] == BLOCK_AIR; k++)
                ;
            if (k == WORLD_HEIGHT) /* nothing over it: a tree's leaves, a roof keep it bare */
                c->blocks[y + 1][z][x] = BLOCK_SNOW_LAYER; /* state 0: one layer, none kept */
        }
}

bool snowball_throw(Arrows *a, Hotbar *hb, bool survival, float ex, float ey, float ez, const float fwd[3])
{
    if (hotbar_block(hb) != ITEM_SNOWBALL || !arrow_throw(a, ex, ey, ez, fwd))
        return false;
    if (survival)
        hotbar_take(hb);
    return true;
}
