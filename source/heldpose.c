#include <math.h>

#include "block.h"
#include "held.h"
#include "heldpose.h"
#include "item.h"
#include "tool.h"

#define PI 3.14159265f

/* One kind's rest pose. The model (the unit square round the origin, the
 * tile's handle at the lower left, its head at the upper right, thickness
 * along z) is moved so the point (gx, gy) is the origin, scaled by size,
 * turned (about the model's z by roll, then y by yaw, then the view's x by pitch),
 * and set with that point at (x, y, z) in view space. */
typedef struct {
    float x, y, z;
    float yaw, pitch, roll;
    float size;
    float gx, gy;
} Rest;

/* A tool: the picture turned round (yaw about PI shows the back, which the
 * model draws mirrored), so its handle end is at the lower right and its
 * head up at the upper left, tipped away from the eye, seen slanted. */
#define TOOL(roll_, size_) { 0.50f, -0.40f, -1.0f, PI - 0.55f, -0.35f, (roll_), (size_), -0.38f, -0.38f }

static const Rest k_rest[HOLD_KINDS] = {
    [HOLD_BLOCK] = { 0 },
    [HOLD_ITEM] = { 0.48f, -0.22f, -1.0f, -0.55f, -0.15f, 0.15f, 0.38f, 0.0f, 0.0f },
    [HOLD_PICKAXE] = TOOL(0.52f, 0.65f),
    [HOLD_AXE] = TOOL(0.52f, 0.65f),
    [HOLD_SHOVEL] = TOOL(0.52f, 0.65f),
    [HOLD_HOE] = TOOL(0.52f, 0.65f),
    [HOLD_SWORD] = TOOL(0.52f, 0.65f),
    [HOLD_ROD] = TOOL(0.52f, 0.65f),
};

int heldpose_kind(int id)
{
    if (id == ITEM_FISHING_ROD)
        return HOLD_ROD;
    if (!held_flat(id))
        return HOLD_BLOCK;
    switch (tool_kind(id)) {
    case TOOL_PICKAXE: return HOLD_PICKAXE;
    case TOOL_AXE:     return HOLD_AXE;
    case TOOL_SHOVEL:  return HOLD_SHOVEL;
    case TOOL_HOE:     return HOLD_HOE;
    case TOOL_SWORD:   return HOLD_SWORD;
    default:           return HOLD_ITEM;
    }
}

int heldpose_is_tool(int kind)
{
    return kind >= HOLD_PICKAXE && kind < HOLD_KINDS;
}

void heldpose_hand(int kind, float out[3])
{
    const Rest *r = &k_rest[kind >= 0 && kind < HOLD_KINDS ? kind : HOLD_ITEM];

    out[0] = r->x;
    out[1] = r->y;
    out[2] = r->z;
}

static void rotate_z(Mat4 *out, float a)
{
    mat4_identity(out);
    out->m[0][0] = out->m[1][1] = cosf(a);
    out->m[0][1] = -sinf(a);
    out->m[1][0] = sinf(a);
}

void heldpose_place(Mat4 *out, int kind, const Held *h)
{
    const Rest *r;
    float dip = held_dip(h);
    Mat4 m, t;

    if (kind <= HOLD_BLOCK || kind >= HOLD_KINDS) {
        held_place(out, h);
        return;
    }
    r = &k_rest[kind];
    /* the swing: the whole thing dips and tips forward about the hand */
    mat4_translate(out, r->x - 0.5f * HELD_SWING_DIP * dip, r->y - HELD_SWING_DIP * dip,
                   r->z - 0.5f * HELD_SWING_DIP * dip);
    mat4_rotate_x(&m, -HELD_SWING_TIP * dip);
    mat4_mul(out, out, &m);
    mat4_rotate_x(&m, r->pitch);
    mat4_mul(out, out, &m);
    mat4_rotate_y(&m, r->yaw);
    mat4_mul(out, out, &m);
    rotate_z(&m, r->roll);
    mat4_mul(out, out, &m);
    mat4_identity(&m);
    m.m[0][0] = m.m[1][1] = m.m[2][2] = r->size;
    mat4_mul(out, out, &m);
    mat4_translate(&t, -r->gx, -r->gy, 0.0f);
    mat4_mul(out, out, &t);
}
