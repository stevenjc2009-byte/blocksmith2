#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "creature_mesh.h"
#include "test.h"

/* Row 6-01f/g/h: a cow, a sheep and a chicken (creature_mesh.c,
 * blocktex_animals.c): their boxes and their tiles. Split out of
 * test_creature_mesh.c. */

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static MeshVertex s_v[CREATURES_VERTS_MAX];

#include "test_creature_mesh.h"

/* Row 6-01f: a cow is its own boxes, its feet on the ground, no taller
 * than its height, its face in front and its horns on top; its tiles are
 * solid, the hide mostly brown with some white, the hoof dark. */
static void test_cow(void)
{
    Creature c = pig(10.5f, 11.0f, 20.5f, 0.0f, 0.5f);
    int n, i, out = 0, clear = 0, brown = 0, white = 0, k, x, y, top = 0, bottom = 0;
    float lo_y = 100.0f, hi_y = -100.0f, m[3];
    static const int k_tiles[4] = { TILE_COW_SKIN, TILE_COW_FACE, TILE_COW_LEG, TILE_COW_HORN };

    c.kind = CREATURE_COW;
    n = creature_mesh(s_v, &c);
    CHECK_EQ_INT(n, CREATURE_COW_PARTS * MESH_BLOCK_VERTS);
    CHECK_EQ_INT(CREATURE_COW_PARTS <= CREATURE_PARTS_MAX && CREATURE_PIG_PARTS <= CREATURE_PARTS_MAX, 1);
    for (i = 0; i < n; i++) {
        lo_y = s_v[i].y < lo_y ? s_v[i].y : lo_y;
        hi_y = s_v[i].y > hi_y ? s_v[i].y : hi_y;
        out += fabsf(s_v[i].x - c.x) > 0.8f || fabsf(s_v[i].z - c.z) > creature_half(CREATURE_COW);
    }
    CHECK_EQ_INT(out, 0);
    CHECK_NEAR(lo_y, 11.0f, 1e-5);
    CHECK_EQ_INT(hi_y > 12.2f && hi_y <= 11.0f + creature_height(CREATURE_COW) + 1e-5f, 1);
    CHECK_EQ_INT(creature_height(CREATURE_COW) > creature_height(CREATURE_PIG), 1); /* bigger than a pig */
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_COW_FACE, m), MESH_FACE_VERTS);
    CHECK_EQ_INT(m[0] > c.x + 0.6f && fabsf(m[2] - c.z) < 1e-4f, 1);
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_COW_HORN, m), 2 * MESH_BLOCK_VERTS);
    CHECK_EQ_INT(m[1] > 12.3f, 1);

    blocktex_build(s_atlas);
    for (k = 0; k < 4; k++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                clear += chan(texel(k_tiles[k], x, y), 3) != 0xFF;
    CHECK_EQ_INT(clear, 0);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t s = texel(TILE_COW_SKIN, x, y);

            brown += chan(s, 0) < 130 && chan(s, 0) > chan(s, 2) + 25;
            white += sum3(s) > 600;
        }
    CHECK_EQ_INT(brown > 128, 1); /* mostly brown */
    CHECK_EQ_INT(white >= 16 && white < 128, 1); /* with white patches */
    for (x = 0; x < BLOCKTEX_TILE; x++) {
        top += sum3(texel(TILE_COW_LEG, x, 0)) > 500;
        bottom += sum3(texel(TILE_COW_LEG, x, BLOCKTEX_TILE - 1)) < 200;
    }
    CHECK_EQ_INT(bottom, BLOCKTEX_TILE); /* a dark hoof */
    (void)top;
}

/* Row 6-01g: a sheep is its own six boxes, feet on the ground, no taller
 * than its height, its face in front; its tiles are solid, the wool
 * mostly pale, the face not, the hoof dark. */
