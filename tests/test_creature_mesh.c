#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "creature_mesh.h"
#include "test.h"

/* Row 6-01: what a pig looks like (creature_mesh.c, blocktex_animals.c):
 * its boxes, which way they face, its face in front of it as it turns, its
 * torch light, its tiles, and which animals are drawn. */

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static MeshVertex s_v[CREATURES_VERTS_MAX];
static Creatures s_cs;

#include "test_creature_mesh.h"

static void test_pig_mesh(void)
{
    static MeshVertex turned[CREATURE_VERTS_MAX];
    Creature c = pig(10.5f, 11.0f, 20.5f, 0.0f, 0.5f), d;
    int n = creature_mesh(s_v, &c), i, b, bad = 0, shade = 0, out = 0;
    float lo_y = 100.0f, hi_y = -100.0f, m[3];

    CHECK_EQ_INT(n, CREATURE_PIG_PARTS * MESH_BLOCK_VERTS);
    for (i = 0; i < n; i++) {
        const MeshVertex *v = &s_v[i];

        lo_y = v->y < lo_y ? v->y : lo_y;
        hi_y = v->y > hi_y ? v->y : hi_y;
        out += fabsf(v->x - c.x) > 0.8f || fabsf(v->z - c.z) > creature_half(CREATURE_PIG);
        bad += fabsf(v->t - 0.5f) > 1e-6f;
        bad += v->r != v->g || v->g != v->b;
        shade += v->r != 0.5f && v->r != 0.6f && v->r != 0.8f && v->r != 1.0f;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(shade, 0);
    CHECK_EQ_INT(out, 0); /* no wider than its body, no longer than 0.8 either way */
    CHECK_NEAR(lo_y, 11.0f, 1e-5); /* its feet on the ground */
    CHECK_EQ_INT(hi_y > 11.6f && hi_y <= 11.0f + creature_height(CREATURE_PIG) + 1e-5f, 1);

    /* Every box's triangles turn outwards. */
    for (b = 0; b < n / MESH_BLOCK_VERTS; b++) {
        const MeshVertex *v = &s_v[b * MESH_BLOCK_VERTS];
        float mid[3] = { 0.0f, 0.0f, 0.0f };

        for (i = 0; i < MESH_BLOCK_VERTS; i++) {
            mid[0] += v[i].x / MESH_BLOCK_VERTS;
            mid[1] += v[i].y / MESH_BLOCK_VERTS;
            mid[2] += v[i].z / MESH_BLOCK_VERTS;
        }
        for (i = 0; i < MESH_BLOCK_VERTS; i += 3) {
            const MeshVertex *p = &v[i], *q = &v[i + 1], *r = &v[i + 2];
            float e1[3] = { q->x - p->x, q->y - p->y, q->z - p->z };
            float e2[3] = { r->x - p->x, r->y - p->y, r->z - p->z };
            float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2],
                  nz = e1[0] * e2[1] - e1[1] * e2[0];
            float cx = (p->x + q->x + r->x) / 3.0f - mid[0], cy = (p->y + q->y + r->y) / 3.0f - mid[1],
                  cz = (p->z + q->z + r->z) / 3.0f - mid[2];

            bad += !(nx * cx + ny * cy + nz * cz > 0.0f);
        }
    }
    CHECK_EQ_INT(bad, 0);

    /* One face and one snout, in front: along +x at yaw 0, +z at a quarter
     * turn, -x at a half. */
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_PIG_FACE, m), MESH_FACE_VERTS);
    CHECK_EQ_INT(m[0] > c.x + 0.3f && fabsf(m[2] - c.z) < 1e-4f, 1);
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_PIG_SNOUT, m), MESH_FACE_VERTS);
    CHECK_EQ_INT(m[0] > c.x + 0.4f, 1);
    d = pig(10.5f, 11.0f, 20.5f, 1.5707963f, 0.5f);
    n = creature_mesh(turned, &d);
    tile_middle(turned, n, TILE_PIG_FACE, m);
    CHECK_EQ_INT(m[2] > d.z + 0.3f && fabsf(m[0] - d.x) < 1e-4f, 1);
    d = pig(10.5f, 11.0f, 20.5f, 3.1415927f, 0.5f);
    n = creature_mesh(turned, &d);
    tile_middle(turned, n, TILE_PIG_FACE, m);
    CHECK_EQ_INT(m[0] < d.x - 0.3f, 1);

    /* Turning keeps its shape: each corner as far from its middle and as high. */
    d = pig(10.5f, 11.0f, 20.5f, 1.0f, 0.5f);
    n = creature_mesh(turned, &d);
    for (bad = 0, i = 0; i < n; i++) {
        float r0 = hypotf(s_v[i].x - c.x, s_v[i].z - c.z), r1 = hypotf(turned[i].x - d.x, turned[i].z - d.z);

        bad += fabsf(r0 - r1) > 1e-4f || fabsf(s_v[i].y - turned[i].y) > 1e-6f;
    }
    CHECK_EQ_INT(bad, 0);

    /* No torch light worked out yet: drawn as none. A kind with no look: nothing. */
    d = pig(10.5f, 11.0f, 20.5f, 0.0f, -1.0f);
    creature_mesh(turned, &d);
    CHECK_NEAR(turned[0].t, 0.0f, 1e-6);
    d.kind = CREATURE_KINDS;
    CHECK_EQ_INT(creature_mesh(turned, &d), 0);
}

