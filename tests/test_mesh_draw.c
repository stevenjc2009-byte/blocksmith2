#include <stdio.h>

#include "camera.h"
#include "mesh_bands.h"
#include "test.h"
#include "test_mesh_edit.h"
#include "view_cull.h"

#include "../source/meshes_draw.c"

/* OPT-4 (12-06): meshes_draw() gives the GPU, for each packed mesh, only
 * the run of bands mesh_bands_run() picks: from face band[b0] (its corner
 * first * MESH_QUAD_VERTS on), that many faces. And the culling rests on
 * each band's faces lying in its rows: every corner of a face in band b
 * within rows 16b .. 16b + 16, VIEW_CULL_MARGIN out (as the box tested).
 * On test_mesh_edit.c's world as test_mesh_part() left it. */

/* Band b's faces in every packed mesh held: corners in its padded rows,
 * band[] rising, all of the list counted. Returns how many are not. */
static int d_bands_wrong(void)
{
    MeshesSlot s;
    int i, j, b, f, k, bad = 0;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            meshes_slot(i, j, &s);
            if (!s.mesh || !s.packed)
                continue;
            bad += s.band[0] != 0 || s.band[MESH_BANDS] * MESH_QUAD_VERTS != s.verts;
            for (b = 0; b < MESH_BANDS; b++) {
                bad += s.band[b + 1] < s.band[b];
                for (f = s.band[b]; f < s.band[b + 1]; f++)
                    for (k = 0; k < MESH_QUAD_VERTS; k++) {
                        float y = ((const PackedVertex *)s.mesh)[f * MESH_QUAD_VERTS + k].y / MESH_PACK_POS;

                        bad += y < (float)(b * MESH_BAND_ROWS) - VIEW_CULL_MARGIN ||
                               y > (float)(b * MESH_BAND_ROWS + MESH_BAND_ROWS) + VIEW_CULL_MARGIN;
                    }
            }
        }
    return bad;
}

/* meshes_draw() from an eye at (8.5, ey, 8.5); *offset: draws not from a
 * list's start. Returns how many draws were not the run of bands seen. */
static int d_draw_wrong(float ey, float yaw, float pitch, int *offset)
{
    Camera cam;
    Mat4 proj, view, mvp;
    MeshesSlot s;
    int i, j, k, first, faces, seen = 0, bad = 0;

    mat4_persp_tilt(&proj, 60.0f * 3.14159265f / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);
    cam.x = 8.5f;
    cam.y = ey;
    cam.z = 8.5f;
    cam.yaw = yaw;
    cam.pitch = pitch;
    camera_view(&view, &cam);
    mat4_mul(&mvp, &proj, &view);
    mesh_edit_draws = 0;
    meshes_draw(&mvp, cam.x, cam.z);
    for (k = 0; k < mesh_edit_draws && k < MESH_EDIT_DRAWS; k++) {
        const PackedVertex *at = mesh_edit_draw_at[k];
        bool found = false;

        for (j = 0; j < WORLD_SLOTS && !found; j++)
            for (i = 0; i < WORLD_SLOTS && !found; i++) {
                meshes_slot(i, j, &s);
                if (!s.mesh || !s.packed || at < (const PackedVertex *)s.mesh ||
                    at >= (const PackedVertex *)s.mesh + s.verts)
                    continue;
                found = true;
                bad += !mesh_bands_run(s.band, &mvp, s.cx, s.cz, &first, &faces) ||
                       at != (const PackedVertex *)s.mesh + first * MESH_QUAD_VERTS ||
                       mesh_edit_draw_faces[k] != faces;
                *offset += first > 0;
            }
        bad += !found;
    }
    for (j = 0; j < WORLD_SLOTS; j++) /* every mesh with a band seen is drawn */
        for (i = 0; i < WORLD_SLOTS; i++) {
            meshes_slot(i, j, &s);
            seen += s.mesh && s.packed && s.verts > 0 && view_cull_chunk_seen(&mvp, s.cx, s.cz) &&
                    mesh_bands_run(s.band, &mvp, s.cx, s.cz, &first, &faces);
        }
    bad += seen != mesh_edit_draws;
    return bad;
}

void test_mesh_draw(void)
{
    int offset = 0;

    CHECK_EQ_INT(d_bands_wrong(), 0);
    CHECK_EQ_INT(d_draw_wrong(70.0f, 0.0f, 0.0f, &offset), 0);
    CHECK_EQ_INT(d_draw_wrong(70.0f, 3.14159265f / 2, -0.35f, &offset), 0);
    CHECK_EQ_INT(d_draw_wrong(110.0f, 3.9f, -0.6f, &offset), 0);
    printf("mdraw: %d draws from past a list's start\n", offset);
    CHECK_EQ_INT(offset > 0, 1); /* the offset was tried */
}
