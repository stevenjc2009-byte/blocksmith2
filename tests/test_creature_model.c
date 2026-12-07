#include <math.h>
#include <stdio.h>
#include <string.h>

#include "creature_model.h"
#include "dye.h"
#include "item.h"
#include "pica_sim.h"
#include "test.h"
#include "vill.h"

/* OPT-5: every look an animal can have, drawn from its model
 * (creature_model.c, shade_turned()), against its boxes built anew
 * (creature_mesh()), both through the vertex shader as the GPU runs it. */

#define CHECK(c) CHECK_EQ_INT((c) ? 1 : 0, 1)

static PicaProg s_sh;
static PackedVertex s_models[CREATURE_MODEL_VERTS];
static MeshVertex s_v[CREATURES_VERTS_MAX];
static CreatureDraw s_draws[CREATURE_DRAWS_MAX];
static Creatures s_cs;
static const int k_corner[MESH_QUAD_VERTS] = { 0, 1, 2, 5 }; /* of a face's 0 1 2 0 2 3 */
/* The most apart: pixels, depth, texels, colour and fog in 255ths, blocks. */
static double s_pix, s_depth, s_tex, s_col, s_fog, s_place;
static long s_run, s_seen;

static void most(double *m, double v)
{
    if (!(v <= *m)) /* a nan counts */
        *m = v;
}

static double clamp01(double v)
{
    return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
}

static void send(const ShadeUni *u)
{
    bool ok = true;
    int r;

    for (r = 0; r < 4; r++)
        ok = ok && pica_set(&s_sh, "mvp", r, u->mvp.m[r]);
    ok = ok && pica_set(&s_sh, "posoff", 0, u->posoff) && pica_set(&s_sh, "packk", 0, u->packk) &&
         pica_set(&s_sh, "lightk", 0, u->lightk) && pica_set(&s_sh, "lightd", 0, u->lightd) &&
         pica_set(&s_sh, "cavek", 0, u->cavek) && pica_set(&s_sh, "warmk", 0, u->warmk) &&
         pica_set(&s_sh, "fogk", 0, u->fogk) && pica_set(&s_sh, "heldoff", 0, u->heldoff) &&
         pica_set(&s_sh, "heldk", 0, u->heldk);
    CHECK(ok);
}

typedef struct {
    float eye[3], yaw, pitch;
    Shade sh;
    Mat4 mvp;
} Scene;

static void scene(Scene *s, float x, float y, float z, float yaw, bool under, const float light[3])
{
    Mat4 a;

    s->eye[0] = x;
    s->eye[1] = y;
    s->eye[2] = z;
    mat4_persp_tilt(&s->mvp, 1.2217f, 400.0f / 240.0f, 0.1f, 200.0f);
    mat4_rotate_x(&a, 0.2f);
    mat4_mul(&s->mvp, &s->mvp, &a);
    mat4_rotate_y(&a, -yaw);
    mat4_mul(&s->mvp, &s->mvp, &a);
    mat4_translate(&a, -x, -y, -z);
    mat4_mul(&s->mvp, &s->mvp, &a);
    memset(&s->sh, 0, sizeof s->sh); /* LIGHT-2, LIGHT-7: no flicker, no depth */
    shade_light(&s->sh, light[0], light[1], light[2]);
    shade_fog(&s->sh, x, under ? y : 0.0f, z, under ? 0.0f : 3.0f, under ? 14.0f : 30.0f, under);
}

/* One corner: b as built anew, p as the model has it, drawn by d. */
static void corner(const Scene *s, const MeshVertex *b, const PackedVertex *p, const CreatureDraw *d,
                   const ShadeUni *loose, const ShadeUni *model)
{
    float in[4][4] = { { b->x, b->y, b->z, 1 }, { b->u, b->v, 0, 1 }, { b->r, b->g, b->b, 1 }, { b->t, 0, 0, 1 } };
    float ip[4][4] = { { p->x, p->y, p->z, 1 }, { p->u, p->v, 0, 1 }, { p->r, p->g, p->b, 1 }, { p->t, 0, 0, 1 } };
    double o[3][4], m[3][4];
    double x = p->x / (double)CREATURE_MODEL_POS, z = p->z / (double)CREATURE_MODEL_POS;
    int k;

    (void)s;
    most(&s_place, fabs(d->at.at[0] + x * d->at.cs - z * d->at.sn - b->x));
    most(&s_place, fabs(d->at.at[1] + p->y / (double)CREATURE_MODEL_POS - b->y));
    most(&s_place, fabs(d->at.at[2] + x * d->at.sn + z * d->at.cs - b->z));
    send(loose);
    pica_run(&s_sh, false, in, o);
    send(model);
    pica_run(&s_sh, false, ip, m);
    s_run++;
    for (k = 0; k < 2; k++)
        most(&s_tex, fabs(o[1][k] - m[1][k]) * 1024.0);
    for (k = 0; k < 3; k++)
        most(&s_col, fabs(clamp01(o[2][k]) - clamp01(m[2][k])) * 255.0);
    most(&s_fog, fabs(clamp01(o[2][3]) - clamp01(m[2][3])) * 255.0);
    if (o[0][3] < 0.5 || fabs(o[0][0]) > o[0][3] || fabs(o[0][1]) > o[0][3])
        return; /* not on the screen */
    s_seen++;
    for (k = 0; k < 2; k++)
        most(&s_pix, fabs(o[0][k] / o[0][3] - m[0][k] / m[0][3]) * (k ? 200.0 : 120.0));
    most(&s_depth, fabs(o[0][2] / o[0][3] - m[0][2] / m[0][3]));
}

