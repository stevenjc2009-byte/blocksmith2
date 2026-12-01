#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "furnace.h"
#include "item.h"
#include "light.h"
#include "mesh.h"
#include "mine.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* Row 5-10: the bed. Two cells long, each half its own id: BLOCK_BED + k
 * + 4 * head, k the way it was turned (block_turned()). A low box over
 * each cell, the blanket and pillow on top; not solid and not opaque,
 * though the player cannot walk into one (player_solid()). Its ids,
 * picture, mesh, recipe and the rest here; placing, breaking and walking:
 * test_bed_use.c; the recipe list's second page: test_craft_page.c. */

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static Chunk s_c;
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };
static const int k_front[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };

static uint32_t bed_texel(int tile, int x, int y)
{
    int col = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(row + y) * BLOCKTEX_SIZE + col + x];
}

static void bed_ids(void)
{
    int b, f, n = 0, i;

    CHECK_EQ_INT(BLOCK_BED, BLOCK_DOOR_END + 1); /* saved ids: only ever at the end */
    CHECK_EQ_INT(BLOCK_BED_END, BLOCK_BED + 7);
    CHECK_EQ_INT(BLOCK_FARMLAND, BLOCK_BED_END + 1); /* row 6-03 after it */
    for (b = -2; b < BLOCK_COUNT + 3; b++) {
        int bed = b >= BLOCK_BED && b <= BLOCK_BED_END, k = b - BLOCK_BED;

        n += bed;
        CHECK_EQ_INT(block_is_bed(b), bed);
        CHECK_EQ_INT(block_bed_head(b), bed && (k & 4) != 0);
        if (!bed) {
            CHECK_EQ_INT(block_bed_face(b), -1);
            continue;
        }
        CHECK_EQ_INT(block_bed_other(b), BLOCK_BED + (k ^ 4));
        /* The foot's other half away from the player (a chest's front is
         * toward them); the head's back toward the foot. */
        CHECK_EQ_INT(block_bed_face(b), (k & 4) ? k_front[k & 3] : (k_front[k & 3] ^ 1));
        CHECK_EQ_INT(block_bed_face(block_bed_other(b)), block_bed_face(b) ^ 1);
        CHECK_EQ_INT(block_unturned(b), BLOCK_BED);
        CHECK_EQ_INT(block_solid(b) || block_opaque(b), 0);
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_Y), (k & 4) ? TILE_BED_TOP_HEAD : TILE_BED_TOP_FOOT);
        CHECK_EQ_INT(block_face_tile(b, FACE_NEG_Y), TILE_PLANKS);
        for (f = 0; f < FACE_COUNT; f++)
            if (f / 2 != 1)
                CHECK_EQ_INT(block_face_tile(b, f), TILE_BED_SIDE);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_BED); /* either half */
    }
    CHECK_EQ_INT(n, 8);
    /* Turned to the player the way a chest is; a turned one stays. */
    for (i = -1; i < 5; i++) {
        float yaw = (float)i * 1.5707963f + 0.2f;

        CHECK_EQ_INT(block_turned(BLOCK_BED, yaw) - BLOCK_BED, block_turned(BLOCK_CHEST, yaw) - BLOCK_CHEST);
    }
    CHECK_EQ_INT(block_turned(BLOCK_BED + 2, 0.2f), BLOCK_BED + 2);
    CHECK_EQ_INT(block_turned(BLOCK_BED + 5, 0.2f), BLOCK_BED + 5);
    /* From the head, the foot is on the chest's front side: toward the player. */
    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(block_face_tile(BLOCK_CHEST + i, block_bed_face(BLOCK_BED + 4 + i)), TILE_CHEST_FRONT);
}

/* The side: clear above (rows 0-6), solid below; both tops solid, the
 * head's pillow white where the foot is red; the icon a bed on legs. */
