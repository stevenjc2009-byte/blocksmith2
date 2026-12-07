#include "shape.h"

#include <math.h>
#include <stdint.h>

#include "block.h"
#include "circ.h"
#include "deco.h"
#include "piston.h"

/* Stairs and slabs (shape.h): what each material is cut from, and its two
 * ids. Another wood's are one line here: { BLOCK_<WOOD>_PLANKS,
 * BLOCK_<WOOD>_STAIRS, BLOCK_<WOOD>_SLAB }, the two ids at the end of
 * block.h's list. Everything else follows from the base: tiles, sound,
 * map colour, break time, tool, fuel and the two recipes (recipe.c). */
static const struct {
    int base, stairs, slab;
} k_materials[] = {
    { BLOCK_PLANKS, BLOCK_OAK_STAIRS, BLOCK_OAK_SLAB },
    { BLOCK_COBBLESTONE, BLOCK_COBBLE_STAIRS, BLOCK_COBBLE_SLAB },
    { BLOCK_STONE, BLOCK_STONE_STAIRS, BLOCK_STONE_SLAB },
    { BLOCK_SANDSTONE, BLOCK_SANDSTONE_STAIRS, BLOCK_SANDSTONE_SLAB },
};

#define MATERIALS ((int)(sizeof k_materials / sizeof k_materials[0]))
_Static_assert(sizeof k_materials / sizeof k_materials[0] <= SHAPE_MATERIALS_MAX, "SHAPE_MATERIALS_MAX");

/* The other shaped blocks: kind and base. */
static const struct {
    int block, kind, base;
} k_others[] = {
    { BLOCK_OAK_TRAPDOOR, SHAPE_TRAPDOOR, BLOCK_PLANKS },
    { BLOCK_OAK_FENCE, SHAPE_FENCE, BLOCK_PLANKS },
    { BLOCK_OAK_FENCE_GATE, SHAPE_GATE, BLOCK_PLANKS },
    { BLOCK_GLASS_PANE, SHAPE_PANE, BLOCK_GLASS },
    { BLOCK_RED_DUST, SHAPE_CIRC, BLOCK_RED_DUST }, /* circ- */
    { BLOCK_RED_TORCH, SHAPE_CIRC, BLOCK_RED_TORCH },
    { BLOCK_LEVER, SHAPE_CIRC, BLOCK_LEVER },
    { BLOCK_BUTTON, SHAPE_CIRC, BLOCK_BUTTON },
    { BLOCK_REPEATER, SHAPE_CIRC, BLOCK_REPEATER },
    { BLOCK_PISTON_HEAD, SHAPE_HEAD, BLOCK_PISTON }, /* BUILD-5: mined, sounds and drops as its piston */
    { BLOCK_STICKY_HEAD, SHAPE_HEAD, BLOCK_STICKY_PISTON },
    { BLOCK_BANNER, SHAPE_DECO, BLOCK_BANNER }, /* BUILD-4 */
    { BLOCK_ITEM_FRAME, SHAPE_DECO, BLOCK_ITEM_FRAME },
    { BLOCK_SNOW_LAYER, SHAPE_LAYER, BLOCK_SNOW }, /* WORLD-3: mined, sounds and looks as snow */
};

/* Every byte's kind and base, made from the two tables on first use. */
static uint8_t s_kind[256], s_base[256];
static bool s_ready;

static void ready(void)
{
    int i;

    if (s_ready)
        return;
    for (i = 0; i < 256; i++)
        s_base[i] = (uint8_t)i;
    for (i = 0; i < MATERIALS; i++) {
        s_kind[k_materials[i].stairs] = SHAPE_STAIRS;
        s_kind[k_materials[i].slab] = SHAPE_SLAB;
        s_base[k_materials[i].stairs] = (uint8_t)k_materials[i].base;
        s_base[k_materials[i].slab] = (uint8_t)k_materials[i].base;
    }
    for (i = 0; i < (int)(sizeof k_others / sizeof k_others[0]); i++) {
        s_kind[k_others[i].block] = (uint8_t)k_others[i].kind;
        s_base[k_others[i].block] = (uint8_t)k_others[i].base;
    }
    s_ready = true;
}

int shape_kind(int block)
{
    if (block < 0 || block > 255)
        return SHAPE_NONE;
    ready();
    return s_kind[block];
}

int shape_base(int block)
{
    if (block < 0 || block > 255)
        return block;
    ready();
    return s_base[block];
}

int shape_materials(void)
{
    return MATERIALS;
}

void shape_material(int i, int *base, int *stairs, int *slab)
{
    if (i < 0 || i >= MATERIALS)
        i = 0;
    *base = k_materials[i].base;
    *stairs = k_materials[i].stairs;
    *slab = k_materials[i].slab;
}

int shape_slab_of(int base)
{
    int i;

    for (i = 0; i < MATERIALS; i++)
        if (k_materials[i].base == base)
            return k_materials[i].slab;
    return -1;
}

