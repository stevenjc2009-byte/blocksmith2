#include <stdlib.h>

#include "biome.h"
#include "block.h"
#include "blocktex.h"
#include "mesh.h"
#include "rail.h"
#include "shape_mesh.h"

/* The four corners of each face, offsets from the block's low corner, in
 * the order bottom-left, bottom-right, top-right, top-left as seen from
 * outside the block. For side faces "up" is +y; the top face is seen from
 * above with -z up, the bottom face from below with +z up. */
static const signed char k_corners[FACE_COUNT][4][3] = {
    { { 1, 0, 1 }, { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 } }, /* +x */
    { { 0, 0, 0 }, { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 } }, /* -x */
    { { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 }, { 0, 1, 0 } }, /* +y, top */
    { { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } }, /* -y, bottom */
    { { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } }, /* +z */
    { { 1, 0, 0 }, { 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 } }, /* -z */
};

static const float k_shade[FACE_COUNT] = { 0.8f, 0.8f, 1.0f, 0.5f, 0.6f, 0.6f };

/* Corner shadow levels 0 to MESH_AO_OPEN: 0.6 up to 1.0 in even steps. */
static const float k_ao[MESH_AO_OPEN + 1] = { 0.6f, 0.6f + 0.4f / 3.0f, 0.6f + 0.8f / 3.0f, 1.0f };

/* Two triangles, both counter-clockwise: corners 0 1 2 and 0 2 3 (cut
 * along 0-2), or 1 2 3 and 1 3 0 (cut along 1-3). */
static const unsigned char k_order[2][MESH_FACE_VERTS] = { { 0, 1, 2, 0, 2, 3 }, { 1, 2, 3, 1, 3, 0 } };

static const unsigned char k_open[4] = { MESH_AO_OPEN, MESH_AO_OPEN, MESH_AO_OPEN, MESH_AO_OPEN };

float mesh_face_shade(int face)
{
    return (face >= 0 && face < FACE_COUNT) ? k_shade[face] : 0.0f;
}

float mesh_ao_scale(int level)
{
    return (level >= 0 && level <= MESH_AO_OPEN) ? k_ao[level] : 1.0f;
}

const signed char *mesh_face_corner(int face, int corner)
{
    if (face < 0 || face >= FACE_COUNT || corner < 0 || corner > 3)
        return k_corners[0][0];
    return k_corners[face][corner];
}

void mesh_face_lit(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z,
                   int face, int tile, const unsigned char ao[4], const float lit[4])
{
    float uv[4], shade = k_shade[face];
    const unsigned char *order = k_order[abs(ao[0] - ao[2]) > abs(ao[1] - ao[3])];
    int i;

    blocktex_tile_uv(tile, uv);
    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = order[i];
        const signed char *p = k_corners[face][c];
        MeshVertex *v = &out[i];

        v->x = x + p[0];
        v->y = y + p[1];
        v->z = z + p[2];
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0]; /* right corners get the right edge */
        v->v = (c >= 2) ? uv[3] : uv[1];           /* top corners get the top edge */
        v->r = v->g = v->b = shade * mesh_ao_scale(ao[c]);
        v->t = lit[c];
    }
}

void mesh_face_ao(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z,
                  int face, int tile, const unsigned char ao[4])
{
    static const float k_dark[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

    mesh_face_lit(out, x, y, z, face, tile, ao, k_dark);
}

/* One face of a torch: the cube face's corners pulled in to the stick. */
static void torch_face(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z, int face,
                       const float uv[4])
{
    const float cx = x + 0.5f, cz = z + 0.5f;
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = k_order[0][i];
        const signed char *p = k_corners[face][c];
        MeshVertex *v = &out[i];

        v->x = cx + (p[0] ? MESH_TORCH_HALF : -MESH_TORCH_HALF);
        v->y = y + (p[1] ? MESH_TORCH_HEIGHT : 0.0f);
        v->z = cz + (p[2] ? MESH_TORCH_HALF : -MESH_TORCH_HALF);
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
        v->v = (c >= 2) ? uv[3] : uv[1];
        v->r = v->g = v->b = k_shade[face];
        v->t = 1.0f;
    }
}