static void bed_tile(void)
{
    int x, y, side = 0, tops = 0, icon = 0;

    blocktex_build(s_atlas);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t a = bed_texel(TILE_BED_SIDE, x, y) & 0xFF;

            side += y < 7 ? a != 0 : a != 0xFF;
            tops += (bed_texel(TILE_BED_TOP_FOOT, x, y) & 0xFF) != 0xFF;
            tops += (bed_texel(TILE_BED_TOP_HEAD, x, y) & 0xFF) != 0xFF;
            icon += (bed_texel(TILE_BED_ICON, x, y) & 0xFF) == 0;
        }
    CHECK_EQ_INT(side, 0);
    CHECK_EQ_INT(tops, 0);
    CHECK_EQ_INT(icon, 6 * 16 + 2 * 12 + 2 * 12); /* above it, beside the pillow, between the legs */
    /* Red blanket at the foot; at the same spot on the head, the pillow. */
    CHECK_EQ_INT((int)(bed_texel(TILE_BED_TOP_FOOT, 8, 3) >> 24) - (int)((bed_texel(TILE_BED_TOP_FOOT, 8, 3) >> 16) & 0xFF) > 80, 1);
    CHECK_EQ_INT(abs((int)(bed_texel(TILE_BED_TOP_HEAD, 8, 3) >> 24) - (int)((bed_texel(TILE_BED_TOP_HEAD, 8, 3) >> 16) & 0xFF)) < 16, 1);
    CHECK_EQ_INT((bed_texel(TILE_BED_TOP_HEAD, 8, 3) >> 24) > 200, 1);
    CHECK_EQ_INT((int)(bed_texel(TILE_BED_TOP_HEAD, 8, 13) >> 24) - (int)((bed_texel(TILE_BED_TOP_HEAD, 8, 13) >> 16) & 0xFF) > 80, 1);
    CHECK_EQ_INT(bed_texel(TILE_BED_ICON, 8, 15) & 0xFF, 0);    /* between the legs */
    CHECK_EQ_INT(bed_texel(TILE_BED_ICON, 0, 15) & 0xFF, 0xFF); /* a leg */
    CHECK_EQ_INT(bed_texel(TILE_BED_ICON, 2, 7) & 0xFF, 0xFF);  /* the pillow */
    CHECK_EQ_INT(bed_texel(TILE_BED_ICON, 8, 7) & 0xFF, 0);
}

static float bed_normal(const MeshVertex *v, int axis)
{
    float a[3] = { v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z };
    float b[3] = { v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z };
    float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };

    return n[axis];
}

/* The vertex of a block's face (mesh_face() at the origin) at the same x
 * and z as v, at height y. */
static const MeshVertex *bed_corner(const MeshVertex *face, const MeshVertex *v, float y)
{
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++)
        if (face[i].x == v->x && face[i].z == v->z && face[i].y == y)
            return &face[i];
    return NULL;
}

/* A box 9/16 high over the whole cell; each face looks out; the sides the
 * lower part of the side tile as a block's face has it; the top's tile
 * upright toward the head end (its top row, as a block's side shows at
 * the top, at the head end), its right edge to the right lying in bed. */