/* An animal built anew and from its models: the same faces in the same
 * order, each corner looked at (step: one corner in this many run). */
static void look(const Scene *s, const Creature *c, int step)
{
    CreatureDraw d[CREATURE_PIECES_MAX];
    ShadeMesh plain;
    ShadeUni loose, model;
    int n = creature_mesh(s_v, c) / MESH_FACE_VERTS, draws = creature_draws(c, d), k, f, q, at = 0;

    shade_mesh_plain(&plain);
    shade_uniforms(&s->sh, &plain, &s->mvp, &loose);
    for (k = 0; k < draws; k++) {
        CHECK(d[k].first >= 0 && (d[k].first + d[k].faces) * MESH_QUAD_VERTS <= CREATURE_MODEL_VERTS);
        CHECK(d[k].at.step == 1.0f / CREATURE_MODEL_POS);
        CHECK(d[k].at.t == (c->t < 0.0f ? 0.0f : c->t));
        memset(&model, 0x7F, sizeof model);
        shade_turned(&s->sh, &d[k].at, &s->mvp, &model);
        for (f = 0; f < d[k].faces; f++, at++)
            for (q = 0; q < MESH_QUAD_VERTS; q++)
                if ((at * MESH_QUAD_VERTS + q) % step == 0)
                    corner(s, &s_v[at * MESH_FACE_VERTS + k_corner[q]],
                           &s_models[(d[k].first + f) * MESH_QUAD_VERTS + q], &d[k], &loose, &model);
    }
    CHECK_EQ_INT(at, n);
}

static Creature animal(int kind, const Scene *s, float ahead, float yaw)
{
    Creature c;

    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = kind;
    c.x = s->eye[0] - sinf(0.6f) * ahead + 0.37f;
    c.y = s->eye[1] - 1.62f;
    c.z = s->eye[2] - cosf(0.6f) * ahead - 0.21f;
    c.yaw = yaw;
    c.t = 0.5f;
    return c;
}

/* The variations: kind, hurt, torch and sky light (and none worked out),
 * which way it faces, how far off it is. */
static void test_looks(void)
{
    static const float t[6] = { -1.0f, 0.0f, 0.5f, 1.0f, 30.0f + 0.8f, 128.0f };
    static const float lights[3][3] = { { 1.0f, 1.0f, 1.0f }, { 0.22f, 0.26f, 0.4f }, { 0.4f, 0.7f, 0.9f } };
    static const float eyes[3][3] = { { 3.3f, 33.62f, -80.7f }, { -190.4f, 12.62f, 211.5f }, { 0.4f, 60.62f, 0.2f } };
    Scene s;
    Creature c;
    int kind, k, e;

    s_pix = s_depth = s_tex = s_col = s_fog = s_place = 0.0;
    s_run = s_seen = 0;
    for (e = 0; e < 3; e++)
        for (kind = 0; kind < CREATURE_BRUTE; kind++) /* PLAY-10: the brute is drawn bigger (test_boss.c) */
            for (k = 0; k < 24; k++) {
                scene(&s, eyes[e][0], eyes[e][1], eyes[e][2], 0.6f, k % 5 == 4, lights[(k + e) % 3]);
                c = animal(kind, &s, k % 3 ? (k % 3) * 2.7f : 24.0f, (float)k * 0.77f - 7.0f);
                c.t = t[k % 6];
                c.hurt = k % 4 == 1 ? 0.2f : 0.0f;
                look(&s, &c, 5);
            }
    for (kind = CREATURE_WOLF; kind <= CREATURE_CAT; kind++) /* tamed or sitting wild, each collar */
        for (k = 0; k < 64; k++) {
            scene(&s, 3.3f, 33.62f, -80.7f, 0.6f, false, lights[k % 3]);
            c = animal(kind, &s, 3.0f, (float)k * 0.4f);
            c.pet = (k & 16 ? CREATURE_PET_TAMED : 0) | (k & 32 ? CREATURE_PET_SITTING : 0);
            c.collar = (unsigned char)(k & 15);
            c.hurt = k % 3 ? 0.0f : 0.1f;
            look(&s, &c, 1);
        }
    for (k = 0; k < 2 * (VILL_JOBS + 2); k++) { /* each job, none, and one not known */
        scene(&s, 3.3f, 33.62f, -80.7f, 0.6f, false, lights[k % 3]);
        c = animal(CREATURE_VILLAGER, &s, 3.0f, (float)k * 0.9f);
        c.collar = (unsigned char)(k / 2 < VILL_JOBS ? k / 2 : VILL_JOBLESS + k / 2 - VILL_JOBS);
        c.hurt = k % 2 ? 0.1f : 0.0f;
        look(&s, &c, 1);
    }
    printf("  creature models: %ld corners (%ld on the screen), the most apart: %.4f of a pixel, depth "
           "%.7f, %.5f of a block, texture %.4f of a texel, colour %.4f and fog %.4f of 255ths\n",
           s_run, s_seen, s_pix, s_depth, s_place, s_tex, s_col, s_fog);
    CHECK(s_run > 50000 && s_seen > 50000);
    CHECK(s_place < 0.0001);
    CHECK(s_pix < 0.25);
    CHECK(s_depth < 0.0001);
    CHECK(s_tex < 0.05);
    CHECK(s_col < 0.6); /* the shade in 255ths, half a step off at the most */
    CHECK(s_fog < 0.5);
}

