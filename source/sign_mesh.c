#include "sign_mesh.h"

#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "font.h"

/* The words drawn on the signs' boards (sign_mesh.h). */

#define PX (1.0f / SIGN_MESH_PIXELS) /* a font pixel, in blocks */

/* A letter's square, corners bottom-left, bottom-right, top-right, top-left
 * as seen from in front (mesh_face_corner()'s order), cut into two
 * counter-clockwise triangles. */
static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* The square from a0 to a1 across the board (0 its left edge, 1 its right,
 * seen from in front) and b0 to b1 up it, on side `face` of the block at
 * (x, y, z), showing letter g. */
static void letter(MeshVertex *out, int x, int y, int z, int face, float a0, float a1, float b0, float b1,
                   int g)
{
    const signed char *c0 = mesh_face_corner(face, 0);
    const signed char *c1 = mesh_face_corner(face, 1);
    float out_x = (float)block_face_dx(face) * SIGN_MESH_LIFT;
    float out_z = (float)block_face_dz(face) * SIGN_MESH_LIFT;
    float uv[4];
    int i;

    blocktex_glyph_uv(g, uv);
    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = k_order[i];
        float a = (c == 1 || c == 2) ? a1 : a0;
        MeshVertex *v = &out[i];

        v->x = (float)x + c0[0] + (c1[0] - c0[0]) * a + out_x;
        v->y = (float)y + ((c >= 2) ? b1 : b0);
        v->z = (float)z + c0[2] + (c1[2] - c0[2]) * a + out_z;
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0]; /* the right corners get the right edge */
        v->v = (c >= 2) ? uv[3] : uv[1];           /* the top corners the top edge */
        v->r = v->g = v->b = 0.0f;                 /* white ink drawn black (row 9-16): shading would not show */
        v->t = 0.0f;
    }
}

int sign_mesh_letters(const Sign *s, int face, MeshVertex *out)
{
    /* The lines' block, SIGN_LINES high, in the middle of the board. */
    float top = 0.5f + (SIGN_LINES * SIGN_MESH_LINE - (SIGN_MESH_LINE - FONT_H)) * PX / 2.0f;
    int n = 0, k, i;

    for (k = 0; k < SIGN_LINES; k++) {
        const char *line = s->line[k];
        int len = (int)strlen(line);
        float b1 = top - k * SIGN_MESH_LINE * PX, b0 = b1 - FONT_H * PX;
        float left = 0.5f - (len * (FONT_W + 1) - 1) * PX / 2.0f; /* centred */

        for (i = 0; i < len && i < SIGN_LINE_MAX; i++) {
            int g = font_glyph_index(line[i]);
            float a0 = left + i * (FONT_W + 1) * PX;

            if (g < 0)
                continue; /* a space */
            letter(out + n, s->x, s->y, s->z, face, a0, a0 + FONT_W * PX, b0, b1, g);
            n += MESH_FACE_VERTS;
        }
    }
    return n;
}

int sign_mesh_build(Signs *ss, const World *w, float px, float py, float pz, MeshVertex *out)
{
    const Sign *near[SIGN_MESH_SIGNS];
    float dist[SIGN_MESH_SIGNS];
    int faces[SIGN_MESH_SIGNS];
    int i, j, kept = 0, n = 0;

    for (i = 0; i < SIGN_MAX; i++) {
        const Sign *s = &ss->sign[i];
        float dx, dy, dz, d;
        int face;

        if (!s->used)
            continue;
        dx = s->x + 0.5f - px;
        dy = s->y + 0.5f - py;
        dz = s->z + 0.5f - pz;
        d = dx * dx + dy * dy + dz * dz;
        if (d > (float)(SIGN_MESH_REACH * SIGN_MESH_REACH))
            continue;
        face = block_sign_face(world_get(w, s->x, s->y, s->z));
        if (face < 0)
            continue; /* not loaded, or no sign there now */
        /* Into the nearest few, kept nearest first. */
        for (j = kept; j > 0 && dist[j - 1] > d; j--)
            if (j < SIGN_MESH_SIGNS) {
                near[j] = near[j - 1];
                dist[j] = dist[j - 1];
                faces[j] = faces[j - 1];
            }
        if (j < SIGN_MESH_SIGNS) {
            near[j] = s;
            dist[j] = d;
            faces[j] = face;
            if (kept < SIGN_MESH_SIGNS)
                kept++;
        }
    }
    for (i = 0; i < kept; i++)
        n += sign_mesh_letters(near[i], faces[i], out + n);
    return n;
}
