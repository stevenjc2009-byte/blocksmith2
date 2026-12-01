#include <math.h>
#include <stdint.h>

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
#include "world.h"

/* Row 5-10: the door. Two cells high, each half its own id: BLOCK_DOOR +
 * k + 4 * open + 8 * upper, k the way it was turned (block_turned()). A
 * thin panel on one side of its cells, on the next side round when open;
 * not solid and not opaque, though a shut one stops the player
 * (player_solid()). Its ids, picture, mesh, recipe and the rest here;
 * placing, breaking, opening and walking: test_door_use.c. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static Chunk s_c;
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };
static const int k_front[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };

static uint32_t door_texel(int tile, int x, int y)
{
    int col = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(row + y) * BLOCKTEX_SIZE + col + x];
}

static int door_red(int tile, int x, int y)
{
    return (int)(door_texel(tile, x, y) >> 24);
}

static void door_ids(void)
{
    int b, n = 0, i;

    CHECK_EQ_INT(BLOCK_DOOR, BLOCK_LADDER_NORTH + 1); /* saved ids: only ever at the end */
    CHECK_EQ_INT(BLOCK_DOOR_END, BLOCK_DOOR + 15);
    CHECK_EQ_INT(BLOCK_BED, BLOCK_DOOR_END + 1); /* row 5-10: the bed's after it */
    for (b = -2; b < BLOCK_COUNT + 3; b++) {
        int door = b >= BLOCK_DOOR && b <= BLOCK_DOOR_END, k = b - BLOCK_DOOR;

        n += door;
        CHECK_EQ_INT(block_is_door(b), door);
        CHECK_EQ_INT(block_door_open(b), door && (k & 4) != 0);
        CHECK_EQ_INT(block_door_upper(b), door && (k & 8) != 0);
        CHECK_EQ_INT(block_door_shut(b), door && (k & 4) == 0);
        if (!door) {
            CHECK_EQ_INT(block_door_face(b), -1);
            continue;
        }
        CHECK_EQ_INT(block_door_other(b), BLOCK_DOOR + (k ^ 8));
        CHECK_EQ_INT(block_door_with_open(b, true), BLOCK_DOOR + (k | 4));
        CHECK_EQ_INT(block_door_with_open(b, false), BLOCK_DOOR + (k & ~4));
        /* Shut, against the side it was turned to; open, the next side round. */
        CHECK_EQ_INT(block_door_face(b), k_front[(k & 4) ? ((k & 3) + 1) & 3 : (k & 3)]);
        CHECK_EQ_INT(block_door_face(b) / 2 != block_door_face(block_door_with_open(b, !(k & 4))) / 2, 1);
        CHECK_EQ_INT(block_unturned(b), BLOCK_DOOR);
        CHECK_EQ_INT(block_solid(b) || block_opaque(b), 0);
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_Y), (k & 8) ? TILE_DOOR_TOP : TILE_DOOR_LOW);
        CHECK_EQ_INT(block_face_tile(b, FACE_NEG_X), (k & 8) ? TILE_DOOR_TOP : TILE_DOOR_LOW);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_DOOR); /* either half, open or shut */
    }
    CHECK_EQ_INT(n, 16);
    /* Turned to the player the way a chest is; a turned one stays. */
    for (i = -1; i < 5; i++) {
        float yaw = (float)i * 1.5707963f + 0.2f;

        CHECK_EQ_INT(block_turned(BLOCK_DOOR, yaw) - BLOCK_DOOR, block_turned(BLOCK_CHEST, yaw) - BLOCK_CHEST);
    }
    CHECK_EQ_INT(block_turned(BLOCK_DOOR + 2, 0.2f), BLOCK_DOOR + 2);
    /* Shut, its panel on the chest's front side: toward the player. */
    for (i = 0; i < 4; i++)
        CHECK_EQ_INT(block_face_tile(BLOCK_CHEST + i, block_door_face(BLOCK_DOOR + i)), TILE_CHEST_FRONT);
}

/* The lower half: wood, framed down the sides and along the bottom, the
 * iron handle at columns 11-12, rows 1-2; the upper: two clear windows;
 * the icon: the whole door, narrow, clear either side. */
