#include <math.h>

#include "block.h"
#include "figure.h"

/* The player figure (figure.h), row 7-08. Its own frame is in skin
 * pixels: the feet's middle at the origin, +y up, the front towards -z
 * (where a camera with yaw 0 looks), its right hand towards +x. */

#define PI 3.14159265f
#define TWO_PI 6.28318531f
#define HIP 12.0f /* the legs' top and the lean's pivot */

/* A box in the figure's frame, and the line (across, through y and z)
 * it turns about; upper parts also lean with sneaking. */
typedef struct {
    float lo[3], hi[3];
    float py, pz;
    bool upper;
} Box;

static const Box k_box[FIGURE_PARTS] = {
    { { -4.0f, 24.0f, -4.0f }, { 4.0f, 32.0f, 4.0f }, 24.0f, 0.0f, true },  /* head, at the neck */
    { { -4.0f, 12.0f, -2.0f }, { 4.0f, 24.0f, 2.0f }, 12.0f, 0.0f, true },  /* body */
    { { 4.0f, 12.0f, -2.0f }, { 8.0f, 24.0f, 2.0f }, 22.0f, 0.0f, true },   /* right arm, at the shoulder */
    { { -8.0f, 12.0f, -2.0f }, { -4.0f, 24.0f, 2.0f }, 22.0f, 0.0f, true }, /* left arm */
    { { 0.0f, 0.0f, -2.0f }, { 4.0f, 12.0f, 2.0f }, HIP, 0.0f, false },     /* right leg, at the hip */
    { { -4.0f, 0.0f, -2.0f }, { 0.0f, 12.0f, 2.0f }, HIP, 0.0f, false },    /* left leg */
};

/* The held block's middle in the figure's frame: just under and in front
 * of the right fist, before the arm turns. */
static const float k_hand[3] = { 6.0f, 11.0f, -2.5f };

static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* Everything one part needs to go from its own frame to the world. */
typedef struct {
    float ca, sa, py, pz; /* its own turn about x through (py, pz): more swings its bottom forward */
    float ch, sh;         /* row 9-16: the head's turn about its neck, before the lean */
    float cl, sl;         /* the lean about the hips */
    float cy, sy;         /* the yaw */
    float x, y, z;        /* the feet */
} Frame;

/* Point (px, py, pz) of the figure's frame (pixels) into the world. */
static void place(const Frame *f, float px, float py, float pz, float out[3])
{
    float dy = py - f->py, dz = pz - f->pz;
    float y = f->py + dy * f->ca - dz * f->sa;
    float z = f->pz + dy * f->sa + dz * f->ca;
    float tx = px * f->ch - z * f->sh;

    z = px * f->sh + z * f->ch;
    px = tx;
    dy = y - HIP;
    y = HIP + dy * f->cl - z * f->sl;
    z = dy * f->sl + z * f->cl;
    px *= FIGURE_PX;
    y *= FIGURE_PX;
    z *= FIGURE_PX;
    out[0] = f->x + px * f->cy - z * f->sy;
    out[1] = f->y + y;
    out[2] = f->z + px * f->sy + z * f->cy;
}

/* Each part's turn at pose, radians: forward for an arm or leg, up for
 * the head. */
static float part_angle(const FigurePose *p, int part)
{
    switch (part) {
    case SKIN_HEAD:  return p->pitch;
    case SKIN_ARM_R: return (p->sit ? FIGURE_SIT_ARMS : -p->swing) + FIGURE_HIT * p->hit;
    case SKIN_ARM_L: return p->sit ? FIGURE_SIT_ARMS : p->swing;
    case SKIN_LEG_R: return p->sit ? 0.5f * PI : p->swing;
    case SKIN_LEG_L: return p->sit ? 0.5f * PI : -p->swing;
    default:         return 0.0f;
    }
}

static void frame_for(Frame *f, const FigurePose *p, int part)
{
    float a = part_angle(p, part), lean = k_box[part].upper && p->lean ? -FIGURE_LEAN : 0.0f;

    f->ca = cosf(a);
    f->sa = sinf(a);
    f->py = k_box[part].py;
    f->pz = k_box[part].pz;
    f->ch = cosf(part == SKIN_HEAD ? p->head : 0.0f);
    f->sh = sinf(part == SKIN_HEAD ? p->head : 0.0f);
    f->cl = cosf(lean);
    f->sl = sinf(lean);
    f->cy = cosf(p->yaw);
    f->sy = sinf(p->yaw);
    f->x = p->x;
    f->y = p->y;
    f->z = p->z;
}

void figure_walk_init(FigureWalk *w)
{
    w->phase = 0.0f;
    w->amp = 0.0f;
}

