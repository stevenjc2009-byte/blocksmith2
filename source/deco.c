#include "deco.h"

#include "block.h"
#include "blocktex.h"
#include "box.h"
#include "dye.h"
#include "item.h"
#include "shape_world.h"
#include "tool.h"

/* BUILD-4: banners and item frames (deco.h). */

/* k_front order, as shape.c's: the front of turn k. */
static const int k_front[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };

bool deco_is(int block)
{
    return block == BLOCK_BANNER || block == BLOCK_ITEM_FRAME;
}

int deco_place_state(int face, int k)
{
    int i;

    for (i = 0; i < 4; i++)
        if (k_front[i] == face)
            return i;
    return k & SHAPE_TURN;
}

int deco_boxes(int block, int state, ShapeBox out[2])
{
    int k = state & SHAPE_TURN;

    if (block == BLOCK_BANNER) {
        shape_box16(&out[0], k, 0, 15, 0, 2, 16, 16); /* the bar along the top */
        shape_box16(&out[1], k, 1, 1, 2, 2, 15, 14);  /* the cloth hanging from it */
        return 2;
    }
    if (block == BLOCK_ITEM_FRAME) {
        shape_box16(&out[0], k, 0, 2, 2, 1, 14, 14);
        return 1;
    }
    return 0;
}

int deco_dye_of(int state)
{
    return (state & DECO_DYE) >> DECO_DYE_SHIFT;
}

void deco_tint(int block, int state, float rgb[3])
{
    if (block == BLOCK_BANNER) {
        dye_tint(ITEM_DYE_WHITE + deco_dye_of(state), rgb);
        return;
    }
    rgb[0] = rgb[1] = rgb[2] = 1.0f;
}

/* A banner dyed dye. */
static bool dyed(World *w, Hotbar *hb, bool survival, int x, int y, int z)
{
    int id = hotbar_block(hb), s = world_shape_state(w, x, y, z), to;

    if (!dye_is(id))
        return false;
    to = (s & ~DECO_DYE) | ((id - ITEM_DYE_WHITE) << DECO_DYE_SHIFT);
    if (to == s || !world_set_shape(w, x, y, z, BLOCK_BANNER, to))
        return false;
    if (survival)
        hotbar_take(hb);
    return true;
}

/* A frame's thing out, or the held thing in. */
static bool framed(World *w, Hotbar *hb, bool survival, Dropped *d, int x, int y, int z)
{
    Box *b = box_at(&w->boxes, x, y, z);
    int id = hotbar_block(hb), slot = hb->chosen;

    if (b != NULL && b->block[0] != BLOCK_AIR) {
        int f = shape_front(world_shape_state(w, x, y, z));

        if (survival)
            dropped_pop(d, (float)x + 0.5f + 0.3f * (float)block_face_dx(f), (float)y + 0.3f,
                        (float)z + 0.5f + 0.3f * (float)block_face_dz(f), b->block[0], b->count[0]);
        box_free(b);
        return true;
    }
    if (id == BLOCK_AIR || (b == NULL && (b = box_get(&w->boxes, x, y, z)) == NULL))
        return false; /* nothing held, or no room for one more Box */
    b->block[0] = id;
    b->count[0] = tool_is(id) ? hb->count[slot] : 1;
    if (survival && tool_is(id)) {
        hb->block[slot] = BLOCK_AIR;
        hb->count[slot] = 0;
    } else if (survival) {
        hotbar_take(hb);
    }
    return true;
}

bool deco_use(World *w, Hotbar *hb, bool survival, Dropped *d, int x, int y, int z)
{
    int b = world_get(w, x, y, z);

    if (b == BLOCK_BANNER)
        return dyed(w, hb, survival, x, y, z);
    return b == BLOCK_ITEM_FRAME && framed(w, hb, survival, d, x, y, z);
}

int deco_frame_item(World *w, int x, int y, int z)
{
    Box *b = world_get(w, x, y, z) == BLOCK_ITEM_FRAME ? box_at(&w->boxes, x, y, z) : NULL;

    return b != NULL ? b->block[0] : BLOCK_AIR;
}

int deco_icon_tile(int id)
{
    return item_is(id) ? item_tile(id) : block_face_tile(id, FACE_POS_Z);
}