int mesh_torch(MeshVertex out[MESH_TORCH_VERTS], float x, float y, float z)
{
    static const unsigned char k_faces[MESH_TORCH_FACES] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Y,
                                                             FACE_POS_Z, FACE_NEG_Z };
    float side[4], top[4];
    int k;

    blocktex_sub_uv(TILE_TORCH, BLOCKTEX_TORCH_X0, BLOCKTEX_TORCH_Y0, BLOCKTEX_TORCH_X1,
                    BLOCKTEX_TORCH_Y1, side);
    blocktex_sub_uv(TILE_TORCH, BLOCKTEX_TORCH_X0, BLOCKTEX_TORCH_Y0, BLOCKTEX_TORCH_X1,
                    BLOCKTEX_TORCH_FLAME_Y1, top);
    for (k = 0; k < MESH_TORCH_FACES; k++)
        torch_face(out + k * MESH_FACE_VERTS, x, y, z, k_faces[k],
                   k_faces[k] == FACE_POS_Y ? top : side);
    return MESH_TORCH_VERTS;
}

int mesh_plant(MeshVertex out[MESH_PLANT_VERTS], float x, float y, float z, int tile, float t)
{
    /* The bottom-left and bottom-right corner (offsets in x, z) of each of the
     * four quads, as seen from the front; the back sides run the other way. */
    static const signed char k_quad[MESH_PLANT_FACES][4] = {
        { 0, 0, 1, 1 }, { 1, 1, 0, 0 }, { 0, 1, 1, 0 }, { 1, 0, 0, 1 },
    };
    float uv[4];
    int q, i;

    blocktex_tile_uv(tile, uv);
    for (q = 0; q < MESH_PLANT_FACES; q++)
        for (i = 0; i < MESH_FACE_VERTS; i++) {
            int c = k_order[0][i]; /* 0 bl, 1 br, 2 tr, 3 tl */
            int right = c == 1 || c == 2;
            MeshVertex *v = &out[q * MESH_FACE_VERTS + i];

            v->x = x + (float)k_quad[q][right ? 2 : 0];
            v->y = y + (c >= 2 ? 1.0f : 0.0f);
            v->z = z + (float)k_quad[q][right ? 3 : 1];
            v->u = right ? uv[2] : uv[0];
            v->v = (c >= 2) ? uv[3] : uv[1];
            v->r = v->g = v->b = MESH_PLANT_SHADE;
            v->t = t;
        }
    return MESH_PLANT_VERTS;
}

static int panel(MeshVertex *out, float x, float y, float z, int f, float gap, float t, int tile)
{
    int axis, side, i;
    float uv[4], at;

    if (f < 0)
        return 0;
    axis = f / 2;                          /* FACE_* pairs: 0 x, 2 z */
    at = (f % 2 == 0) ? gap : 1.0f - gap; /* facing +x: the wall is at x 0 */
    blocktex_tile_uv(tile, uv);
    for (side = 0; side < MESH_LADDER_FACES; side++) {
        int face = side == 0 ? f : (f ^ 1); /* the front, then the back (the other of its pair) */

        for (i = 0; i < MESH_FACE_VERTS; i++) {
            int c = k_order[0][i];
            const signed char *p = k_corners[face][c];
            MeshVertex *v = &out[side * MESH_FACE_VERTS + i];
            float q[3] = { (float)p[0], (float)p[1], (float)p[2] };

            q[axis] = at;
            v->x = x + q[0];
            v->y = y + q[1];
            v->z = z + q[2];
            v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
            v->v = (c >= 2) ? uv[3] : uv[1];
            v->r = v->g = v->b = k_shade[face];
            v->t = t;
        }
    }
    return MESH_LADDER_VERTS;
}

int mesh_ladder(MeshVertex out[MESH_LADDER_VERTS], float x, float y, float z, int block, float gap, float t)
{
    return panel(out, x, y, z, block_ladder_face(block), gap, t, TILE_LADDER);
}

int mesh_vine(MeshVertex out[MESH_VINE_VERTS], float x, float y, float z, int walls, float t)
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int i, n = 0;
    for (i = 0; i < 4; i++)
        if (walls & (1 << k_sides[i])) /* facing out of the wall: the other of its pair */
            n += panel(out + n, x, y, z, k_sides[i] ^ 1, MESH_LADDER_GAP, t, TILE_VINE);
    return n;
}

/* How far across its tile (0 to 1, left to right seen from outside) and
 * how far up the point q of a face lies: the whole-face layout of
 * k_corners, for a face of any size. */
static void door_uv(int face, const float q[3], float *u, float *v)
{
    switch (face) {
    case FACE_POS_X: *u = 1.0f - q[2]; *v = q[1]; break;
    case FACE_NEG_X: *u = q[2];        *v = q[1]; break;
    case FACE_POS_Z: *u = q[0];        *v = q[1]; break;
    case FACE_NEG_Z: *u = 1.0f - q[0]; *v = q[1]; break;
    case FACE_POS_Y: *u = q[0];        *v = 1.0f - q[2]; break;
    default:         *u = q[0];        *v = q[2]; break; /* the bottom */
    }
}

