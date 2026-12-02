#include "remoteplayer.h"

#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "blocktex_tag.h"
#include "font.h"
#include "player.h"

/* Other players' name tags (remoteplayer.h), row 9-16: a square facing
 * the camera for the box, then one for each letter on it. */

/* Corners bottom-left, bottom-right, top-right, top-left as seen from the
 * camera, cut into two counter-clockwise triangles (sign_mesh.c's). */
static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* The tag's own axes: across (to the camera's right), up (the camera's up)
 * and where its bottom middle is. */
typedef struct {
    float right[3], up[3], at[3];
} TagFrame;

/* The square from a0 to a1 across and b0 to b1 up, showing texture
 * rectangle uv, brightness lit. */
static void square(MeshVertex *out, const TagFrame *f, float a0, float a1, float b0, float b1,
                   const float uv[4], float lit)
{
    int i, j;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = k_order[i];
        float a = (c == 1 || c == 2) ? a1 : a0, b = (c >= 2) ? b1 : b0;
        MeshVertex *v = &out[i];
        float p[3];

        for (j = 0; j < 3; j++)
            p[j] = f->at[j] + f->right[j] * a + f->up[j] * b;
        v->x = p[0];
        v->y = p[1];
        v->z = p[2];
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
        v->v = (c >= 2) ? uv[3] : uv[1];
        v->r = v->g = v->b = lit;
        v->t = 0.0f;
    }
}

int remote_tag_build(const RemotePlayer *rp, const Camera *eye, MeshVertex *out)
{
    TagFrame f;
    float dx, dy, dz, d, px, half, h, uv[4];
    float sy = sinf(eye->yaw), cy = cosf(eye->yaw), sp = sinf(eye->pitch), cp = cosf(eye->pitch);
    int len, i, n;

    if (!rp->live || !rp->have)
        return 0;
    f.at[0] = rp->x;
    f.at[1] = rp->y + PLAYER_HEIGHT + REMOTE_TAG_LIFT - (rp->sneak ? REMOTE_TAG_SNEAK : 0.0f);
    f.at[2] = rp->z;
    dx = f.at[0] - eye->x;
    dy = f.at[1] - eye->y;
    dz = f.at[2] - eye->z;
    d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > REMOTE_TAG_FAR)
        return 0;
    len = (int)strlen(rp->name);
    if (len > REMOTE_NAME_MAX)
        len = REMOTE_NAME_MAX;

    /* The camera's right and up (camera_forward() crossed with them). */
    f.right[0] = cy;
    f.right[1] = 0.0f;
    f.right[2] = sy;
    f.up[0] = -sp * sy;
    f.up[1] = cp;
    f.up[2] = sp * cy;

    px = d * REMOTE_TAG_GROW > REMOTE_TAG_PX ? d * REMOTE_TAG_GROW : REMOTE_TAG_PX;
    half = ((float)(len * (FONT_W + 1) - 1) / 2.0f + 1.0f) * px; /* a pixel's border all round */
    h = (float)(FONT_H + 2) * px;
    blocktex_tag_uv(uv);
    square(out, &f, -half, half, 0.0f, h, uv, 0.0f);
    n = MESH_FACE_VERTS;
    for (i = 0; i < len; i++) {
        int g = font_glyph_index(rp->name[i]);
        float a0 = -half + (1.0f + (float)(i * (FONT_W + 1))) * px;

        if (g < 0)
            continue; /* a space */
        blocktex_glyph_uv(g, uv);
        square(out + n, &f, a0, a0 + FONT_W * px, px, px + FONT_H * px, uv, 1.0f);
        n += MESH_FACE_VERTS;
    }
    return n;
}