/* k_front order, as block.c's: the front of turn k. */
static const int k_front[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };

int shape_front(int state)
{
    return k_front[state & SHAPE_TURN];
}

int shape_place_state(int block, float yaw, int face, float fy)
{
    int kind = shape_kind(block);
    int k = (int)floorf(yaw / 1.5707963f + 0.5f) + 1; /* block_turned()'s */
    bool top = face == FACE_NEG_Y || (face != FACE_POS_Y && fy >= 0.5f);

    k &= SHAPE_TURN;
    switch (kind) {
    case SHAPE_STAIRS:
    case SHAPE_TRAPDOOR:
        return k | (top ? SHAPE_TOP : 0);
    case SHAPE_SLAB:
        return top ? SHAPE_TOP : 0;
    case SHAPE_GATE:
    case SHAPE_PANE:
        return k;
    case SHAPE_CIRC:
        return circ_place_state(block, k);
    case SHAPE_DECO: /* BUILD-4: hung on what it was put against */
        return deco_place_state(face, k);
    default:
        return 0;
    }
}

bool shape_opens(int block)
{
    int kind = shape_kind(block);

    return kind == SHAPE_TRAPDOOR || kind == SHAPE_GATE;
}

int shape_links(int block, int state, const int nb[6])
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int kind = shape_kind(block), links = 0, i;

    if (kind == SHAPE_CIRC)
        return circ_links(block, nb);
    if (kind != SHAPE_FENCE && kind != SHAPE_PANE)
        return 0;
    for (i = 0; i < 4; i++) {
        int o = nb[k_sides[i]], ok = shape_kind(o);

        if (block_opaque(o) || (kind == SHAPE_FENCE && (ok == SHAPE_FENCE || ok == SHAPE_GATE)) ||
            (kind == SHAPE_PANE && (ok == SHAPE_PANE || o == BLOCK_GLASS)))
            links |= 1 << k_sides[i];
    }
    if (kind == SHAPE_PANE && links == 0) { /* alone: across its front */
        int f = shape_front(state);

        links = f == FACE_POS_X || f == FACE_NEG_X ? (1 << FACE_POS_Z) | (1 << FACE_NEG_Z)
                                                   : (1 << FACE_POS_X) | (1 << FACE_NEG_X);
    }
    return links;
}

/* Write a box given in sixteenths, front to +x, turned k quarters round
 * (+x to +z first) about the cell's middle. */
static void put(ShapeBox *b, int k, int x0, int y0, int z0, int x1, int y1, int z1)
{
    float lo[2] = { x0 / 16.0f, z0 / 16.0f }, hi[2] = { x1 / 16.0f, z1 / 16.0f };

    while (k-- > 0) { /* (x, z) to (1 - z, x) */
        float l0 = 1.0f - hi[1], h0 = 1.0f - lo[1];

        lo[1] = lo[0];
        hi[1] = hi[0];
        lo[0] = l0;
        hi[0] = h0;
    }
    b->lo[0] = lo[0];
    b->hi[0] = hi[0];
    b->lo[1] = y0 / 16.0f;
    b->hi[1] = y1 / 16.0f;
    b->lo[2] = lo[1];
    b->hi[2] = hi[1];
}

void shape_box16(ShapeBox *b, int k, int x0, int y0, int z0, int x1, int y1, int z1)
{
    put(b, k, x0, y0, z0, x1, y1, z1);
}

/* An arm from a middle post out to side f, w sixteenths either side of
 * the middle, from y0 to y1. */
static void arm(ShapeBox *b, int f, int post, int w, int y0, int y1)
{
    static const int k_turn[FACE_COUNT] = { 0, 2, 0, 0, 1, 3 }; /* +x, -x, -, -, +z, -z */

    put(b, k_turn[f], 8 + post, y0, 8 - w, 16, y1, 8 + w);
}