static void door_tile(void)
{
    int x, y, clear = 0, solid = 0;

    blocktex_build(s_atlas);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            solid += (door_texel(TILE_DOOR_LOW, x, y) & 0xFF) == 0xFF;
            clear += (door_texel(TILE_DOOR_TOP, x, y) & 0xFF) == 0;
        }
    CHECK_EQ_INT(solid, BLOCKTEX_TILE * BLOCKTEX_TILE);
    CHECK_EQ_INT(clear, 40);
    CHECK_EQ_INT(door_texel(TILE_DOOR_LOW, 11, 1) >> 8, 0x96969Cu); /* the handle's light top */
    CHECK_EQ_INT(door_texel(TILE_DOOR_LOW, 12, 2) >> 8, 0x54545Au);
    CHECK_EQ_INT((door_texel(TILE_DOOR_LOW, 4, 1) >> 24) > 150, 1); /* the other side: wood */
    CHECK_EQ_INT(door_texel(TILE_DOOR_TOP, 4, 5) & 0xFF, 0);       /* the left window */
    CHECK_EQ_INT(door_texel(TILE_DOOR_TOP, 11, 5) & 0xFF, 0);      /* the right one */
    CHECK_EQ_INT(door_texel(TILE_DOOR_TOP, 8, 5) & 0xFF, 0xFF);    /* the bar between */
    CHECK_EQ_INT(door_texel(TILE_DOOR_ICON, 2, 10) & 0xFF, 0);
    CHECK_EQ_INT(door_texel(TILE_DOOR_ICON, 13, 4) & 0xFF, 0);
    CHECK_EQ_INT(door_texel(TILE_DOOR_ICON, 9, 8), door_texel(TILE_DOOR_LOW, 10, 0)); /* half size */
    CHECK_EQ_INT(door_texel(TILE_DOOR_ICON, 6, 3) & 0xFF, 0); /* a window */
    /* Red alone tells them apart: a plain board is 178-190, a line where
     * two meet 164-176, the frame 156-168. */
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 7, 8) >= 178, 1);   /* a plain board */
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 5, 8) <= 176, 1);   /* the lines */
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 10, 8) <= 176, 1);
    CHECK_EQ_INT(door_red(TILE_DOOR_TOP, 5, 10) <= 176, 1);
    CHECK_EQ_INT(door_red(TILE_DOOR_TOP, 10, 10) <= 176, 1);
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 0, 8) <= 168, 1);   /* the frame: sides */
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 15, 8) <= 168, 1);
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 7, 15) <= 168, 1);  /* the low one's bottom */
    CHECK_EQ_INT(door_red(TILE_DOOR_LOW, 7, 0) >= 178, 1);   /* but not its top */
    CHECK_EQ_INT(door_red(TILE_DOOR_TOP, 0, 10) <= 168, 1);
    CHECK_EQ_INT(door_red(TILE_DOOR_TOP, 15, 10) <= 168, 1);
    CHECK_EQ_INT(door_red(TILE_DOOR_TOP, 7, 0) <= 168, 1);   /* the top one's top */
    CHECK_EQ_INT(door_red(TILE_DOOR_TOP, 7, 15) >= 178, 1);  /* but not its bottom */
}

/* Which way one triangle of a face looks: the sign of its normal on axis. */
static float door_normal(const MeshVertex *v, int axis)
{
    float a[3] = { v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z };
    float b[3] = { v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z };
    float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };

    return n[axis];
}

static float door_at(const MeshVertex *v, int axis)
{
    return axis == 0 ? v->x : axis == 1 ? v->y : v->z;
}

/* The vertex of a block's face (mesh_face() at the origin) at the same
 * corner across (axis wide) and up as v at the origin. */
static const MeshVertex *door_corner(const MeshVertex *face, const MeshVertex *v, int wide)
{
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++)
        if (fabsf(door_at(&face[i], wide) - door_at(v, wide)) < 1e-5f && fabsf(face[i].y - v->y) < 1e-5f)
            return &face[i];
    return NULL;
}

/* A box 3/16 thick against the side block_door_face() names, each half
 * its own tile; the face toward that side and the one away the picture
 * as a block's face has it, the back mirrored, so the handle is on the
 * edge away from the hinge from both sides. */
