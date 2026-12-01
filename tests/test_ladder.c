#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "dropped.h"
#include "gamemode.h"
#include "item.h"
#include "light.h"
#include "mesh.h"
#include "mine.h"
#include "picker.h"
#include "place.h"
#include "player.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"
#include "use.h"
#include "world.h"

/* Row 5-10: the ladder. A flat panel hung on the side of a solid block,
 * facing out of it; not solid, so the player walks into its cell and there
 * climbs; it falls when its wall breaks, and water washes it away
 * (test_flow.c). Placing, falling, drops and climbing: test_ladder_use.c. */


static uint32_t s_atlas[BLOCKTEX_TEXELS];
static Chunk s_c;
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };
static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };

static uint32_t ladder_texel(int x, int y)
{
    int col = (TILE_LADDER % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (TILE_LADDER / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(row + y) * BLOCKTEX_SIZE + col + x];
}

static int ladder_red(uint32_t c) { return (int)(c >> 24); }
static int ladder_alpha(uint32_t c) { return (int)(c & 0xFF); }

static void ladder_ids(void)
{
    int b, f, i, picked = 0;

    CHECK_EQ_INT(BLOCK_LADDER, BLOCK_GLASS + 1); /* saved ids: only ever at the end */
    CHECK_EQ_INT(BLOCK_LADDER_NORTH, BLOCK_LADDER + 3);
    CHECK_EQ_INT(BLOCK_DOOR, BLOCK_LADDER_NORTH + 1); /* the door (5-10c) after it */
    for (b = -2; b < BLOCK_COUNT + 3; b++) {
        int is = b >= BLOCK_LADDER && b <= BLOCK_LADDER_NORTH;

        CHECK_EQ_INT(block_is_ladder(b), is);
        if (!is)
            CHECK_EQ_INT(block_ladder_face(b), -1);
    }
    /* The one put against a side faces out of it; the first id faces +x. */
    CHECK_EQ_INT(block_ladder_facing(FACE_POS_X), BLOCK_LADDER);
    CHECK_EQ_INT(block_ladder_facing(FACE_POS_Z), BLOCK_LADDER_SOUTH);
    CHECK_EQ_INT(block_ladder_facing(FACE_NEG_X), BLOCK_LADDER_WEST);
    CHECK_EQ_INT(block_ladder_facing(FACE_NEG_Z), BLOCK_LADDER_NORTH);
    CHECK_EQ_INT(block_ladder_facing(FACE_POS_Y), BLOCK_AIR); /* never on a top or a bottom */
    CHECK_EQ_INT(block_ladder_facing(FACE_NEG_Y), BLOCK_AIR);
    CHECK_EQ_INT(block_ladder_facing(-1), BLOCK_AIR);
    CHECK_EQ_INT(block_ladder_facing(FACE_COUNT), BLOCK_AIR);
    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(block_ladder_face(block_ladder_facing(k_sides[i])), k_sides[i]);
    CHECK_EQ_INT(block_face_dx(FACE_POS_X) * 10 + block_face_dz(FACE_POS_X), 10);
    CHECK_EQ_INT(block_face_dx(FACE_NEG_X) * 10 + block_face_dz(FACE_NEG_X), -10);
    CHECK_EQ_INT(block_face_dx(FACE_POS_Z) * 10 + block_face_dz(FACE_POS_Z), 1);
    CHECK_EQ_INT(block_face_dx(FACE_NEG_Z) * 10 + block_face_dz(FACE_NEG_Z), -1);
    CHECK_EQ_INT(abs(block_face_dx(FACE_POS_Y)) + abs(block_face_dz(FACE_NEG_Y)), 0);

    for (b = BLOCK_LADDER; b <= BLOCK_LADDER_NORTH; b++) {
        CHECK_EQ_INT(block_solid(b), 0);   /* walked into, climbed in */
        CHECK_EQ_INT(block_opaque(b), 0);  /* the wall's face behind it is drawn */
        CHECK_EQ_INT(block_unturned(b), BLOCK_LADDER);
        CHECK_EQ_INT(block_turned(b, 1.0f), b); /* its facing comes from the wall, not the look */
        CHECK_EQ_INT(block_holds(b), 0);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_LADDER);
        for (f = 0; f < FACE_COUNT; f++)
            CHECK_EQ_INT(block_face_tile(b, f), TILE_LADDER);
        /* Minecraft's hardness 0.4; an axe is quicker; any hand takes it. */
        CHECK_NEAR(mine_time(b), 0.6f, 1e-6f);
        CHECK_EQ_INT(mine_time_with(b, ITEM_WOOD_AXE) < mine_time(b), 1);
        CHECK_EQ_INT(tool_wants(b), TOOL_AXE);
        CHECK_EQ_INT(tool_harvests(b, BLOCK_AIR), 1);
    }
    for (i = 0; i < picker_count(); i++) /* the picker hands out the first id only */
        picked += block_is_ladder(picker_block(i)) * 10 + (picker_block(i) == BLOCK_LADDER);
    CHECK_EQ_INT(picked, 11);
}

