#include <math.h>
#include <string.h>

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
#define TOOL(x_, roll_, size_) { (x_), -0.85f, -1.0f, PI - 0.55f, -0.35f, (roll_), (size_), -0.38f, -0.38f }

static const Rest k_rest[HOLD_KINDS] = {
    [HOLD_BLOCK] = { 0 },
    [HOLD_ITEM] = { 0.48f, -0.22f, -1.0f, -0.55f, -0.15f, 0.15f, 0.38f, 0.0f, 0.0f },
    [HOLD_PICKAXE] = TOOL(0.62f, 0.62f, 0.85f), /* its head sticks out both sides of the handle: further in, smaller */
    [HOLD_AXE] = TOOL(0.86f, 0.62f, 0.95f), /* its blade is on the crosshair side: further out */
    [HOLD_SHOVEL] = TOOL(0.80f, 0.62f, 0.95f),
    [HOLD_HOE] = TOOL(0.86f, 0.62f, 0.95f), /* its blade is on the crosshair side: further out */
    [HOLD_SWORD] = TOOL(0.80f, 0.62f, 0.95f),
    [HOLD_ROD] = TOOL(0.80f, 0.62f, 0.95f),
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

/* Half a turn about the handle's line (the tile's diagonal): the other face
 * of the picture, the working side now on the other side of the handle. An
 * axe and a hoe are held so, their blade towards what they strike. */
static bool turned(int kind)
{
    return kind == HOLD_AXE || kind == HOLD_HOE;
}

static void turn_over(Mat4 *out)
{
    mat4_identity(out);
    out->m[0][0] = out->m[1][1] = 0.0f;
    out->m[0][1] = out->m[1][0] = 1.0f;
    out->m[2][2] = -1.0f;
}

/* A swing's turns about the hand, view axes (rx: positive brings the head
 * to the eye, negative sends it away; ry about the vertical, positive
 * turns it to the left; rz: positive leans the head to the left) and how
 * far the hand moves (view space). */
typedef struct {
    float rx, ry, rz;
    float dx, dy, dz;
} Swing;

/* The swing of kind at u (0 .. 1 through it). Every term is a sine of a
 * whole turn or of half of one squared, so all are zero, and flat in their
 * speed's ends, at both u = 0 and u = 1: it begins and ends at rest, and
 * swings run on into one another with no jump. w winds up one way then
 * the other; wu is the first half of that only, squared (smooth at its
 * ends too: the wind-up before a strike); b is a smooth bell, 0, 1
 * halfway, 0. */
static void swing_of(int kind, float u, Swing *s)
{
    float w = sinf(2.0f * PI * u), c = sinf(PI * u), b = c * c, wu = w > 0.0f ? w * w : 0.0f;

    memset(s, 0, sizeof *s);
    switch (kind) {
    case HOLD_PICKAXE: /* a chop: head drawn back and out, then down and in, towards the crosshair */
    case HOLD_AXE:
        s->rz = -0.20f * wu + 0.20f * b;
        s->rx = 0.12f * wu - 0.12f * b;
        s->dx = -0.04f * b;
        s->dy = 0.06f * wu - 0.06f * b;
        s->dz = -0.10f * b;
        break;
    case HOLD_HOE: /* the same, a wider turn: its turned blade sits nearer the grip */
        s->rz = -0.25f * wu + 0.25f * b;
        s->rx = 0.10f * wu - 0.10f * b;
        s->dx = -0.04f * b;
        s->dy = 0.05f * wu - 0.05f * b;
        s->dz = -0.08f * b;
        break;
    case HOLD_SWORD: /* a slash: out to the right, then through to the left */
        s->rz = -0.18f * wu + 0.16f * b;
        s->ry = -0.25f * b;
        s->rx = -0.10f * b;
        s->dx = -0.04f * b;
        s->dz = -0.06f * b;
        break;
    case HOLD_SHOVEL: /* a scoop: forward and down, then drawn back up */
        s->rx = -0.30f * w;
        s->dy = -0.06f * b;
        s->dz = -0.08f * b;
        s->rz = 0.10f * b;
        break;
    case HOLD_ROD: /* a flick forward */
        s->rx = 0.15f * w - 0.20f * b;
        s->dy = -0.04f * b;
        break;
    default: /* an item: a small dip and tip */
        s->rx = -0.30f * b;
        s->dy = -0.06f * b;
        s->dz = -0.05f * b;
        break;
    }
}

static void place_swung(Mat4 *out, int kind, const Held *h)
{
    const Rest *r;
    Swing s;
    Mat4 m, t;

    if (kind <= HOLD_BLOCK || kind >= HOLD_KINDS) {
        held_place(out, h);
        return;
    }
    r = &k_rest[kind];
    swing_of(kind, held_phase(h), &s);
    mat4_translate(out, r->x + s.dx, r->y + s.dy, r->z + s.dz); /* the hand */
    mat4_rotate_y(&m, s.ry); /* the swing, about the hand */
    mat4_mul(out, out, &m);
    mat4_rotate_x(&m, s.rx);
    mat4_mul(out, out, &m);
    rotate_z(&m, s.rz);
    mat4_mul(out, out, &m);
    mat4_rotate_x(&m, r->pitch); /* the rest pose */
    mat4_mul(out, out, &m);
    mat4_rotate_y(&m, r->yaw);
    mat4_mul(out, out, &m);
    rotate_z(&m, r->roll);
    mat4_mul(out, out, &m);
    mat4_identity(&m);
    m.m[0][0] = m.m[1][1] = m.m[2][2] = r->size;
    mat4_mul(out, out, &m);
    if (turned(kind)) {
        turn_over(&m);
        mat4_mul(out, out, &m);
    }
    mat4_translate(&t, -r->gx, -r->gy, 0.0f);
    mat4_mul(out, out, &t);
}

void heldpose_place(Mat4 *out, int kind, const Held *h)
{
    Mat4 t;

    place_swung(out, kind, h);
    mat4_translate(&t, h->bx, h->by - HELD_LOWER * held_lower(h), 0.0f); /* walk's sway, slot change's drop */
    mat4_mul(out, &t, out);
}

int heldpose_on_figure(MeshVertex *out, const MeshVertex *model, int n, int id, const FigurePose *pose)
{
    if (turned(heldpose_kind(id))) { /* the same half turn as in first person: the blade out front */
        static MeshVertex over[ITEMMODEL_MAX_VERTS];
        int k;

        for (k = 0; k < n && k < ITEMMODEL_MAX_VERTS; k++) {
            over[k] = model[k];
            over[k].x = model[k].y;
            over[k].y = model[k].x;
            over[k].z = -model[k].z;
        }
        return figure_held_tool(out, over, n, pose);
    }
    if (heldpose_is_tool(heldpose_kind(id)))
        return figure_held_tool(out, model, n, pose);
    return held_flat(id) ? figure_held_item(out, model, n, pose) : figure_held(out, model, n, pose);
}