static void piece(const CreaturePiece *p, int model, float r, float g, float b)
{
    CHECK_EQ_INT(p->model, model);
    CHECK_NEAR(p->tint[0], r, 0.0001);
    CHECK_NEAR(p->tint[1], g, 0.0001);
    CHECK_NEAR(p->tint[2], b, 0.0001);
}

/* Which models each look is made of: creature_mesh() above is built from
 * the same list, so the list itself is written out here. */
static void test_pieces(void)
{
    static const int k_body[2][2] = { { CREATURE_MODEL_WOLF, CREATURE_MODEL_WOLF_SIT },
                                      { CREATURE_MODEL_CAT, CREATURE_MODEL_CAT_SIT } };
    static const int k_neck[2][2] = { { CREATURE_MODEL_COLLAR, CREATURE_MODEL_COLLAR + 1 },
                                      { CREATURE_MODEL_COLLAR + 2, CREATURE_MODEL_COLLAR + 3 } };
    CreaturePiece p[CREATURE_PIECES_MAX];
    Creature c;
    float t[3];
    int cat, k;

    memset(&c, 0, sizeof c);
    c.live = true;
    for (c.kind = 0; c.kind <= CREATURE_SQUID; c.kind++) {
        CHECK_EQ_INT(creature_pieces(&c, p), 1);
        if (c.kind == CREATURE_SQUID)
            piece(p, c.kind, 0.30f, 0.40f, 0.50f);
        else
            piece(p, c.kind, 1.0f, 1.0f, 1.0f);
    }
    for (cat = 0; cat < 2; cat++)
        for (k = 0; k < 64; k++) { /* each collar, tamed, sitting */
            bool tamed = k & 16, sits = k & 32;

            c.kind = cat ? CREATURE_CAT : CREATURE_WOLF;
            c.pet = (tamed ? CREATURE_PET_TAMED : 0) | (sits ? CREATURE_PET_SITTING : 0);
            c.collar = (unsigned char)(k & 15);
            CHECK_EQ_INT(creature_pieces(&c, p), tamed ? 2 : 1);
            piece(&p[0], k_body[cat][tamed && sits], 1.0f, 1.0f, 1.0f);
            if (!tamed)
                continue;
            dye_tint(ITEM_DYE_WHITE + (k & 15), t);
            piece(&p[1], k_neck[cat][sits], t[0], t[1], t[2]);
        }
    c.kind = CREATURE_VILLAGER;
    for (k = 0; k < VILL_JOBS + 2; k++) {
        c.collar = (unsigned char)k;
        vill_job_tint(k, t);
        CHECK_EQ_INT(creature_pieces(&c, p), 3);
        piece(&p[0], CREATURE_MODEL_ROBE, t[0], t[1], t[2]);
        piece(&p[1], CREATURE_MODEL_DARK, t[0] * 0.6f, t[1] * 0.6f, t[2] * 0.6f);
        piece(&p[2], CREATURE_MODEL_BARE, 1.0f, 1.0f, 1.0f);
    }
}

