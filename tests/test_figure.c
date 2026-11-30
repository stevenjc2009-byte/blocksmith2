#include <math.h>
#include <string.h>

#include "block.h"
#include "camera.h"
#include "figure.h"
#include "held.h"
#include "skin.h"
#include "test.h"

/* Row 7-08: the player figure seen in the third person views, and its
 * skin. Six boxes 1.8 blocks tall, wound outwards; the limbs swing as it
 * walks, the head tips with the look, sneaking leans it, riding sits it,
 * the held block goes in the right hand. */

#define PI 3.14159265f
#define TOL 1e-4
#define PART(p) (s_v + (p) * MESH_BLOCK_VERTS)

static MeshVertex s_v[FIGURE_VERTS];
static MeshVertex s_held[MESH_BLOCK_VERTS], s_out[MESH_BLOCK_VERTS];
static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];

static void still(FigurePose *p)
{
    memset(p, 0, sizeof *p);
    p->t = 0.25f;
}

/* The middle of n vertices. */
static void mid_of(const MeshVertex *v, int n, float m[3])
{
    int i;

    m[0] = m[1] = m[2] = 0.0f;
    for (i = 0; i < n; i++) {
        m[0] += v[i].x / n;
        m[1] += v[i].y / n;
        m[2] += v[i].z / n;
    }
}

/* Triangles of the figure that face into their own box (0 when right). */
static int inward(void)
{
    int part, i, bad = 0;

    for (part = 0; part < FIGURE_PARTS; part++) {
        const MeshVertex *v = PART(part);
        float m[3];

        mid_of(v, MESH_BLOCK_VERTS, m);
        for (i = 0; i < MESH_BLOCK_VERTS; i += 3) {
            const MeshVertex *p = &v[i], *q = &v[i + 1], *r = &v[i + 2];
            float e1[3] = { q->x - p->x, q->y - p->y, q->z - p->z };
            float e2[3] = { r->x - p->x, r->y - p->y, r->z - p->z };
            float n[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                           e1[0] * e2[1] - e1[1] * e2[0] };
            float c[3] = { (p->x + q->x + r->x) / 3.0f - m[0], (p->y + q->y + r->y) / 3.0f - m[1],
                           (p->z + q->z + r->z) / 3.0f - m[2] };

            bad += !(n[0] * c[0] + n[1] * c[1] + n[2] * c[2] > 1e-6f);
        }
    }
    return bad;
}

static void test_shape(void)
{
    FigurePose p;
    float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
    int i, k, light = 0;

    still(&p);
    CHECK_EQ_INT(FIGURE_VERTS, 6 * 36);
    CHECK_EQ_INT(figure_build(s_v, &p), FIGURE_VERTS);
    for (i = 0; i < FIGURE_VERTS; i++) {
        float at[3] = { s_v[i].x, s_v[i].y, s_v[i].z };

        for (k = 0; k < 3; k++) {
            lo[k] = at[k] < lo[k] ? at[k] : lo[k];
            hi[k] = at[k] > hi[k] ? at[k] : hi[k];
        }
        light += s_v[i].t == 0.25f;
    }
    CHECK_EQ_INT(light, FIGURE_VERTS);
    CHECK_NEAR(lo[1], 0.0, TOL); /* the feet on the ground */
    CHECK_NEAR(hi[1], 1.8, TOL); /* as tall as the body (player.h) */
    CHECK_NEAR(hi[0] - lo[0], 0.9, TOL); /* arm to arm: 16 pixels */
    CHECK_NEAR(hi[2] - lo[2], 0.45, TOL); /* the head's depth: 8 pixels */
    CHECK_NEAR(lo[0] + hi[0], 0.0, TOL);
    CHECK_EQ_INT(inward(), 0);
    /* The right arm and leg on the right (+x at yaw 0), the head on top. */
    {
        float ra[3], la[3], rl[3], ll[3], h[3];

        mid_of(PART(SKIN_ARM_R), MESH_BLOCK_VERTS, ra);
        mid_of(PART(SKIN_ARM_L), MESH_BLOCK_VERTS, la);
        mid_of(PART(SKIN_LEG_R), MESH_BLOCK_VERTS, rl);
        mid_of(PART(SKIN_LEG_L), MESH_BLOCK_VERTS, ll);
        mid_of(PART(SKIN_HEAD), MESH_BLOCK_VERTS, h);
        CHECK_NEAR(ra[0], 6.0f * FIGURE_PX, TOL);
        CHECK_NEAR(la[0], -6.0f * FIGURE_PX, TOL);
        CHECK_NEAR(rl[0], 2.0f * FIGURE_PX, TOL);
        CHECK_NEAR(ll[0], -2.0f * FIGURE_PX, TOL);
        CHECK_NEAR(h[1], 28.0f * FIGURE_PX, TOL);
        CHECK_NEAR(rl[2], 0.0, TOL); /* standing still: nothing swung */
    }
}

