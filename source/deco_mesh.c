#include "deco.h"

#include "block.h"
#include "blocktex.h"
#include "box.h"
#include "dye.h"
#include "shape_world.h"

/* BUILD-4: the things in the item frames, drawn on their boards (deco.h). */

#define LO (3.0f / 16.0f) /* the square's edges across and up the board */
#define HI (13.0f / 16.0f)

/* Corners bottom-left, bottom-right, top-right, top-left as seen from in
 * front (mesh_face_corner()'s order), two counter-clockwise triangles. */
static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* id's square on the board of the frame at (x, y, z), facing side f. */
static void square(MeshVertex *out, int x, int y, int z, int f, int id)
{
    const signed char *c0 = mesh_face_corner(f, 0);
    const signed char *c1 = mesh_face_corner(f, 1);
    float back = -(15.0f / 16.0f - DECO_LIFT); /* from the cell's front side back to the board */
    float uv[4], rgb[3];
    int i;

    blocktex_tile_uv(deco_icon_tile(id), uv);
    dye_tint(id, rgb); /* a dye in its own colour */
    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = k_order[i];
        float a = (c == 1 || c == 2) ? HI : LO;
        MeshVertex *v = &out[i];

        v->x = (float)x + c0[0] + (c1[0] - c0[0]) * a + (float)block_face_dx(f) * back;
        v->y = (float)y + ((c >= 2) ? HI : LO);
        v->z = (float)z + c0[2] + (c1[2] - c0[2]) * a + (float)block_face_dz(f) * back;
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
        v->v = (c >= 2) ? uv[3] : uv[1];
        v->r = rgb[0];
        v->g = rgb[1];
        v->b = rgb[2];
        v->t = 0.0f;
    }
}

int deco_mesh_build(World *w, float px, float py, float pz, MeshVertex *out)
{
    const Box *near[DECO_FRAMES];
    float dist[DECO_FRAMES];
    int i, j, kept = 0, n = 0;

    for (i = 0; i < BOX_MAX; i++) {
        const Box *b = &w->boxes.box[i];
        float dx = (float)b->x + 0.5f - px, dy = (float)b->y + 0.5f - py, dz = (float)b->z + 0.5f - pz, d;

        if (!b->used || b->block[0] == BLOCK_AIR || world_get(w, b->x, b->y, b->z) != BLOCK_ITEM_FRAME)
            continue;
        d = dx * dx + dy * dy + dz * dz;
        if (d > (float)(DECO_REACH * DECO_REACH))
            continue;
        for (j = kept; j > 0 && dist[j - 1] > d; j--) /* into the nearest few, nearest first */
            if (j < DECO_FRAMES) {
                near[j] = near[j - 1];
                dist[j] = dist[j - 1];
            }
        if (j < DECO_FRAMES) {
            near[j] = b;
            dist[j] = d;
            if (kept < DECO_FRAMES)
                kept++;
        }
    }
    for (i = 0; i < kept; i++) {
        const Box *b = near[i];

        square(out + n, b->x, b->y, b->z, shape_front(world_shape_state(w, b->x, b->y, b->z)), b->block[0]);
        n += MESH_FACE_VERTS;
    }
    return n;
}
