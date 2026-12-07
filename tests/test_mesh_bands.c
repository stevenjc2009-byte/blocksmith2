#include <string.h>

#include "camera.h"
#include "mesh_bands.h"
#include "test.h"

/* OPT-4 (12-06): mesh_bands.h's pure parts: splicing new bands into an old
 * list, and the run of bands a camera may see. */

static void b_join(void)
{
    /* faces in band 2 (10) and band 3 (20); band 2 rebuilt to 4 faces */
    static const int old_band[MESH_BANDS + 1] = { 0, 0, 0, 10, 30, 30, 30, 30, 30 };
    static const int want[MESH_BANDS + 1] = { 0, 0, 0, 4, 24, 24, 24, 24, 24 };
    PackedVertex old[30 * MESH_QUAD_VERTS], mid[4 * MESH_QUAD_VERTS], out[24 * MESH_QUAD_VERTS];
    int rows[2] = { 32, 48 }, count[MESH_BANDS] = { 4 }, band[MESH_BANDS + 1], k;

    memset(old, 0, sizeof old);
    memset(mid, 0, sizeof mid);
    for (k = 0; k < 30 * MESH_QUAD_VERTS; k++)
        old[k].x = (int16_t)(1000 + k / MESH_QUAD_VERTS);
    for (k = 0; k < 4 * MESH_QUAD_VERTS; k++)
        mid[k].x = (int16_t)(2000 + k / MESH_QUAD_VERTS);
    CHECK_EQ_INT(mesh_bands_joined(old_band, rows, count), 24);
    mesh_bands_join(old, old_band, rows, mid, count, out, band);
    for (k = 0; k <= MESH_BANDS; k++)
        CHECK_EQ_INT(band[k], want[k]);
    CHECK_EQ_INT(out[0].x, 2000);                         /* the new band first */
    CHECK_EQ_INT(out[3 * MESH_QUAD_VERTS + 3].x, 2003);   /* its last corner */
    CHECK_EQ_INT(out[4 * MESH_QUAD_VERTS].x, 1010);       /* then the old band 3 */
    CHECK_EQ_INT(out[24 * MESH_QUAD_VERTS - 1].x, 1029);  /* to its last face */

    /* two bands (3, 4) rebuilt among faces below and above them */
    {
        static const int ob[MESH_BANDS + 1] = { 0, 2, 5, 9, 14, 20, 27, 27, 27 };
        static const int wb[MESH_BANDS + 1] = { 0, 2, 5, 9, 10, 13, 20, 20, 20 };
        PackedVertex o2[27 * MESH_QUAD_VERTS], m2[4 * MESH_QUAD_VERTS], r2[20 * MESH_QUAD_VERTS];
        int rw[2] = { 48, 80 }, ct[MESH_BANDS] = { 1, 3 };

        memset(o2, 0, sizeof o2);
        memset(m2, 0, sizeof m2);
        for (k = 0; k < 27 * MESH_QUAD_VERTS; k++)
            o2[k].x = (int16_t)(1000 + k / MESH_QUAD_VERTS);
        for (k = 0; k < 4 * MESH_QUAD_VERTS; k++)
            m2[k].x = (int16_t)(2000 + k / MESH_QUAD_VERTS);
        CHECK_EQ_INT(mesh_bands_joined(ob, rw, ct), 20);
        mesh_bands_join(o2, ob, rw, m2, ct, r2, band);
        for (k = 0; k <= MESH_BANDS; k++)
            CHECK_EQ_INT(band[k], wb[k]);
        CHECK_EQ_INT(r2[8 * MESH_QUAD_VERTS].x, 1008);  /* the old faces under row 48 */
        CHECK_EQ_INT(r2[9 * MESH_QUAD_VERTS].x, 2000);  /* the new ones */
        CHECK_EQ_INT(r2[12 * MESH_QUAD_VERTS].x, 2003);
        CHECK_EQ_INT(r2[13 * MESH_QUAD_VERTS].x, 1020); /* the old ones from row 80 */
        CHECK_EQ_INT(r2[19 * MESH_QUAD_VERTS].x, 1026);
    }
}

/* mvp of an eye at (8.5, 70, 8.5) looking level north (-z), as the game's. */
static void b_mvp(Mat4 *mvp, float pitch)
{
    Camera cam;
    Mat4 proj, view;

    mat4_persp_tilt(&proj, 60.0f * 3.14159265f / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);
    cam.x = 8.5f;
    cam.y = 70.0f;
    cam.z = 8.5f;
    cam.yaw = 0.0f;
    cam.pitch = pitch;
    camera_view(&view, &cam);
    mat4_mul(mvp, &proj, &view);
}

static void b_run(void)
{
    /* faces in bands 0 .. 5 */
    static const int band[MESH_BANDS + 1] = { 0, 5, 10, 20, 40, 60, 80, 80, 80 };
    static const int low[MESH_BANDS + 1] = { 0, 5, 10, 10, 10, 10, 10, 10, 10 }; /* bands 0, 1 only */
    Mat4 mvp;
    int first = -1, faces = -1;

    b_mvp(&mvp, 0.0f);
    /* chunk (0, -2): z -32 .. -16, 23.5 to 41.5 blocks ahead (with the
     * margin); the view's bottom (30 degrees down) is at y 56.4 to 46 there:
     * bands 0 and 1 (rows 0 .. 31) under it, bands 2 .. 5 in it */
    CHECK_EQ_INT(mesh_bands_run(band, &mvp, 0, -2, &first, &faces), 1);
    CHECK_EQ_INT(first, 10);
    CHECK_EQ_INT(faces, 70);
    CHECK_EQ_INT(mesh_bands_run(low, &mvp, 0, -2, &first, &faces), 0); /* only unseen bands have faces */
    CHECK_EQ_INT(mesh_bands_run(band, &mvp, 0, 2, &first, &faces), 0); /* behind the eye */
    /* looking straight down from the chunk itself: every band up to the
     * eye's (4, rows 64 .. 79), not band 5 over it */
    b_mvp(&mvp, -CAMERA_PITCH_MAX);
    CHECK_EQ_INT(mesh_bands_run(band, &mvp, 0, 0, &first, &faces), 1);
    CHECK_EQ_INT(first, 0);
    CHECK_EQ_INT(faces, 60);
}

void test_mesh_bands(void)
{
    b_join();
    b_run();
}