static void test_pose(void)
{
    FigurePose p;
    float a[3], b[3], c[3], d[3], f[3], g[3], m[3];
    Camera cam;

    /* Swing: the right leg forward (-z) and the left back; the arms the other way. */
    still(&p);
    p.swing = 0.5f;
    figure_build(s_v, &p);
    mid_of(PART(SKIN_LEG_R), MESH_BLOCK_VERTS, a);
    mid_of(PART(SKIN_LEG_L), MESH_BLOCK_VERTS, b);
    mid_of(PART(SKIN_ARM_R), MESH_BLOCK_VERTS, c);
    mid_of(PART(SKIN_ARM_L), MESH_BLOCK_VERTS, d);
    CHECK_NEAR(a[2], -6.0f * FIGURE_PX * sinf(0.5f), TOL);
    CHECK_NEAR(b[2], 6.0f * FIGURE_PX * sinf(0.5f), TOL);
    CHECK_EQ_INT(c[2] > 0.1f && d[2] < -0.1f, 1);
    CHECK_EQ_INT(inward(), 0);
    /* A hit raises the right arm forward on top of the swing. */
    p.hit = 1.0f;
    figure_build(s_v, &p);
    mid_of(PART(SKIN_ARM_R), MESH_BLOCK_VERTS, f);
    CHECK_EQ_INT(f[2] < c[2] - 0.2f, 1);

    /* Pitch: looking up raises the face (the head's -z face, its last 6). */
    still(&p);
    figure_build(s_v, &p);
    mid_of(PART(SKIN_HEAD) + FACE_NEG_Z * MESH_FACE_VERTS, MESH_FACE_VERTS, a);
    CHECK_NEAR(a[2], -4.0f * FIGURE_PX, TOL);
    p.pitch = 0.6f;
    figure_build(s_v, &p);
    mid_of(PART(SKIN_HEAD) + FACE_NEG_Z * MESH_FACE_VERTS, MESH_FACE_VERTS, b);
    CHECK_EQ_INT(b[1] > a[1] + 0.05f, 1);
    mid_of(PART(SKIN_BODY), MESH_BLOCK_VERTS, m); /* the body does not tip */
    CHECK_NEAR(m[2], 0.0, TOL);
    p.pitch = -0.6f;
    figure_build(s_v, &p);
    mid_of(PART(SKIN_HEAD) + FACE_NEG_Z * MESH_FACE_VERTS, MESH_FACE_VERTS, c);
    CHECK_EQ_INT(c[1] < a[1] - 0.05f, 1);

    /* Sitting: the legs out in front, flat; the arms a little forward. */
    still(&p);
    p.sit = true;
    p.swing = 0.7f; /* no walk swing shows while sat */
    figure_build(s_v, &p);
    mid_of(PART(SKIN_LEG_R), MESH_BLOCK_VERTS, a);
    mid_of(PART(SKIN_LEG_L), MESH_BLOCK_VERTS, b);
    CHECK_NEAR(a[1], 12.0f * FIGURE_PX, TOL);
    CHECK_NEAR(a[2], -6.0f * FIGURE_PX, TOL);
    CHECK_NEAR(b[2], a[2], TOL);
    mid_of(PART(SKIN_ARM_R), MESH_BLOCK_VERTS, c);
    mid_of(PART(SKIN_ARM_L), MESH_BLOCK_VERTS, d);
    CHECK_EQ_INT(c[2] < -0.05f, 1);
    CHECK_NEAR(c[2], d[2], TOL);
    CHECK_EQ_INT(inward(), 0);

    /* Sneaking leans the top half forward; the legs stay. */
    still(&p);
    p.lean = true;
    figure_build(s_v, &p);
    mid_of(PART(SKIN_HEAD), MESH_BLOCK_VERTS, a);
    mid_of(PART(SKIN_LEG_R), MESH_BLOCK_VERTS, b);
    CHECK_NEAR(a[2], -16.0f * FIGURE_PX * sinf(FIGURE_LEAN), TOL);
    CHECK_NEAR(b[2], 0.0, TOL);
    CHECK_EQ_INT(inward(), 0);

    /* Facing: the face looks the camera's way at any yaw; it stands at its feet. */
    still(&p);
    p.yaw = 2.2f;
    p.x = 10.0f;
    p.y = 70.0f;
    p.z = -3.0f;
    figure_build(s_v, &p);
    mid_of(PART(SKIN_HEAD), MESH_BLOCK_VERTS, a);
    mid_of(PART(SKIN_HEAD) + FACE_NEG_Z * MESH_FACE_VERTS, MESH_FACE_VERTS, b);
    memset(&cam, 0, sizeof cam);
    cam.yaw = 2.2f;
    camera_forward(&cam, g);
    CHECK_NEAR((b[0] - a[0]) / (4.0f * FIGURE_PX), g[0], TOL);
    CHECK_NEAR((b[2] - a[2]) / (4.0f * FIGURE_PX), g[2], TOL);
    CHECK_NEAR(a[0], 10.0, TOL);
    CHECK_NEAR(a[1], 70.0f + 28.0f * FIGURE_PX, TOL);
    CHECK_NEAR(a[2], -3.0, TOL);
    mid_of(PART(SKIN_ARM_R), MESH_BLOCK_VERTS, c); /* the right hand on its right */
    CHECK_NEAR((c[0] - a[0]) / (6.0f * FIGURE_PX), cosf(2.2f), TOL);
    CHECK_NEAR((c[2] - a[2]) / (6.0f * FIGURE_PX), sinf(2.2f), TOL);
    p.swing = -0.4f;
    p.pitch = 0.3f;
    p.lean = true;
    figure_build(s_v, &p);
    CHECK_EQ_INT(inward(), 0);
}