static void test_pig_tiles(void)
{
    static const int k_tiles[4] = { TILE_PIG_SKIN, TILE_PIG_FACE, TILE_PIG_SNOUT, TILE_PIG_LEG };
    int k, x, y, clear = 0, grey = 0, eyes = 0, odd = 0, nostrils = 0, top = 0, bottom = 0;

    blocktex_build(s_atlas);
    for (k = 0; k < 4; k++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                clear += chan(texel(k_tiles[k], x, y), 3) != 0xFF;
    CHECK_EQ_INT(clear, 0);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t s = texel(TILE_PIG_SKIN, x, y), f = texel(TILE_PIG_FACE, x, y);
            uint32_t m = texel(TILE_PIG_FACE, BLOCKTEX_TILE - 1 - x, y), n = texel(TILE_PIG_SNOUT, x, y);

            /* Pink all over: red well above green and blue. */
            grey += !(chan(s, 0) > 180 && chan(s, 0) > chan(s, 1) + 30 && chan(s, 0) > chan(s, 2) + 30);
            eyes += sum3(f) < 150;
            odd += (sum3(f) < 150) != (sum3(m) < 150); /* the eyes mirror each other */
            nostrils += sum3(n) < 400;
        }
    CHECK_EQ_INT(grey, 0);
    CHECK_EQ_INT(eyes >= 2 && eyes <= 16, 1);
    CHECK_EQ_INT(odd, 0);
    CHECK_EQ_INT(nostrils >= 2 && nostrils <= 24, 1);
    for (x = 0; x < BLOCKTEX_TILE; x++) { /* a dark hoof at the foot of a leg */
        top += sum3(texel(TILE_PIG_LEG, x, 0));
        bottom += sum3(texel(TILE_PIG_LEG, x, BLOCKTEX_TILE - 1));
    }
    CHECK_EQ_INT(bottom < top - 100 * BLOCKTEX_TILE, 1);
}