/* Boxes for both drawing (tall false) and the body (tall true). */
static int boxes(int block, int state, int links, bool tall, ShapeBox *out)
{
    int k = state & SHAPE_TURN, top = (state & SHAPE_TOP) != 0, n = 0, f;
    bool open = (state & SHAPE_OPEN) != 0;
    int high = tall ? 24 : 16;

    switch (shape_kind(block)) {
    case SHAPE_STAIRS: /* a half slab, and a quarter on it at the back */
        put(&out[n++], k, 0, top ? 8 : 0, 0, 16, top ? 16 : 8, 16);
        put(&out[n++], k, 0, top ? 0 : 8, 0, 8, top ? 8 : 16, 16);
        break;
    case SHAPE_SLAB:
        put(&out[n++], 0, 0, top ? 8 : 0, 0, 16, top ? 16 : 8, 16);
        break;
    case SHAPE_TRAPDOOR:
        if (open) /* stood up against the back */
            put(&out[n++], k, 0, 0, 0, 3, 16, 16);
        else
            put(&out[n++], k, 0, top ? 13 : 0, 0, 16, top ? 16 : 3, 16);
        break;
    case SHAPE_FENCE:
        put(&out[n++], 0, 6, 0, 6, 10, high, 10);
        for (f = 0; f < FACE_COUNT; f++) {
            if (f == FACE_POS_Y || f == FACE_NEG_Y || !(links & (1 << f)))
                continue;
            if (tall) {
                arm(&out[n++], f, 2, 2, 0, high);
            } else { /* two rails */
                arm(&out[n++], f, 2, 1, 6, 9);
                arm(&out[n++], f, 2, 1, 12, 15);
            }
        }
        break;
    case SHAPE_GATE: /* shut across the front, between two posts */
        if (tall) {
            if (!open)
                put(&out[n++], k, 6, 0, 0, 10, high, 16);
            break;
        }
        put(&out[n++], k, 7, 5, 0, 9, 16, 2);
        put(&out[n++], k, 7, 5, 14, 9, 16, 16);
        if (open) { /* each leaf swung back against its post */
            put(&out[n++], k, 1, 6, 0, 7, 15, 2);
            put(&out[n++], k, 1, 6, 14, 7, 15, 16);
        } else {
            put(&out[n++], k, 7, 6, 2, 9, 9, 14);
            put(&out[n++], k, 7, 12, 2, 9, 15, 14);
        }
        break;
    case SHAPE_PANE:
        put(&out[n++], 0, 7, 0, 7, 9, 16, 9);
        for (f = 0; f < FACE_COUNT; f++)
            if (f != FACE_POS_Y && f != FACE_NEG_Y && (links & (1 << f)))
                arm(&out[n++], f, 1, 1, 0, 16);
        break;
    case SHAPE_CIRC: /* the body walks through */
        n = tall ? 0 : circ_boxes(block, state, links, false, out);
        break;
    case SHAPE_HEAD: /* BUILD-5: its plate and its arm */
        n = piston_head_boxes(state, out);
        break;
    case SHAPE_DECO: /* BUILD-4: the body walks through */
        n = tall ? 0 : deco_boxes(block, state, out);
        break;
    case SHAPE_LAYER: /* WORLD-3: two sixteenths a layer; the body meets one fewer */
        f = (state & 7) + (tall ? 0 : 1);
        if (f > 0)
            put(&out[n++], 0, 0, 0, 0, 16, 2 * f, 16);
        break;
    default:
        break;
    }
    return n;
}

int shape_parts(int block, int state, int links, ShapeBox out[SHAPE_BOXES_MAX])
{
    return boxes(block, state, links, false, out);
}

int shape_boxes(int block, int state, int links, ShapeBox out[SHAPE_BOXES_MAX])
{
    return boxes(block, state, links, true, out);
}

int shape_item(int block, ShapeBox out[SHAPE_ITEM_BOXES])
{
    switch (shape_kind(block)) {
    case SHAPE_FENCE: /* a post, its two rails right through it */
        put(&out[0], 0, 6, 0, 6, 10, 16, 10);
        put(&out[1], 1, 0, 6, 7, 16, 9, 9);
        put(&out[2], 1, 0, 12, 7, 16, 15, 9);
        return 3;
    case SHAPE_GATE: /* the posts and the boards between as one */
        put(&out[0], 1, 7, 5, 0, 9, 16, 2);
        put(&out[1], 1, 7, 5, 14, 9, 16, 16);
        put(&out[2], 1, 7, 6, 2, 9, 15, 14);
        return 3;
    case SHAPE_PANE:
        put(&out[0], 1, 7, 0, 0, 9, 16, 16);
        return 1;
    case SHAPE_CIRC:
        return circ_boxes(block, 0, 0, true, out);
    case SHAPE_NONE:
        return 0;
    default: /* stairs, a slab, a trapdoor: as put down facing +x */
        return boxes(block, 0, 0, false, out);
    }
}

bool shape_icon_texel(int block, int x, int y)
{
    bool rail = (y >= 4 && y <= 6) || (y >= 9 && y <= 11);

    switch (shape_kind(block)) {
    case SHAPE_STAIRS: /* the low step on the left, up to the back on the right */
        return y >= 8 || x >= 8;
    case SHAPE_SLAB:
        return y >= 8;
    case SHAPE_LAYER: /* WORLD-3: a thin layer along the bottom */
        return y >= 10;
    case SHAPE_FENCE:
        return (x >= 2 && x <= 5) || (x >= 10 && x <= 13) || rail;
    case SHAPE_GATE:
        return x <= 2 || x >= 13 ? y >= 2 : rail || ((x == 7 || x == 8) && y >= 4 && y <= 11);
    case SHAPE_CIRC:
        return circ_icon_texel(block, x, y);
    default:
        return true;
    }
}
