#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "dropped.h"
#include "gpu_shade.h"
#include "item.h"
#include "mesh_pack.h"
#include "particles.h"
#include "test.h"

/* OPT-12 (12-02): the drops and the bits, packed at the eye's
 * two spots, against their unpacked meshes: every one drawn once, in
 * order, in its place, lit, coloured and shown alike. */

static MeshVertex s_v[DROPPED_VERTS_MAX];
static PackedVertex s_p[DROPPED_FACES_MAX * MESH_QUAD_VERTS];
static float s_off_near, s_off_far, s_off_uv, s_off_rgb, s_off_t;

static void most(float *m, float d)
{
    if (fabsf(d) > *m)
        *m = fabsf(d);
}

/* Packed vertex p of spot s, back as it is drawn, against a. */
static void same(const MeshVertex *a, const PackedVertex *p, const PackSpot *s)
{
    float *off = s->per == PACK_NEAR ? &s_off_near : &s_off_far;
    MeshVertex b;

    mesh_unpack(p, 0.0f, 0.0f, &b);
    most(off, a->x - (s->at[0] + (float)p->x / s->per));
    most(off, a->y - (s->at[1] + (float)p->y / s->per));
    most(off, a->z - (s->at[2] + (float)p->z / s->per));
    most(&s_off_uv, a->u - b.u);
    most(&s_off_uv, a->v - b.v);
    most(&s_off_rgb, a->r - b.r);
    most(&s_off_rgb, a->g - b.g);
    most(&s_off_rgb, a->b - b.b);
    most(&s_off_t, a->t - b.t);
}

/* A camera at (x, y, z) looking down and to the side. */
static Camera camera(float x, float y, float z)
{
    Camera c;

    memset(&c, 0, sizeof c);
    c.x = x;
    c.y = y;
    c.z = z;
    c.yaw = 0.43f;
    c.pitch = -0.2f;
    return c;
}

/* Every drop of d alike both ways; how many faces went in each spot. */
static void drops(const Dropped *d, const Camera *cam, int got[PACK_SPOTS])
{
    int i, k, n, total = 0;

    for (i = 0; i < PACK_SPOTS; i++) {
        PackSpot s;
        int f = 0;

        pack_spot(&s, cam->x, cam->y, cam->z, i);
        got[i] = dropped_pack(d, cam, &s, s_p);
        total += got[i];
        for (k = 0; k < DROPPED_MAX; k++) {
            Dropped one = *d;

            if (!d->d[k].live || !pack_spot_takes(&s, d->d[k].x, d->d[k].y, d->d[k].z))
                continue;
            for (n = 0; n < DROPPED_MAX; n++)
                one.d[n].live = n == k;
            n = dropped_build(&one, cam, s_v) / MESH_FACE_VERTS * MESH_QUAD_VERTS;
            for (; n > 0; n--) {
                int c = n - 1;

                same(&s_v[c / MESH_QUAD_VERTS * MESH_FACE_VERTS + k_mesh_pack_corner[c % MESH_QUAD_VERTS]],
                     &s_p[f * MESH_QUAD_VERTS + c], &s);
            }
            f += dropped_build(&one, cam, s_v) / MESH_FACE_VERTS;
        }
        CHECK_EQ_INT(f, got[i]);
    }
    CHECK_EQ_INT(total, dropped_build(d, cam, s_v) / MESH_FACE_VERTS);
}