static void test_figure_walk(void)
{
    FigureWalk w;
    float phase;
    int i;

    figure_walk_init(&w);
    CHECK_NEAR(figure_swing(&w), 0.0, TOL);
    /* Walking at full pace: the swing grows to the full and goes round. */
    for (i = 0; i < 30; i++)
        figure_walk(&w, FIGURE_WALK_FULL / 30.0f, 1.0f / 30.0f, false);
    CHECK_EQ_INT(w.amp > 0.95f && w.amp <= 1.0f, 1);
    CHECK_NEAR(w.phase, fmodf(FIGURE_WALK_FULL * 2.0f * PI / FIGURE_STRIDE, 2.0f * PI), 1e-3);
    CHECK_EQ_INT(fabsf(figure_swing(&w)) <= FIGURE_SWING_MAX, 1);
    CHECK_NEAR(figure_swing(&w), FIGURE_SWING_MAX * w.amp * sinf(w.phase), TOL);
    /* Half pace: half the swing. */
    for (i = 0; i < 60; i++)
        figure_walk(&w, FIGURE_WALK_FULL / 60.0f, 1.0f / 30.0f, false);
    CHECK_NEAR(w.amp, 0.5, 0.01);
    /* Stopped: it dies away, and the phase stays put. */
    phase = w.phase;
    for (i = 0; i < 60; i++)
        figure_walk(&w, 0.0f, 1.0f / 30.0f, false);
    CHECK_EQ_INT(w.amp < 0.01f, 1);
    CHECK_NEAR(w.phase, phase, TOL);
    /* Riding: the vehicle moves, the legs do not. */
    figure_walk_init(&w);
    for (i = 0; i < 30; i++)
        figure_walk(&w, 0.1f, 1.0f / 30.0f, true);
    CHECK_NEAR(w.amp, 0.0, TOL);
    CHECK_NEAR(w.phase, 0.0, TOL);
    /* A jump of many blocks (a respawn) counts as one; nonsense as none. */
    figure_walk(&w, 50.0f, 1.0f / 30.0f, false);
    CHECK_NEAR(w.phase, 2.0f * PI / FIGURE_STRIDE, TOL);
    figure_walk(&w, -3.0f, 1.0f / 30.0f, false);
    figure_walk(&w, NAN, 1.0f / 30.0f, false);
    CHECK_NEAR(w.phase, 2.0f * PI / FIGURE_STRIDE, TOL);
    figure_walk(&w, 0.1f, 0.0f, false); /* no time: no growth, no NaN */
    CHECK_EQ_INT(w.amp >= 0.0f && w.amp <= 1.0f, 1);
}

static void test_held_block(void)
{
    FigurePose p;
    float m[3], m2[3], lo = 1e9f, hi = -1e9f;
    int n, i;

    still(&p);
    n = held_build(BLOCK_STONE, 0.25f, s_held);
    CHECK_EQ_INT(n, MESH_BLOCK_VERTS);
    CHECK_EQ_INT(figure_held(s_out, s_held, n, &p), n);
    mid_of(s_out, n, m);
    CHECK_NEAR(m[0], 6.0f * FIGURE_PX, TOL);
    CHECK_NEAR(m[1], 11.0f * FIGURE_PX, TOL);
    CHECK_NEAR(m[2], -2.5f * FIGURE_PX, TOL);
    for (i = 0; i < n; i++) {
        lo = s_out[i].x < lo ? s_out[i].x : lo;
        hi = s_out[i].x > hi ? s_out[i].x : hi;
    }
    CHECK_NEAR(hi - lo, FIGURE_HELD_PX * FIGURE_PX, TOL);
    CHECK_NEAR(s_out[0].u, s_held[0].u, TOL); /* its own texture and light */
    CHECK_NEAR(s_out[0].t, s_held[0].t, TOL);
    /* It swings with the arm. */
    p.hit = 1.0f;
    figure_held(s_out, s_held, n, &p);
    mid_of(s_out, n, m2);
    CHECK_EQ_INT(m2[2] < m[2] - 0.1f, 1);
    /* An item (no block) shows nothing; too many is cut to a block's worth. */
    CHECK_EQ_INT(figure_held(s_out, s_held, 0, &p), 0);
    CHECK_EQ_INT(figure_held(s_out, s_held, -4, &p), 0);
    CHECK_EQ_INT(figure_held(s_out, s_held, 1000, &p), MESH_BLOCK_VERTS);
}