/* The models: every kind's boxes once, each corner a whole hundredth. */
static void test_models(void)
{
    int model, n, k, j, sum = 0, off = 0;

    for (model = 0; model < CREATURE_MODELS; model++) {
        const MeshPart *p = creature_model_parts(model, &n);

        sum += n;
        for (k = 0; k < n; k++)
            for (j = 0; j < 3; j++) {
                off += fabsf(p[k].lo[j] * 100.0f - rintf(p[k].lo[j] * 100.0f)) > 0.001f;
                off += fabsf(p[k].hi[j] * 100.0f - rintf(p[k].hi[j] * 100.0f)) > 0.001f;
            }
    }
    CHECK_EQ_INT(sum, CREATURE_MODEL_BOXES);
    CHECK_EQ_INT(off, 0);
    for (k = 0; k < CREATURE_MODEL_VERTS; k++)
        off += s_models[k].t != 1;
    CHECK_EQ_INT(off, 0);
}

/* A villager's robe, then its dark parts, then its bare ones, no longer
 * box by box: the same picture, as no two of its boxes have faces that
 * cover each other the same way round on the same plane. */
static void test_vill_order(void)
{
    const MeshPart *b[9];
    int k, j, n, a, side, bad = 0;

    for (k = 0; k < 9; k++)
        b[k] = creature_model_parts(CREATURE_MODEL_ROBE + k / 3, &n) + k % 3;
    for (k = 0; k < 9; k++)
        for (j = 0; j < k; j++)
            for (a = 0; a < 3; a++)
                for (side = 0; side < 2; side++) {
                    int u = (a + 1) % 3, v = (a + 2) % 3;
                    bool plane = side ? b[k]->hi[a] == b[j]->hi[a] : b[k]->lo[a] == b[j]->lo[a];

                    if (k / 3 == j / 3)
                        continue;
                    bad += plane && b[k]->lo[u] < b[j]->hi[u] && b[j]->lo[u] < b[k]->hi[u] &&
                           b[k]->lo[v] < b[j]->hi[v] && b[j]->lo[v] < b[k]->hi[v];
                }
    CHECK_EQ_INT(bad, 0);
}

/* Which are drawn, nearest first, and what each has. */
static void test_list(void)
{
    static const float light[3] = { 1.0f, 1.0f, 1.0f };
    Camera cam;
    Scene s;
    int k, n, verts, faces = 0, order = 0;

    scene(&s, 0.0f, 12.5f, 0.0f, 0.0f, false, light);
    memset(&cam, 0, sizeof cam);
    cam.y = 12.5f;
    creatures_init(&s_cs);
    for (k = 0; k < 30; k++) { /* villagers: three draws each */
        s_cs.c[k] = animal(CREATURE_VILLAGER, &s, 0.0f, 0.0f);
        s_cs.c[k].z = -3.0f - (float)(29 - k);
    }
    n = creatures_draw_list(&s_cs, &cam, s_draws);
    verts = creatures_build(&s_cs, &cam, s_v);
    CHECK_EQ_INT(n, CREATURE_DRAWN_MAX * 3);
    for (k = 0; k < n; k++) {
        faces += s_draws[k].faces;
        order += s_draws[k].at.at[2] != -3.0f - (float)(k / 3);
    }
    CHECK_EQ_INT(order, 0);
    CHECK_EQ_INT(faces * MESH_FACE_VERTS, verts);

    creatures_init(&s_cs); /* behind, out of range, gone, no look */
    s_cs.c[0] = animal(CREATURE_PIG, &s, 0.0f, 0.0f);
    s_cs.c[0].z = 5.0f;
    s_cs.c[1] = s_cs.c[0];
    s_cs.c[1].z = -CREATURE_DRAW_RANGE - 5.0f;
    s_cs.c[2] = s_cs.c[0];
    s_cs.c[2].z = -5.0f;
    s_cs.c[2].live = false;
    s_cs.c[3] = s_cs.c[0];
    s_cs.c[3].z = -5.0f;
    s_cs.c[3].kind = CREATURE_KINDS;
    CHECK_EQ_INT(creatures_draw_list(&s_cs, &cam, s_draws), 0);
    s_cs.c[2].live = true;
    CHECK_EQ_INT(creatures_draw_list(&s_cs, &cam, s_draws), 1);
    CHECK_EQ_INT(s_draws[0].faces, CREATURE_PIG_PARTS * FACE_COUNT);
}

void test_creature_model(void)
{
    CHECK(pica_load(&s_sh, "source/vshader.v.pica"));
    memset(s_models, 0x55, sizeof s_models);
    creature_models_build(s_models);
    test_models();
    test_pieces();
    test_looks();
    test_vill_order();
    test_list();
}
