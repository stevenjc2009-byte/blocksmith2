#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "creature.h"
#include "creature_mesh.h"
#include "item.h"
#include "pet.h"
#include "test.h"

/* pets- group: the tile art (blocktex_pet.c) and the wolf's and cat's boxes
 * (creature_mesh_pet.c). The rest is test_pet.c. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static Creature s_c;

static Creature *pet_new(int kind)
{
    memset(&s_c, 0, sizeof s_c);
    s_c.live = true;
    s_c.kind = kind;
    s_c.y = 11.0f;
    s_c.t = -1.0f;
    s_c.lit_age = CREATURE_LIGHT_REFRESH;
    return &s_c;
}

static void test_art(void)
{
    int x, y, clear = 0, solid = 0, red = 0, grey = 0, t;
    blocktex_build(s_atlas);
#define TEXEL(tile, tx, ty) \
    s_atlas[(((tile) / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + (ty)) * BLOCKTEX_SIZE + ((tile) % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + (tx)]
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            uint32_t b = TEXEL(TILE_BONE, x, y), f = TEXEL(TILE_PET_FX, x, y);

            clear += (b & 0xFF) == 0;
            solid += (b & 0xFF) == 0xFF;
            if (y < 8)
                red += ((f >> 24) & 0xFF) > ((f >> 16) & 0xFF) + 60;
            else
                grey += abs((int)((f >> 24) & 0xFF) - (int)((f >> 16) & 0xFF)) < 12;
        }
    CHECK_EQ_INT(clear > 60 && solid > 30 && clear + solid == 256, 1); /* a cut-out bone */
    CHECK_EQ_INT(red, 128); /* hearts: all red above */
    CHECK_EQ_INT(grey, 128); /* smoke: all grey below */
    for (t = TILE_BONE; t < TILE_PET_END; t++)
        CHECK_EQ_INT(TEXEL(t, 0, 0) != 0xA0B4D0FFu, 1); /* no spare placeholder left */
    for (t = TILE_WOLF_FUR; t < TILE_PET_END; t++)
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                if ((TEXEL(t, x, y) & 0xFF) != 0xFF)
                    CHECK_EQ_INT(t, -1); /* all but the bone solid */
    CHECK_EQ_INT(TEXEL(TILE_WOLF_FACE, 3, 5) != TEXEL(TILE_WOLF_FACE, 3, 2), 1); /* an eye */
    CHECK_EQ_INT(TEXEL(TILE_CAT_FACE, 3, 5) != TEXEL(TILE_CAT_FACE, 3, 2), 1);
}

static float top_of(const MeshVertex *v, int n)
{
    float hi = -99.0f;
    int k;

    for (k = 0; k < n; k++)
        hi = v[k].y > hi ? v[k].y : hi;
    return hi;
}

static void test_pet_mesh(void)
{
    static MeshVertex v[CREATURE_VERTS_MAX], red[CREATURE_VERTS_MAX];
    Creature *c;
    int n, kind, n2, last;
    float stand;

    CHECK_EQ_INT(CREATURE_WOLF_PARTS + 1 <= CREATURE_PARTS_MAX && CREATURE_CAT_PARTS + 1 <= CREATURE_PARTS_MAX, 1);
    for (kind = CREATURE_WOLF; kind <= CREATURE_CAT; kind++) {
        int parts = kind == CREATURE_WOLF ? CREATURE_WOLF_PARTS : CREATURE_CAT_PARTS;

        c = pet_new(kind);
        n = creature_mesh(v, c);
        CHECK_EQ_INT(n, parts * MESH_BLOCK_VERTS); /* wild: no collar */
        stand = top_of(v, n);
        c->pet = CREATURE_PET_TAMED;
        c->collar = 0;
        n = creature_mesh(v, c);
        CHECK_EQ_INT(n, (parts + 1) * MESH_BLOCK_VERTS); /* the collar */
        c->collar = 14;
        n2 = creature_mesh(red, c);
        CHECK_EQ_INT(n2, n);
        last = n - 1;
        CHECK_EQ_INT(red[last].r > red[last].g * 2.0f, 1); /* red dye's tint ... */
        CHECK_EQ_INT(v[last].r > 0.0f && fabsf(v[last].r - v[last].g) < 0.05f, 1); /* ... white's none */
        c->pet |= CREATURE_PET_SITTING;
        n = creature_mesh(v, c);
        CHECK_EQ_INT(n, (parts + 1) * MESH_BLOCK_VERTS);
        CHECK_EQ_INT(top_of(v, n) > stand + 0.05f, 1); /* sat up: the head higher */
    }
    CHECK_EQ_INT(creature_mesh(v, pet_new(CREATURE_KINDS)), 0);
}


void test_pet_art(void)
{
    test_art();
    test_pet_mesh();
}