static void test_skin(void)
{
    static const int size[SKIN_PARTS][3] = { { 8, 8, 8 }, { 8, 12, 4 }, { 4, 12, 4 },
                                             { 4, 12, 4 }, { 4, 12, 4 }, { 4, 12, 4 } };
    SkinLook red = skin_default;
    float uv[4];
    int part, face, r[4], tile, bad = 0, magenta = 0, x, y;

    for (part = 0; part < SKIN_PARTS; part++)
        for (face = 0; face < FACE_COUNT; face++) {
            /* across and up the face, in the box's pixels: x by y, z by y, x by z */
            int w = face <= FACE_NEG_X ? size[part][2] : size[part][0];
            int h = face == FACE_POS_Y || face == FACE_NEG_Y ? size[part][2] : size[part][1];

            tile = skin_face(part, face, r);
            bad += tile < TILE_SKIN_HEAD || tile > TILE_SKIN_LIMBS;
            bad += r[0] < 0 || r[1] < 0 || r[2] > BLOCKTEX_TILE || r[3] > BLOCKTEX_TILE;
            bad += r[2] - r[0] != w;
            bad += r[3] - r[1] != h && !(part == SKIN_HEAD && face == FACE_NEG_Y); /* the chin */
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(skin_face(SKIN_HEAD, FACE_NEG_Z, r), TILE_SKIN_HEAD);
    CHECK_EQ_INT(r[0] == 0 && r[1] == 0 && r[2] == 8 && r[3] == 8, 1);
    CHECK_EQ_INT(skin_face(SKIN_LEG_L, FACE_NEG_Z, r), TILE_SKIN_LIMBS);
    CHECK_EQ_INT(skin_face(-1, 0, r), -1);
    CHECK_EQ_INT(skin_face(SKIN_PARTS, 0, r), -1);
    CHECK_EQ_INT(skin_face(0, FACE_COUNT, r), -1);
    CHECK_EQ_INT(skin_face(0, -1, r), -1);
    /* The two sides read the other way round each, the front towards the face. */
    skin_face_uv(SKIN_HEAD, FACE_POS_X, uv);
    CHECK_EQ_INT(uv[0] < uv[2], 1);
    skin_face_uv(SKIN_HEAD, FACE_NEG_X, uv);
    CHECK_EQ_INT(uv[0] > uv[2], 1);

    /* Painted in code: no magenta, all solid; another look, other colours. */
    for (tile = TILE_SKIN_HEAD; tile <= TILE_SKIN_LIMBS; tile++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = skin_texel(&skin_default, tile, x, y);

                magenta += c == 0xFF00FFFFu || (c & 0xFFu) != 0xFFu;
            }
    CHECK_EQ_INT(magenta, 0);
    CHECK_EQ_INT(skin_texel(&skin_default, TILE_STONE, 0, 0) == 0xFF00FFFFu, 1);
    red.shirt = 0xFF0000u;
    {
        uint32_t c = skin_texel(&red, TILE_SKIN_BODY, 4, 5);

        CHECK_EQ_INT((int)(c >> 24) > 200 && (int)((c >> 16) & 0xFF) < 40, 1);
        CHECK_EQ_INT(skin_texel(&skin_default, TILE_SKIN_BODY, 4, 5) != c, 1);
        CHECK_EQ_INT(skin_texel(&red, TILE_SKIN_HEAD, 3, 4) ==
                         skin_texel(&skin_default, TILE_SKIN_HEAD, 3, 4), 1); /* the nose stays */
    }
    /* skin_paint() puts a look's tiles in the atlas and nothing else. */
    memset(s_atlas, 0, sizeof s_atlas);
    skin_paint(s_atlas, &red);
    bad = 0;
    for (tile = TILE_SKIN_HEAD; tile <= TILE_SKIN_LIMBS; tile++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                int ax = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x;
                int ay = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y;

                bad += s_atlas[ay * BLOCKTEX_SIZE + ax] != skin_texel(&red, tile, x, y);
            }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(s_atlas[0] == 0 && s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE - 1] == 0, 1);
}

void test_figure(void)
{
    test_shape();
    test_pose();
    test_figure_walk();
    test_held_block();
    test_skin();
}