static void test_sheep(void)
{
    Creature c = pig(-4.5f, 30.0f, 7.5f, 0.0f, 0.5f);
    int n, i, out = 0, clear = 0, pale = 0, face_pale = 0, bottom = 0, k, x, y;
    float lo_y = 100.0f, hi_y = -100.0f, m[3];
    static const int k_tiles[3] = { TILE_SHEEP_WOOL, TILE_SHEEP_FACE, TILE_SHEEP_LEG };

    c.kind = CREATURE_SHEEP;
    n = creature_mesh(s_v, &c);
    CHECK_EQ_INT(n, CREATURE_SHEEP_PARTS * MESH_BLOCK_VERTS);
    CHECK_EQ_INT(CREATURE_SHEEP_PARTS <= CREATURE_PARTS_MAX, 1);
    for (i = 0; i < n; i++) {
        lo_y = s_v[i].y < lo_y ? s_v[i].y : lo_y;
        hi_y = s_v[i].y > hi_y ? s_v[i].y : hi_y;
        out += fabsf(s_v[i].x - c.x) > 0.8f || fabsf(s_v[i].z - c.z) > creature_half(CREATURE_SHEEP);
    }
    CHECK_EQ_INT(out, 0);
    CHECK_NEAR(lo_y, 30.0f, 1e-5);
    CHECK_EQ_INT(hi_y > 31.0f && hi_y <= 30.0f + creature_height(CREATURE_SHEEP) + 1e-5f, 1);
    CHECK_EQ_INT(creature_height(CREATURE_SHEEP) > creature_height(CREATURE_PIG) &&
                     creature_height(CREATURE_SHEEP) < creature_height(CREATURE_COW),
                 1); /* between the pig and the cow */
    /* Face tile on the head's front and sides and back (its top is wool). */
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_SHEEP_FACE, m), 5 * MESH_FACE_VERTS);
    CHECK_EQ_INT(m[0] > c.x + 0.4f && fabsf(m[2] - c.z) < 1e-4f, 1);

    blocktex_build(s_atlas);
    for (k = 0; k < 3; k++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                clear += chan(texel(k_tiles[k], x, y), 3) != 0xFF;
    CHECK_EQ_INT(clear, 0);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            pale += sum3(texel(TILE_SHEEP_WOOL, x, y)) > 560;
            face_pale += sum3(texel(TILE_SHEEP_FACE, x, y)) > 600;
        }
    CHECK_EQ_INT(pale > 128, 1);      /* mostly pale wool */
    CHECK_EQ_INT(face_pale < 128, 1); /* the face is skin, not wool */
    for (x = 0; x < BLOCKTEX_TILE; x++)
        bottom += sum3(texel(TILE_SHEEP_LEG, x, BLOCKTEX_TILE - 1)) < 220;
    CHECK_EQ_INT(bottom, BLOCKTEX_TILE); /* a dark hoof */
}

/* Row 6-01h: a chicken is its own eight boxes, small, its beak the
 * frontmost part; its tiles are solid, the feathers white, the beak
 * yellow-orange and the wattle red. */
static void test_chicken(void)
{
    Creature c = pig(2.5f, 15.0f, -3.5f, 0.0f, 0.5f);
    int n, i, out = 0, clear = 0, white = 0, yellow = 0, red = 0, k, x, y;
    float lo_y = 100.0f, hi_y = -100.0f, m[3], beak[3];
    static const int k_tiles[4] = { TILE_CHICKEN_FEATHER, TILE_CHICKEN_FACE, TILE_CHICKEN_BEAK,
                                    TILE_CHICKEN_WATTLE };

    c.kind = CREATURE_CHICKEN;
    n = creature_mesh(s_v, &c);
    CHECK_EQ_INT(n, CREATURE_CHICKEN_PARTS * MESH_BLOCK_VERTS);
    CHECK_EQ_INT(CREATURE_CHICKEN_PARTS <= CREATURE_PARTS_MAX, 1);
    for (i = 0; i < n; i++) {
        lo_y = s_v[i].y < lo_y ? s_v[i].y : lo_y;
        hi_y = s_v[i].y > hi_y ? s_v[i].y : hi_y;
        out += fabsf(s_v[i].x - c.x) > 0.4f || fabsf(s_v[i].z - c.z) > creature_half(CREATURE_CHICKEN);
    }
    CHECK_EQ_INT(out, 0);
    CHECK_NEAR(lo_y, 15.0f, 1e-5);
    CHECK_EQ_INT(hi_y > 15.5f && hi_y <= 15.0f + creature_height(CREATURE_CHICKEN) + 1e-5f, 1);
    CHECK_EQ_INT(creature_height(CREATURE_CHICKEN) < creature_height(CREATURE_PIG), 1); /* the smallest */
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_CHICKEN_FACE, m), MESH_FACE_VERTS);
    CHECK_EQ_INT(m[0] > c.x + 0.25f && fabsf(m[2] - c.z) < 1e-4f, 1);
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_CHICKEN_WATTLE, m), MESH_BLOCK_VERTS);
    CHECK_EQ_INT(tile_middle(s_v, n, TILE_CHICKEN_BEAK, beak), 3 * MESH_BLOCK_VERTS); /* the beak and two legs */
    for (i = 0, x = 0; i < n; i++)
        x += s_v[i].x > c.x + 0.375f; /* only the beak reaches the front */
    CHECK_EQ_INT(x > 0, 1);

    blocktex_build(s_atlas);
    for (k = 0; k < 4; k++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                clear += chan(texel(k_tiles[k], x, y), 3) != 0xFF;
    CHECK_EQ_INT(clear, 0);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t b = texel(TILE_CHICKEN_BEAK, x, y), w = texel(TILE_CHICKEN_WATTLE, x, y);

            white += sum3(texel(TILE_CHICKEN_FEATHER, x, y)) > 600;
            yellow += chan(b, 0) > 190 && chan(b, 1) > 110 && chan(b, 2) < 90;
            red += chan(w, 0) > chan(w, 1) + 120 && chan(w, 0) > chan(w, 2) + 120;
        }
    CHECK_EQ_INT(white > 200, 1);
    CHECK_EQ_INT(yellow, BLOCKTEX_TILE * BLOCKTEX_TILE);
    CHECK_EQ_INT(red, BLOCKTEX_TILE * BLOCKTEX_TILE);
}

void test_creature_mesh_farm(void)
{
    test_cow();
    test_sheep();
    test_chicken();
}