int mesh_door(MeshVertex out[MESH_DOOR_VERTS], float x, float y, float z, int block, bool middle,
              float t)
{
    int g = block_door_face(block), axis, back, face, i, k;
    float lo[3] = { 0.0f, 0.0f, 0.0f }, hi[3] = { 1.0f, 1.0f, 1.0f }, uv[4];

    if (g < 0)
        return 0;
    axis = g / 2; /* FACE_* pairs: 0 x, 2 z */
    if (middle) {
        lo[axis] = 0.5f - MESH_DOOR_THICK / 2.0f;
        hi[axis] = 0.5f + MESH_DOOR_THICK / 2.0f;
    } else if (g % 2 == 0) {
        lo[axis] = 1.0f - MESH_DOOR_THICK; /* against its +x or +z side */
    } else {
        hi[axis] = MESH_DOOR_THICK;
    }
    /* The back: shut, the face away from the player who put it down; the
     * swing open turns that face to the panel's side. */
    back = block_door_open(block) ? g : (g ^ 1);
    blocktex_tile_uv(block_door_upper(block) ? TILE_DOOR_TOP : TILE_DOOR_LOW, uv);
    for (face = 0; face < FACE_COUNT; face++)
        for (i = 0; i < MESH_FACE_VERTS; i++) {
            int c = k_order[0][i];
            const signed char *p = k_corners[face][c];
            MeshVertex *v = &out[face * MESH_FACE_VERTS + i];
            float q[3], fu, fv;

            for (k = 0; k < 3; k++)
                q[k] = lo[k] + (float)p[k] * (hi[k] - lo[k]);
            door_uv(face, q, &fu, &fv);
            if (face == back)
                fu = 1.0f - fu;
            v->x = x + q[0];
            v->y = y + q[1];
            v->z = z + q[2];
            v->u = uv[0] + (uv[2] - uv[0]) * fu;
            v->v = uv[1] + (uv[3] - uv[1]) * fv;
            v->r = v->g = v->b = k_shade[face];
            v->t = t;
        }
    return MESH_DOOR_VERTS;
}

/* How far (0 to 1) the point q lies across its cell the way side f
 * looks (one of the four sides). */
static float along(int f, const float q[3])
{
    switch (f) {
    case FACE_POS_X: return q[0];
    case FACE_NEG_X: return 1.0f - q[0];
    case FACE_POS_Z: return q[2];
    default:         return 1.0f - q[2]; /* FACE_NEG_Z */
    }
}

int mesh_bed(MeshVertex out[MESH_BED_VERTS], float x, float y, float z, int block, float t)
{
    int f = block_bed_face(block), h, r, face, i, k;
    float uv[4];

    if (f < 0)
        return 0;
    /* The way to its head end, and that turned a quarter clockwise seen
     * from above: the top tile's up and its right. */
    h = block_bed_head(block) ? (f ^ 1) : f;
    r = h == FACE_POS_X ? FACE_POS_Z : h == FACE_POS_Z ? FACE_NEG_X : h == FACE_NEG_X ? FACE_NEG_Z : FACE_POS_X;
    for (face = 0; face < FACE_COUNT; face++) {
        blocktex_tile_uv(block_face_tile(block, face), uv);
        for (i = 0; i < MESH_FACE_VERTS; i++) {
            int c = k_order[0][i];
            const signed char *p = k_corners[face][c];
            MeshVertex *v = &out[face * MESH_FACE_VERTS + i];
            float q[3], fu, fv;

            for (k = 0; k < 3; k++)
                q[k] = (float)p[k];
            q[1] *= MESH_BED_HIGH;
            if (face == FACE_POS_Y) {
                fu = along(r, q);
                fv = along(h, q);
            } else {
                door_uv(face, q, &fu, &fv);
            }
            v->x = x + q[0];
            v->y = y + q[1];
            v->z = z + q[2];
            v->u = uv[0] + (uv[2] - uv[0]) * fu;
            v->v = uv[1] + (uv[3] - uv[1]) * fv;
            v->r = v->g = v->b = k_shade[face];
            v->t = t;
        }
    }
    return MESH_BED_VERTS;
}