static void bed_mesh(void)
{
    MeshVertex v[MESH_BED_VERTS], face[MESH_FACE_VERTS];
    float uv[4], top_row;
    int b, f, i, bad = 0, heads = 0;

    mesh_face(face, 0.0f, 0.0f, 0.0f, FACE_POS_X, TILE_BED_SIDE);
    blocktex_tile_uv(TILE_BED_SIDE, uv);
    top_row = face[0].y == 1.0f ? face[0].v : face[1].y == 1.0f ? face[1].v : face[2].v;
    top_row = fabsf(top_row - uv[1]) < 1e-6f ? 0.0f : 1.0f; /* which of uv[1], uv[3] is row 0 */
    for (b = BLOCK_BED; b <= BLOCK_BED_END; b++) {
        int g = block_bed_face(b), dx = block_face_dx(g), dz = block_face_dz(g);

        if (block_bed_head(b)) { /* the head end: away from the foot */
            dx = -dx;
            dz = -dz;
        }
        CHECK_EQ_INT(mesh_bed(v, 0.0f, 0.0f, 0.0f, b, 0.25f), MESH_BED_VERTS);
        for (i = 0; i < MESH_BED_VERTS; i++) {
            bad += v[i].x != 0.0f && v[i].x != 1.0f;
            bad += v[i].z != 0.0f && v[i].z != 1.0f;
            bad += v[i].y != 0.0f && v[i].y != MESH_BED_HIGH;
            bad += v[i].t != 0.25f || v[i].r != mesh_face_shade(i / MESH_FACE_VERTS);
        }
        for (f = 0; f < FACE_COUNT; f++) {
            const MeshVertex *s = v + f * MESH_FACE_VERTS;

            bad += (bed_normal(s, f / 2) > 0.0f) != (f % 2 == 0);
            if (f == FACE_NEG_Y)
                continue;
            blocktex_tile_uv(block_face_tile(b, f), uv);
            mesh_face(face, 0.0f, 0.0f, 0.0f, f, block_face_tile(b, f));
            for (i = 0; i < MESH_FACE_VERTS; i++) {
                if (f == FACE_POS_Y) {
                    float along = (s[i].x - 0.5f) * (float)dx + (s[i].z - 0.5f) * (float)dz;
                    float right = (s[i].x - 0.5f) * (float)-dz + (s[i].z - 0.5f) * (float)dx;
                    float row0 = top_row == 0.0f ? uv[1] : uv[3], row16 = top_row == 0.0f ? uv[3] : uv[1];

                    heads += along > 0.0f;
                    bad += fabsf(s[i].v - (along > 0.0f ? row0 : row16)) > 1e-6f;
                    bad += fabsf(s[i].u - (right > 0.0f ? uv[2] : uv[0])) > 1e-6f;
                } else {
                    const MeshVertex *lo = bed_corner(face, &s[i], 0.0f), *hi = bed_corner(face, &s[i], 1.0f);

                    if (lo == NULL || hi == NULL) {
                        bad++;
                        continue;
                    }
                    bad += fabsf(s[i].u - lo->u) > 1e-6f;
                    bad += fabsf(s[i].v - (lo->v + (hi->v - lo->v) * s[i].y)) > 1e-6f;
                }
            }
        }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(heads, 8 * MESH_FACE_VERTS / 2);
    CHECK_EQ_INT(mesh_bed(v, 0.0f, 0.0f, 0.0f, BLOCK_DOOR, 0.0f), 0);
    CHECK_EQ_INT(mesh_bed(v, 0.0f, 0.0f, 0.0f, BLOCK_COUNT, 0.0f), 0);
    /* Held or dropped: the foot as it lies. */
    CHECK_EQ_INT(mesh_block(v, 0.0f, 0.0f, 0.0f, BLOCK_BED), MESH_BED_VERTS);
}

/* Where ref (n vertices) is in v; -1 if not. */
static int bed_find(const MeshVertex *v, int nv, const MeshVertex *ref, int n)
{
    int j, i;

    for (j = 0; j + n <= nv; j++) {
        for (i = 0; i < n; i++)
            if (v[j + i].x != ref[i].x || v[j + i].y != ref[i].y || v[j + i].z != ref[i].z ||
                v[j + i].u != ref[i].u || v[j + i].v != ref[i].v || v[j + i].r != ref[i].r)
                break;
        if (i == n)
            return j;
    }
    return -1;
}

/* In a chunk: both halves' boxes, the ground's top still drawn under
 * them; light passes, and lights the bed. */
static void bed_chunk(void)
{
    static MeshVertex v[64 * MESH_FACE_VERTS];
    MeshVertex foot[MESH_BED_VERTS], head[MESH_BED_VERTS];
    int faces, n, i, at, dark = 0;

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 10, 5, BLOCK_STONE);
    chunk_set(&s_c, 6, 10, 5, BLOCK_STONE);
    chunk_set(&s_c, 6, 11, 5, BLOCK_BED);     /* the foot, its head on -x */
    chunk_set(&s_c, 5, 11, 5, BLOCK_BED + 4);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_Y), 1);
    faces = chunk_mesh_count(&s_c, k_none);
    CHECK_EQ_INT(faces, 5 + 5 + 2 * MESH_BED_FACES);
    n = chunk_mesh_build(&s_c, k_none, 16.0f, 32.0f, v, faces * MESH_FACE_VERTS);
    CHECK_EQ_INT(n, faces * MESH_FACE_VERTS);
    mesh_bed(foot, 22.0f, 11.0f, 37.0f, BLOCK_BED, 0.0f);
    mesh_bed(head, 21.0f, 11.0f, 37.0f, BLOCK_BED + 4, 0.0f);
    CHECK_EQ_INT(bed_find(v, n, foot, MESH_BED_VERTS) >= 0, 1);
    CHECK_EQ_INT(bed_find(v, n, head, MESH_BED_VERTS) >= 0, 1);
    CHECK_EQ_INT(chunk_mesh_build(&s_c, k_none, 16.0f, 32.0f, v, faces * MESH_FACE_VERTS - 1), -1);

    chunk_clear(&s_c);
    chunk_set(&s_c, 4, 60, 5, BLOCK_TORCH);
    chunk_set(&s_c, 5, 60, 5, BLOCK_BED + 4);
    chunk_set(&s_c, 6, 60, 5, BLOCK_BED);
    CHECK_EQ_INT(light_build(&s_c, k_none, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(6, 60, 5), LIGHT_TORCH - 2);
    CHECK_EQ_INT(light_level(7, 60, 5), LIGHT_TORCH - 3); /* through both halves */
    faces = chunk_mesh_count(&s_c, k_none);
    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS);
    mesh_bed(foot, 6.0f, 60.0f, 5.0f, BLOCK_BED, 0.0f);
    at = bed_find(v, n, foot, MESH_BED_VERTS);
    CHECK_EQ_INT(at >= 0, 1);
    for (i = 0; at >= 0 && i < MESH_BED_VERTS; i++)
        dark += !(v[at + i].t > 0.0f);
    CHECK_EQ_INT(dark, 0);
}