static void door_mesh(void)
{
    MeshVertex v[MESH_DOOR_VERTS], face[MESH_FACE_VERTS];
    float uv[4];
    int b, f, i, bad = 0, handle = 0;

    for (b = BLOCK_DOOR; b <= BLOCK_DOOR_END; b++) {
        int k = (b - BLOCK_DOOR) & 3, g = block_door_face(b), axis = g / 2, wide = axis == 0 ? 2 : 0;
        int tile = block_door_upper(b) ? TILE_DOOR_TOP : TILE_DOOR_LOW;
        /* The hinge: the corner shared with where the panel stands the other way. */
        int swung = k_front[block_door_open(b) ? k : (k + 1) & 3];
        float hinge = swung % 2 == 0 ? 1.0f : 0.0f;
        float lo = g % 2 == 0 ? 1.0f - MESH_DOOR_THICK : 0.0f, hi = lo + MESH_DOOR_THICK;

        blocktex_tile_uv(tile, uv);
        CHECK_EQ_INT(mesh_door(v, 0.0f, 0.0f, 0.0f, b, false, 0.25f), MESH_DOOR_VERTS);
        for (i = 0; i < MESH_DOOR_VERTS; i++) {
            float a = door_at(&v[i], axis);

            bad += fabsf(a - lo) > 1e-5f && fabsf(a - hi) > 1e-5f;
            bad += v[i].y != 0.0f && v[i].y != 1.0f;
            bad += v[i].t != 0.25f || v[i].r != mesh_face_shade(i / MESH_FACE_VERTS);
        }
        for (f = 0; f < FACE_COUNT; f++) /* each face looks out of the box */
            bad += (door_normal(v + f * MESH_FACE_VERTS, f / 2) > 0.0f) != (f % 2 == 0);
        for (f = g & ~1; f <= (g | 1); f++) { /* the two big faces */
            const MeshVertex *s = v + f * MESH_FACE_VERTS;
            int back = f == (block_door_open(b) ? g : (g ^ 1));

            mesh_face(face, 0.0f, 0.0f, 0.0f, f, tile);
            for (i = 0; i < MESH_FACE_VERTS; i++) {
                const MeshVertex *c = door_corner(face, &s[i], wide);
                float u = (s[i].u - uv[0]) / (uv[2] - uv[0]);

                if (c == NULL) {
                    bad++;
                    continue;
                }
                bad += fabsf(s[i].v - c->v) > 1e-6f; /* the right way up */
                bad += fabsf(s[i].u - (back ? uv[0] + uv[2] - c->u : c->u)) > 1e-6f;
                if (u > 0.5f) /* the handle's side of the picture (columns 11-12) */
                    handle += fabsf(door_at(&s[i], wide) - (1.0f - hinge)) < 1e-5f ? 1 : 1000;
            }
        }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(handle, 16 * 2 * MESH_FACE_VERTS / 2);
    CHECK_EQ_INT(mesh_door(v, 0.0f, 0.0f, 0.0f, BLOCK_GLASS, false, 0.0f), 0);
    /* Held or dropped: through the middle, as a ladder is. */
    CHECK_EQ_INT(mesh_door(v, 0.0f, 0.0f, 0.0f, BLOCK_DOOR + 1, true, 0.0f), MESH_DOOR_VERTS);
    for (i = 0; i < MESH_DOOR_VERTS; i++)
        bad += fabsf(fabsf(v[i].z - 0.5f) - MESH_DOOR_THICK / 2.0f) > 1e-5f;
    CHECK_EQ_INT(mesh_block(v, 0.0f, 0.0f, 0.0f, BLOCK_DOOR + 8), MESH_DOOR_VERTS);
    for (i = 0; i < MESH_DOOR_VERTS; i++)
        bad += fabsf(fabsf(v[i].x - 0.5f) - MESH_DOOR_THICK / 2.0f) > 1e-5f;
    CHECK_EQ_INT(bad, 0);
}

/* Where ref (n vertices, t aside) is in v; -1 if not. */
static int door_find(const MeshVertex *v, int nv, const MeshVertex *ref, int n)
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

/* In a chunk: both halves' boxes, the faces behind still drawn; light
 * passes, and lights the door. */
static void door_chunk(void)
{
    static MeshVertex v[64 * MESH_FACE_VERTS];
    MeshVertex low[MESH_DOOR_VERTS], top[MESH_DOOR_VERTS];
    int faces, n, i, at, dark = 0;

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 10, 5, BLOCK_STONE);
    chunk_set(&s_c, 5, 11, 5, BLOCK_DOOR);     /* shut, its panel on +x */
    chunk_set(&s_c, 5, 12, 5, BLOCK_DOOR + 8);
    chunk_set(&s_c, 6, 11, 5, BLOCK_STONE);    /* just past the panel */
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_Y), 1);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 6, 11, 5, FACE_NEG_X), 1);
    faces = chunk_mesh_count(&s_c, k_none);
    CHECK_EQ_INT(faces, 6 + 6 + 2 * MESH_DOOR_FACES);
    n = chunk_mesh_build(&s_c, k_none, 16.0f, 32.0f, v, faces * MESH_FACE_VERTS);
    CHECK_EQ_INT(n, faces * MESH_FACE_VERTS);
    mesh_door(low, 21.0f, 11.0f, 37.0f, BLOCK_DOOR, false, 0.0f);
    mesh_door(top, 21.0f, 12.0f, 37.0f, BLOCK_DOOR + 8, false, 0.0f);
    CHECK_EQ_INT(door_find(v, n, low, MESH_DOOR_VERTS) >= 0, 1);
    CHECK_EQ_INT(door_find(v, n, top, MESH_DOOR_VERTS) >= 0, 1);
    CHECK_EQ_INT(chunk_mesh_build(&s_c, k_none, 16.0f, 32.0f, v, faces * MESH_FACE_VERTS - 1), -1);

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 60, 5, BLOCK_TORCH);
    chunk_set(&s_c, 6, 60, 5, BLOCK_DOOR + 2);
    chunk_set(&s_c, 6, 61, 5, BLOCK_DOOR + 10);
    CHECK_EQ_INT(light_build(&s_c, k_none, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(6, 60, 5), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_level(7, 60, 5), LIGHT_TORCH - 2); /* through the door's cell */
    faces = chunk_mesh_count(&s_c, k_none);
    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS);
    mesh_door(low, 6.0f, 60.0f, 5.0f, BLOCK_DOOR + 2, false, 0.0f);
    at = door_find(v, n, low, MESH_DOOR_VERTS);
    CHECK_EQ_INT(at >= 0, 1);
    for (i = 0; at >= 0 && i < MESH_DOOR_VERTS; i++)
        dark += !(v[at + i].t > 0.0f);
    CHECK_EQ_INT(dark, 0);
}