/* Two oak rails and four rungs between them; clear everywhere else. */
static void ladder_tile(void)
{
    int x, y, bad = 0, solid = 0;

    blocktex_build(s_atlas);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            int a = ladder_alpha(ladder_texel(x, y));
            int rail = x == 2 || x == 3 || x == 12 || x == 13;
            int rung = x > 3 && x < 12 && (y % 4 == 1 || y % 4 == 2);

            bad += a != ((rail || rung) ? 0xFF : 0);
            solid += a == 0xFF;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(solid, 4 * 16 + 8 * 8);
    for (y = 0; y < BLOCKTEX_TILE; y++) { /* lit on a rail's left */
        bad += ladder_red(ladder_texel(2, y)) <= ladder_red(ladder_texel(3, y));
        bad += ladder_red(ladder_texel(12, y)) <= ladder_red(ladder_texel(13, y));
    }
    for (x = 4; x < 12; x++) /* and on a rung's top */
        bad += ladder_red(ladder_texel(x, 5)) <= ladder_red(ladder_texel(x, 6));
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(ladder_red(ladder_texel(7, 1)) > 140 && ladder_red(ladder_texel(7, 1)) < 200, 1); /* oak */
}

static void ladder_recipe(void)
{
    int g[CRAFT_CELLS], i;
    const Recipe *r;

    for (i = 0; i < CRAFT_CELLS; i++) /* sticks in an H */
        g[i] = (i == 1 || i == 7) ? BLOCK_AIR : ITEM_STICK;
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_LADDER && r->n == 3, 1);
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 10) /* row 6-07's 16 upgrades come last */ == r, 1); /* the door's, the bed's, row 6-03's and 7-10's after it: no index moves */
    g[1] = ITEM_STICK; /* the top shut: not a ladder */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_LADDER, 1);
    g[1] = BLOCK_AIR;
    g[4] = BLOCK_AIR; /* no rung */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_LADDER, 1);
    for (i = 0; i < CRAFT_CELLS; i++) /* planks in an H */
        g[i] = (i == 1 || i == 7) ? BLOCK_AIR : BLOCK_PLANKS;
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_LADDER, 1);
}

/* Which way one triangle of a face looks: the sign of its normal on axis. */
static float ladder_normal(const MeshVertex *v, int axis)
{
    float a[3] = { v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z };
    float b[3] = { v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z };
    float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };

    return n[axis];
}

static float ladder_at(const MeshVertex *v, int axis)
{
    return axis == 0 ? v->x : axis == 1 ? v->y : v->z;
}

/* A panel 1/16 off its wall, the front looking the way it faces as a
 * block's face does, the back the other way; the whole tile on each. */