int mesh_rail(MeshVertex out[MESH_RAIL_VERTS], float x, float y, float z, int block, float t)
{
    /* The way the tile's top edge points, by shape (rail.h): along a
     * straight rail; for a corner, the one whose opposite and quarter
     * clockwise are its two ends (the tile's curve joins its bottom and
     * right edges); up an ascending rail's slope. */
    static const signed char k_up[RAIL_SHAPES] = {
        FACE_NEG_Z, FACE_POS_X, FACE_NEG_Z, FACE_POS_X, FACE_POS_Z, FACE_NEG_X,
        FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z,
    };
    static const signed char k_face[MESH_RAIL_FACES] = { FACE_POS_Y, FACE_NEG_Y };
    int h, r, j, i, k;
    bool climbs, pad = block == BLOCK_LILY_PAD; /* BLK-21: the same flat quad, level */
    float uv[4];

    if (!block_is_rail(block) && !pad)
        return 0;
    h = pad ? FACE_NEG_Z : k_up[block - BLOCK_RAIL];
    r = h == FACE_POS_X ? FACE_POS_Z : h == FACE_POS_Z ? FACE_NEG_X : h == FACE_NEG_X ? FACE_NEG_Z : FACE_POS_X;
    climbs = !pad && rail_rise(block) >= 0;
    blocktex_tile_uv(block_face_tile(block, FACE_POS_Y), uv);
    for (j = 0; j < MESH_RAIL_FACES; j++) {
        int face = k_face[j];

        for (i = 0; i < MESH_FACE_VERTS; i++) {
            const signed char *p = k_corners[face][k_order[0][i]];
            MeshVertex *v = &out[j * MESH_FACE_VERTS + i];
            float q[3], fu, fv;

            for (k = 0; k < 3; k++)
                q[k] = (float)p[k];
            fu = along(r, q);
            fv = along(h, q);
            q[1] = MESH_RAIL_HIGH + (climbs ? fv : 0.0f);
            v->x = x + q[0];
            v->y = y + q[1];
            v->z = z + q[2];
            v->u = uv[0] + (uv[2] - uv[0]) * fu;
            v->v = uv[1] + (uv[3] - uv[1]) * fv;
            v->r = v->g = v->b = k_shade[face];
            v->t = t;
        }
    }
    return MESH_RAIL_VERTS;
}

void mesh_face(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z,
               int face, int tile)
{
    mesh_face_ao(out, x, y, z, face, tile, k_open);
}

int mesh_block(MeshVertex *out, float x, float y, float z, int block)
{
    int face;

    if (block_face_tile(block, 0) < 0)
        return 0;
    if (block == BLOCK_TORCH)
        return mesh_torch(out, x, y, z);
    if (block == BLOCK_LANTERN) /* blk- */
        return mesh_lantern(out, x, y, z);
    if (block_is_plant(block) || block == BLOCK_COBWEB) /* itm-: crossed quads too */
        return mesh_plant(out, x, y, z, block_face_tile(block, 0), 0.0f);
    if (block_is_ladder(block)) /* row 5-10 */
        return mesh_ladder(out, x, y, z, block, 0.5f, 0.0f);
    if (block == BLOCK_VINE) return mesh_vine(out, x, y, z, 1 << FACE_NEG_X, 0.0f); /* BLK-20: held */
    if (block_is_door(block)) /* row 5-10 */
        return mesh_door(out, x, y, z, block, true, 0.0f);
    if (block_is_cocoa(block)) /* dye- */
        return mesh_cocoa(out, x, y, z, block, true, 0.0f);
    if (block_is_bed(block))
        return mesh_bed(out, x, y, z, block, 0.0f);
    if (block_is_rail(block) || block == BLOCK_LILY_PAD) /* row 6-06; BLK-21 */
        return mesh_rail(out, x, y, z, block, 0.0f);
    if (shape_kind(block) != SHAPE_NONE) /* shp- */
        return shape_mesh_item(out, x, y, z, block);
    for (face = 0; face < FACE_COUNT; face++)
        mesh_face(out + face * MESH_FACE_VERTS, x, y, z, face,
                  block_face_tile(block, face));
    if (block == BLOCK_GRASS) { /* the plains tint on its top (row 4-02), as in a plains chunk */
        MeshVertex *top = out + FACE_POS_Y * MESH_FACE_VERTS;
        float rgb[3];
        int i;

        biome_grass_rgb(BIOME_PLAINS, rgb);
        for (i = 0; i < MESH_FACE_VERTS; i++) {
            top[i].r *= rgb[0];
            top[i].g *= rgb[1];
            top[i].b *= rgb[2];
        }
    }
    return MESH_BLOCK_VERTS;
}