/* Every block and item there is, near and far, along -x too. */
static void all_drops(void)
{
    Camera cam = camera(-71.3f, 61.6f, 204.8f);
    int id, n = 0, got[PACK_SPOTS], near_faces = 0, far_faces = 0, kinds = 0;
    static Dropped d;

    dropped_init(&d);
    for (id = 1; id < ITEM_END; id++) {
        DroppedItem *p = &d.d[n % DROPPED_MAX];

        if (!item_is(id) && (id >= BLOCK_COUNT || id == BLOCK_AIR))
            continue;
        memset(p, 0, sizeof *p);
        p->live = true;
        p->id = id;
        p->count = 1;
        p->x = cam.x + (float)(n % 13) * 9.0f - 54.0f;
        p->y = cam.y - 1.3f + (float)(n % 3);
        p->z = cam.z + (float)(n % 7) * 15.0f - 45.0f + 0.37f;
        p->age = (float)n * 0.31f;
        p->t = n % 4 == 0 ? -1.0f : (float)(n % 4) * 0.23f + (n % 5 ? 2.0f * (float)(n % 12) : 0.0f);
        kinds++;
        if (++n % DROPPED_MAX == 0) {
            drops(&d, &cam, got);
            near_faces += got[0];
            far_faces += got[1];
        }
    }
    drops(&d, &cam, got);
    CHECK_EQ_INT(kinds > 250, 1);
    CHECK_EQ_INT(near_faces > 300 && far_faces > 300, 1);
    /* Out of every spot's reach, or gone: left out, the rest still there. */
    dropped_init(&d);
    d.d[4].id = BLOCK_STONE; /* not live */
    d.d[4].x = cam.x + 50.0f;
    d.d[3].live = d.d[5].live = true;
    d.d[3].id = d.d[5].id = BLOCK_STONE;
    d.d[3].x = cam.x + 900.0f;
    d.d[5].x = cam.x + 60.0f;
    for (n = 3; n < 6; n++) {
        d.d[n].y = cam.y;
        d.d[n].z = cam.z;
    }
    {
        PackSpot s;

        pack_spot(&s, cam.x, cam.y, cam.z, 1);
        CHECK_EQ_INT(dropped_pack(&d, &cam, &s, s_p), FACE_COUNT);
        dropped_build(&d, &cam, s_v);
        same(s_v + MESH_BLOCK_VERTS, s_p, &s);
    }
}

static void bits(void)
{
    static Particles ps;
    Camera cam = camera(-71.3f, 61.6f, 204.8f);
    int i, k, n, total = 0;

    particles_init(&ps);
    particles_burst(&ps, -73, 60, 203, BLOCK_GRASS, 0.25f);
    particles_burst(&ps, -70, 59, 199, BLOCK_TORCH, 1.0f);
    particles_splash(&ps, -130.2f, 62.0f, 190.0f, 8.0f);
    particles_ink(&ps, -71.0f, 62.0f, 203.0f, 2.5f);
    particles_pet(&ps, -40.0f, 62.0f, 204.0f, true, 0.1f);
    ps.p[5].life = 0.0f;
    for (i = 0; i < PACK_SPOTS; i++) {
        PackSpot s;
        int f = 0;

        pack_spot(&s, cam.x, cam.y, cam.z, i);
        n = particles_pack(&ps, &cam, &s, s_p);
        total += n;
        CHECK_EQ_INT(n > 0, 1);
        particles_build(&ps, &cam, s_v);
        for (k = n = 0; k < PARTICLES_MAX; k++) {
            int c;

            if (ps.p[k].life <= 0.0f)
                continue;
            if (pack_spot_takes(&s, ps.p[k].x, ps.p[k].y, ps.p[k].z)) {
                for (c = 0; c < MESH_QUAD_VERTS; c++)
                    same(&s_v[n + k_mesh_pack_corner[c]], &s_p[f * MESH_QUAD_VERTS + c], &s);
                f++;
            }
            n += MESH_FACE_VERTS;
        }
        CHECK_EQ_INT(n / MESH_FACE_VERTS, particles_live(&ps));
    }
    CHECK_EQ_INT(total, particles_live(&ps));
    ps.p[6].x = 5000.0f; /* out of every spot's reach: the rest still there */
    for (i = n = 0; i < PACK_SPOTS; i++) {
        PackSpot s;

        pack_spot(&s, cam.x, cam.y, cam.z, i);
        n += particles_pack(&ps, &cam, &s, s_p);
    }
    CHECK_EQ_INT(n, total - 1);
}

/* A spot as the shader places it (gpu_draw_spot()): corner + steps, whole
 * numbers the GPU's 17 bits hold, from the eye's place of the fog. */