/* Three flowers, any mix, over three planks: one bed, the last recipe;
 * 0.3 s to break, no tool; not fuel. */
static void bed_recipe(void)
{
    static const int k_flowers[4] = { BLOCK_DANDELION, BLOCK_POPPY, BLOCK_OXEYE_DAISY, BLOCK_BLUE_ORCHID };
    int g[CRAFT_CELLS], i, row, b, bad = 0;
    const Recipe *r = NULL;

    for (row = 0; row < 2; row++) { /* at the top or one down */
        for (i = 0; i < CRAFT_CELLS; i++)
            g[i] = i / CRAFT_SIDE == row ? k_flowers[i % 4] : i / CRAFT_SIDE == row + 1 ? BLOCK_PLANKS : BLOCK_AIR;
        r = recipe_match(g);
        CHECK_EQ_INT(r != NULL && r->out == BLOCK_BED && r->n == 1, 1);
    }
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 2 - 1 /* bkt-: the bucket */ - 8) /* row 6-07's 16 upgrades come last */ == r, 1); /* row 6-03's hoes and bread after it, and 7-10's sign: no index moves */
    for (b = 0; b < 4; b++) { /* each flower on its own */
        for (i = 0; i < CRAFT_CELLS; i++)
            g[i] = i < 3 ? k_flowers[b] : i < 6 ? BLOCK_PLANKS : BLOCK_AIR;
        r = recipe_match(g);
        bad += r == NULL || r->out != BLOCK_BED;
    }
    CHECK_EQ_INT(bad, 0);
    /* Anything else in a flower's cell: no bed. */
    for (b = 0; b < 4; b++) {
        static const int k_not[4] = { BLOCK_SHORT_GRASS, BLOCK_FERN, BLOCK_DEAD_BUSH, BLOCK_PLANKS };

        for (i = 0; i < CRAFT_CELLS; i++)
            g[i] = i < 3 ? BLOCK_POPPY : i < 6 ? BLOCK_PLANKS : BLOCK_AIR;
        g[1] = k_not[b];
        r = recipe_match(g);
        bad += r != NULL && r->out == BLOCK_BED;
    }
    for (i = 0; i < CRAFT_CELLS; i++) /* the flowers under the planks */
        g[i] = i < 3 ? BLOCK_PLANKS : i < 6 ? BLOCK_POPPY : BLOCK_AIR;
    r = recipe_match(g);
    bad += r != NULL && r->out == BLOCK_BED;
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(recipe_fills(RECIPE_ANY_FLOWER, BLOCK_AIR), 0);
    CHECK_EQ_INT(recipe_fills(RECIPE_ANY_LOG, BLOCK_POPPY), 0);

    for (b = BLOCK_BED; b <= BLOCK_BED_END; b++) {
        bad += mine_time(b) != 0.3f;
        bad += tool_wants(b) != TOOL_NONE;
        bad += tool_needed(b) || !tool_harvests(b, BLOCK_AIR);
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_BED), 0);
}

void test_bed(void)
{
    bed_ids();
    bed_tile();
    bed_mesh();
    bed_chunk();
    bed_recipe();
}