static void ladder_mesh(void)
{
    MeshVertex v[MESH_LADDER_VERTS], face[MESH_FACE_VERTS], back[MESH_FACE_VERTS];
    float uv[4];
    int b, i, bad = 0;

    blocktex_tile_uv(TILE_LADDER, uv);
    for (b = BLOCK_LADDER; b <= BLOCK_LADDER_NORTH; b++) {
        int f = block_ladder_face(b), axis = f / 2;
        float base = axis == 0 ? 10.0f : 30.0f;
        float want = base + ((f % 2 == 0) ? MESH_LADDER_GAP : 1.0f - MESH_LADDER_GAP);
        float umin = 9.0f, umax = -9.0f;

        CHECK_EQ_INT(mesh_ladder(v, 10.0f, 20.0f, 30.0f, b, MESH_LADDER_GAP, 0.25f), MESH_LADDER_VERTS);
        mesh_face(face, 10.0f, 20.0f, 30.0f, f, TILE_LADDER);
        mesh_face(back, 10.0f, 20.0f, 30.0f, f ^ 1, TILE_LADDER);
        for (i = 0; i < MESH_LADDER_VERTS; i++) {
            bad += fabsf(ladder_at(&v[i], axis) - want) > 1e-5f;
            bad += v[i].t != 0.25f || v[i].r != mesh_face_shade(i < MESH_FACE_VERTS ? f : (f ^ 1));
            umin = v[i].u < umin ? v[i].u : umin;
            umax = v[i].u > umax ? v[i].u : umax;
        }
        /* Each side shows the tile as the block's face that way would: not mirrored. */
        for (i = 0; i < MESH_FACE_VERTS; i++) {
            bad += v[i].u != face[i].u || v[i].v != face[i].v;
            bad += v[MESH_FACE_VERTS + i].u != back[i].u || v[MESH_FACE_VERTS + i].v != back[i].v;
        }
        bad += umin != uv[0] || umax != uv[2];
        /* Front: the same way round as the block's face that way; back: the other. */
        bad += (ladder_normal(v, axis) > 0.0f) != (ladder_normal(face, axis) > 0.0f);
        bad += (ladder_normal(v + MESH_FACE_VERTS, axis) > 0.0f) == (ladder_normal(face, axis) > 0.0f);
        bad += (ladder_normal(face, axis) > 0.0f) != (f % 2 == 0); /* the instrument: a +x face looks +x */
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(mesh_ladder(v, 0.0f, 0.0f, 0.0f, BLOCK_GLASS, MESH_LADDER_GAP, 0.0f), 0);
    /* Held or dropped: through the middle. */
    CHECK_EQ_INT(mesh_block(v, 0.0f, 0.0f, 0.0f, BLOCK_LADDER_SOUTH), MESH_LADDER_VERTS);
    CHECK_NEAR(v[0].z, 0.5f, 1e-6f);
    CHECK_NEAR(v[MESH_LADDER_VERTS - 1].z, 0.5f, 1e-6f);
}

/* In a chunk: the panel, and the wall's face behind it still drawn; light
 * passes it. */
static void ladder_chunk(void)
{
    static MeshVertex v[64 * MESH_FACE_VERTS];
    MeshVertex ref[MESH_LADDER_VERTS];
    int faces, n, i, panel = 0, dark = 0;

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 10, 5, BLOCK_STONE);
    chunk_set(&s_c, 6, 10, 5, BLOCK_LADDER); /* on the stone's +x side */
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_X), 1);
    faces = chunk_mesh_count(&s_c, k_none);
    CHECK_EQ_INT(faces, 6 + MESH_LADDER_FACES);
    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS);
    CHECK_EQ_INT(n, faces * MESH_FACE_VERTS);
    for (i = 0; i < n; i++)
        panel += fabsf(v[i].x - (6.0f + MESH_LADDER_GAP)) < 1e-5f;
    CHECK_EQ_INT(panel, MESH_LADDER_VERTS);
    CHECK_EQ_INT(chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS - 1), -1);

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 60, 5, BLOCK_TORCH);
    chunk_set(&s_c, 6, 60, 5, BLOCK_LADDER_WEST);
    CHECK_EQ_INT(light_build(&s_c, k_none, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(6, 60, 5), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_level(7, 60, 5), LIGHT_TORCH - 2);
    /* The panel takes its cell's light, as a plant does: not drawn black. */
    faces = chunk_mesh_count(&s_c, k_none);
    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS);
    mesh_ladder(ref, 6.0f, 60.0f, 5.0f, BLOCK_LADDER_WEST, MESH_LADDER_GAP, 0.0f);
    for (panel = 0, i = 0; i < n; i++)
        if (fabsf(v[i].x - ref[0].x) < 1e-5f) {
            panel++;
            dark += !(v[i].t > 0.0f);
        }
    CHECK_EQ_INT(panel, MESH_LADDER_VERTS);
    CHECK_EQ_INT(dark, 0);
}

void test_ladder(void)
{
    ladder_ids();
    ladder_tile();
    ladder_recipe();
    ladder_mesh();
    ladder_chunk();
}