/* 2 wide, 3 high of planks: 3 doors, the last recipe; 4.5 s by hand,
 * quicker with an axe, no tool needed; 10 s in a furnace. */
static void door_recipe(void)
{
    int g[CRAFT_CELLS], i, c, b, bad = 0;
    const Recipe *r = NULL;

    for (c = 0; c < 2; c++) { /* on the left or on the right */
        for (i = 0; i < CRAFT_CELLS; i++)
            g[i] = i % CRAFT_SIDE == 2 - 2 * c ? BLOCK_AIR : BLOCK_PLANKS;
        r = recipe_match(g);
        CHECK_EQ_INT(r != NULL && r->out == BLOCK_DOOR && r->n == 3, 1);
    }
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 9) /* row 6-07's 16 upgrades come last */ == r, 1); /* the bed's, row 6-03's and 7-10's after it: no index moves */
    for (i = 0; i < CRAFT_CELLS; i++) /* 3 wide, 2 high: not a door */
        g[i] = i < 6 ? BLOCK_PLANKS : BLOCK_AIR;
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_DOOR, 1);
    for (i = 0; i < CRAFT_CELLS; i++)
        g[i] = i % CRAFT_SIDE == 2 ? BLOCK_AIR : BLOCK_PLANKS;
    g[3] = ITEM_STICK;
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_DOOR, 1);

    for (b = BLOCK_DOOR; b <= BLOCK_DOOR_END; b++) {
        bad += mine_time(b) != 4.5f;
        bad += tool_wants(b) != TOOL_AXE;
        bad += tool_needed(b) || !tool_harvests(b, BLOCK_AIR);
        bad += !(mine_time_with(b, ITEM_WOOD_AXE) < mine_time(b));
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_DOOR), 10000);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_LADDER), 15000);
}

void test_door(void)
{
    door_ids();
    door_tile();
    door_mesh();
    door_chunk();
    door_recipe();
}