void figure_walk(FigureWalk *w, float moved, float dt, bool riding)
{
    float want, ease;

    if (!(moved > 0.0f) || riding)
        moved = 0.0f;
    if (moved > 1.0f)
        moved = 1.0f;
    want = dt > 0.0f ? moved / dt / FIGURE_WALK_FULL : 0.0f;
    if (want > 1.0f)
        want = 1.0f;
    ease = dt * FIGURE_EASE;
    if (ease > 1.0f)
        ease = 1.0f;
    if (ease < 0.0f)
        ease = 0.0f;
    w->amp += (want - w->amp) * ease;
    w->phase = fmodf(w->phase + moved * TWO_PI / FIGURE_STRIDE, TWO_PI);
}

float figure_swing(const FigureWalk *w)
{
    return FIGURE_SWING_MAX * w->amp * sinf(w->phase);
}

int figure_build(MeshVertex out[FIGURE_VERTS], const FigurePose *pose)
{
    int part, face, i, n = 0, first = skin_first_tile(pose->skin);

    for (part = 0; part < FIGURE_PARTS; part++) {
        const Box *b = &k_box[part];
        float at[2][2][2][3]; /* [x high][y high][z high]: that corner in the world */
        Frame f;
        int a, c, d;

        frame_for(&f, pose, part);
        for (a = 0; a < 2; a++) /* 8 corners turned, not 36 vertices */
            for (c = 0; c < 2; c++)
                for (d = 0; d < 2; d++)
                    place(&f, a ? b->hi[0] : b->lo[0], c ? b->hi[1] : b->lo[1], d ? b->hi[2] : b->lo[2],
                          at[a][c][d]);
        for (face = 0; face < FACE_COUNT; face++) {
            float uv[4], shade = mesh_face_shade(face);

            skin_face_uv_at(part, face, first, uv);
            for (i = 0; i < MESH_FACE_VERTS; i++) {
                int k = k_order[i];
                const signed char *o = mesh_face_corner(face, k);
                const float *q = at[o[0] != 0][o[1] != 0][o[2] != 0];
                MeshVertex *v = &out[n++];

                v->x = q[0];
                v->y = q[1];
                v->z = q[2];
                v->u = (k == 1 || k == 2) ? uv[2] : uv[0];
                v->v = (k >= 2) ? uv[3] : uv[1];
                v->r = v->g = v->b = shade;
                v->t = pose->t;
            }
        }
    }
    return n;
}

int figure_held(MeshVertex *out, const MeshVertex *block, int n, const FigurePose *pose)
{
    Frame f;
    float q[3];
    int k;

    if (n < 0)
        n = 0;
    if (n > MESH_ITEM_VERTS)
        n = MESH_ITEM_VERTS;
    frame_for(&f, pose, SKIN_ARM_R);
    for (k = 0; k < n; k++) {
        out[k] = block[k];
        place(&f, k_hand[0] + block[k].x * FIGURE_HELD_PX, k_hand[1] + block[k].y * FIGURE_HELD_PX,
              k_hand[2] + block[k].z * FIGURE_HELD_PX, q);
        out[k].x = q[0];
        out[k].y = q[1];
        out[k].z = q[2];
    }
    return n;
}

int figure_held_item(MeshVertex *out, const MeshVertex *model, int n, const FigurePose *pose)
{
    Frame f;
    float q[3];
    int k;

    if (n < 0)
        n = 0;
    if (n > ITEMMODEL_MAX_VERTS)
        n = ITEMMODEL_MAX_VERTS;
    frame_for(&f, pose, SKIN_ARM_R);
    for (k = 0; k < n; k++) { /* the sprite's plane turned to run forward and up, its tip out front */
        out[k] = model[k];
        place(&f, k_hand[0] + model[k].z * FIGURE_ITEM_PX, k_hand[1] + model[k].y * FIGURE_ITEM_PX,
              k_hand[2] - FIGURE_ITEM_FWD - model[k].x * FIGURE_ITEM_PX, q);
        out[k].x = q[0];
        out[k].y = q[1];
        out[k].z = q[2];
    }
    return n;
}

int figure_held_tool(MeshVertex *out, const MeshVertex *model, int n, const FigurePose *pose)
{
    Frame f;
    float q[3];
    int k;

    if (n < 0)
        n = 0;
    if (n > ITEMMODEL_MAX_VERTS)
        n = ITEMMODEL_MAX_VERTS;
    frame_for(&f, pose, SKIN_ARM_R);
    for (k = 0; k < n; k++) { /* the handle's corner at the fist, the picture running forward and up from it */
        out[k] = model[k];
        place(&f, k_hand[0] + model[k].z * FIGURE_TOOL_PX,
              k_hand[1] + (model[k].y + FIGURE_TOOL_GRIP) * FIGURE_TOOL_PX,
              k_hand[2] - (model[k].x + FIGURE_TOOL_GRIP) * FIGURE_TOOL_PX, q);
        out[k].x = q[0];
        out[k].y = q[1];
        out[k].z = q[2];
    }
    return n;
}