/* Row 6-02: a ghoul and a crawler, their boxes and their tiles. */
static void test_monsters(void)
{
    Creature c = pig(-4.5f, 20.0f, 7.5f, 0.0f, 0.5f);
    int n, i, kind, out, clear = 0, yellow = 0, red = 0, k, x, y;
    float lo_y, hi_y, m[3];
    static const int k_tiles[6] = { TILE_GHOUL_SKIN, TILE_GHOUL_FACE, TILE_GHOUL_CLOTH,
                                    TILE_CRAWLER_SHELL, TILE_CRAWLER_FACE, TILE_CRAWLER_LEG };
    static const int k_parts[2] = { CREATURE_GHOUL_PARTS, CREATURE_CRAWLER_PARTS };
    static const int k_face[2] = { TILE_GHOUL_FACE, TILE_CRAWLER_FACE };

    CHECK_EQ_INT(CREATURE_GHOUL_PARTS <= CREATURE_PARTS_MAX && CREATURE_CRAWLER_PARTS <= CREATURE_PARTS_MAX, 1);
    for (kind = CREATURE_GHOUL; kind <= CREATURE_CRAWLER; kind++) {
        c.kind = kind;
        n = creature_mesh(s_v, &c);
        CHECK_EQ_INT(n, k_parts[kind - CREATURE_GHOUL] * MESH_BLOCK_VERTS);
        lo_y = 100.0f;
        hi_y = -100.0f;
        out = 0;
        for (i = 0; i < n; i++) {
            lo_y = s_v[i].y < lo_y ? s_v[i].y : lo_y;
            hi_y = s_v[i].y > hi_y ? s_v[i].y : hi_y;
            /* as wide as its body; only the ghoul's arms reach past it in front */
            out += fabsf(s_v[i].z - c.z) > creature_half(kind) + 1e-5f || s_v[i].x - c.x < -creature_half(kind) - 0.15f ||
                   s_v[i].x - c.x > 0.5f + 1e-5f;
        }
        CHECK_EQ_INT(out, 0);
        CHECK_NEAR(lo_y, 20.0f, 1e-5);
        CHECK_EQ_INT(hi_y > 20.0f + creature_height(kind) - 0.1f && hi_y <= 20.0f + creature_height(kind) + 1e-5f, 1);
        CHECK_EQ_INT(tile_middle(s_v, n, k_face[kind - CREATURE_GHOUL], m), MESH_FACE_VERTS); /* one face, in front */
        CHECK_EQ_INT(m[0] > c.x + 0.1f && fabsf(m[2] - c.z) < 1e-4f, 1);
    }
    CHECK_EQ_INT(creature_height(CREATURE_GHOUL) > creature_height(CREATURE_COW), 1); /* the tallest */
    CHECK_EQ_INT(creature_height(CREATURE_CRAWLER) < 1.0f, 1); /* under a one-block gap */
    CHECK_EQ_INT(creature_half(CREATURE_GHOUL) < 0.5f && creature_half(CREATURE_CRAWLER) < 0.5f, 1);
    c.kind = CREATURE_CRAWLER;
    creature_mesh(s_v, &c);
    CHECK_EQ_INT(tile_middle(s_v, CREATURE_CRAWLER_PARTS * MESH_BLOCK_VERTS, TILE_CRAWLER_LEG, m),
                 6 * MESH_BLOCK_VERTS); /* six legs */
    CHECK_NEAR(m[2], c.z, 1e-4); /* three each side */

    blocktex_build(s_atlas);
    for (k = 0; k < 6; k++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                clear += chan(texel(k_tiles[k], x, y), 3) != 0xFF;
    CHECK_EQ_INT(clear, 0);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t g = texel(TILE_GHOUL_FACE, x, y), e = texel(TILE_CRAWLER_FACE, x, y);
            uint32_t s = texel(TILE_GHOUL_SKIN, x, y), sh = texel(TILE_CRAWLER_SHELL, x, y);

            yellow += chan(g, 0) > 200 && chan(g, 1) > 200 && chan(g, 2) < 200;
            red += chan(e, 0) > chan(e, 1) + 120 && chan(e, 0) > chan(e, 2) + 120;
            k = chan(s, 1) > chan(s, 0) && chan(s, 1) > chan(s, 2); /* the skin is green above all */
            clear += !k;
            clear += !(chan(sh, 2) > chan(sh, 1) && chan(sh, 0) > chan(sh, 1)); /* the shell purple */
            clear += sum3(sh) > 330; /* and dark */
        }
    CHECK_EQ_INT(yellow, 12); /* two eyes of 3 by 2 */
    CHECK_EQ_INT(red, 12);    /* two of 2 by 2 and four small ones */
    CHECK_EQ_INT(clear, 0);
}

static void test_creature_build(void)
{
    Camera cam;
    int k, n, far = 0, near = 0, i;

    memset(&cam, 0, sizeof cam);
    cam.y = 12.5f; /* looking north, along -z */
    creatures_init(&s_cs);
    for (k = 0; k < 30; k++)
        s_cs.c[k] = pig(0.5f, 11.0f, -3.0f - (float)k, 0.0f, 0.0f);
    n = creatures_build(&s_cs, &cam, s_v);
    CHECK_EQ_INT(n, CREATURE_DRAWN_MAX * CREATURE_PIG_PARTS * MESH_BLOCK_VERTS);
    for (i = 0; i < n; i++) { /* the nearest ones */
        near += s_v[i].z > -3.5f;
        far += s_v[i].z < -3.0f - (float)CREATURE_DRAWN_MAX;
    }
    CHECK_EQ_INT(near > 0, 1);
    CHECK_EQ_INT(far, 0);

    /* Behind the camera, out of range, or gone: not drawn. */
    creatures_init(&s_cs);
    s_cs.c[0] = pig(0.5f, 11.0f, 5.0f, 0.0f, 0.0f);
    s_cs.c[1] = pig(0.5f, 11.0f, -CREATURE_DRAW_RANGE - 5.0f, 0.0f, 0.0f);
    s_cs.c[2] = pig(0.5f, 11.0f, -5.0f, 0.0f, 0.0f);
    s_cs.c[2].live = false;
    CHECK_EQ_INT(creatures_build(&s_cs, &cam, s_v), 0);
    s_cs.c[0].z = 1.0f; /* just behind: still drawn, it may be beside the camera */
    CHECK_EQ_INT(creatures_build(&s_cs, &cam, s_v), CREATURE_PIG_PARTS * MESH_BLOCK_VERTS);
}

void test_creature_mesh(void)
{
    test_pig_mesh();
    test_pig_tiles();
    test_monsters();
    test_creature_build();
}