static void placed(void)
{
    static const float k_eye[3][3] = { { 0.3f, 60.2f, -7.9f }, { -71.3f, 61.6f, 204.8f }, { 900.1f, 100.0f, -900.4f } };
    int e, i, k, n;

    for (e = 0; e < 3; e++)
        for (i = 0; i < PACK_SPOTS; i++) {
            static const int16_t k_at[4][3] = { { 0, 0, 0 }, { 28671, -28671, 511 }, { -28671, 28671, 3 }, { -1, 77, 10000 } };
            Mat4 view;
            Shade sh = { .dip = 0.0f }; /* zeroed */
            ShadeMesh m;
            ShadeUni u;
            PackSpot s;

            memset(&view, 0, sizeof view);
            for (k = 0; k < 4; k++)
                view.m[k][k] = 1.0f; /* so the picture's numbers are the place's own */
            for (k = 0; k < 3; k++)
                view.m[k][3] = -floorf(k_eye[e][k]);
            memset(&sh, 0, sizeof sh);
            shade_light(&sh, 1.0f, 1.0f, 1.0f);
            shade_fog(&sh, k_eye[e][0], k_eye[e][1], k_eye[e][2], 20.0f, 40.0f, true);
            pack_spot(&s, k_eye[e][0], k_eye[e][1], k_eye[e][2], i);
            shade_mesh_packed(&m, s.at[0], s.at[1], s.at[2], 1.0f / s.per);
            shade_uniforms(&sh, &m, &view, &u);
            for (n = 0; n < 4; n++)
                for (k = 0; k < 3; k++) {
                    float from = u.posoff[k] + (float)k_at[n][k];
                    float at = from * u.mvp.m[k][k] + u.mvp.m[k][3];

                    CHECK_EQ_INT(from == floorf(from) && fabsf(from) < 131072.0f, 1);
                    CHECK_NEAR(at, (float)k_at[n][k] / s.per, 1e-4);
                }
        }
}

/* Each thing in just one spot, and the near one's steps fine. */
static void spots(void)
{
    PackSpot a, b;
    int k, both = 0, none = 0;

    pack_spot(&a, -0.5f, 70.9f, 12.2f, 0);
    pack_spot(&b, -0.5f, 70.9f, 12.2f, 1);
    CHECK_EQ_INT(a.at[0] == -1.0f && a.at[1] == 70.0f && a.at[2] == 12.0f, 1);
    CHECK_EQ_INT(a.per == 1024.0f && b.per == 128.0f, 1);
    for (k = -400; k < 400; k++) {
        float q = (float)k * 0.25f;

        both += pack_spot_takes(&a, q, 70.0f, 12.0f) && pack_spot_takes(&b, q, 70.0f, 12.0f);
        none += !pack_spot_takes(&a, q, 70.0f, 12.0f) && !pack_spot_takes(&b, q, 70.0f, 12.0f);
        both += pack_spot_takes(&a, 0.0f, 70.0f, q) && pack_spot_takes(&b, 0.0f, 70.0f, q);
        none += !pack_spot_takes(&a, 0.0f, q, 12.0f) && !pack_spot_takes(&b, 0.0f, q, 12.0f);
    }
    CHECK_EQ_INT(both, 0);
    CHECK_EQ_INT(none, 0);
    /* Each way off counts: 30 blocks is the far one's, 300 neither's. */
    for (k = 0; k < 3; k++) {
        float q[3] = { -1.0f, 70.0f, 12.0f };

        CHECK_EQ_INT(pack_spot_takes(&a, q[0], q[1], q[2]) && !pack_spot_takes(&b, q[0], q[1], q[2]), 1);
        q[k] += 30.0f;
        CHECK_EQ_INT(!pack_spot_takes(&a, q[0], q[1], q[2]) && pack_spot_takes(&b, q[0], q[1], q[2]), 1);
        q[k] += 270.0f;
        CHECK_EQ_INT(pack_spot_takes(&a, q[0], q[1], q[2]) || pack_spot_takes(&b, q[0], q[1], q[2]), 0);
    }
}

void test_pack_spot(void)
{
    s_off_near = s_off_far = s_off_uv = s_off_rgb = s_off_t = 0.0f;
    spots();
    all_drops();
    bits();
    placed();
    CHECK_EQ_INT(s_off_near <= 0.5f / 1024.0f + 2e-5f, 1); /* 200 out a float holds 2e-5 */
    CHECK_EQ_INT(s_off_far <= 0.5f / 128.0f + 2e-5f, 1);
    CHECK_EQ_INT(s_off_uv <= 1.0f / 32768.0f + 1e-7f, 1);
    CHECK_EQ_INT(s_off_rgb <= 0.5f / 255.0f + 1e-6f, 1);
    CHECK_EQ_INT(s_off_t <= 1.0f / 256.0f + 1e-5f, 1);
    CHECK_EQ_INT((int)(DROPPED_FACES_MAX * MESH_QUAD_VERTS * sizeof(PackedVertex)), DROPPED_MAX * 18 * 64);
    printf("     (pack spot: near off %.5f, far %.5f, uv %.7f rgb %.5f t %.5f)\n", s_off_near, s_off_far,
           s_off_uv, s_off_rgb, s_off_t);
}
