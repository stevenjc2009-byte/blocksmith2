#include "shape_mesh.h"

#include <stddef.h>

#include "block.h"
#include "blocktex.h"
#include "circ.h"
#include "deco.h"
#include "chunk_state.h"
#include "piston.h"
#include "shape_face.h"
#include "snow.h"

/* shp-: the shaped blocks' triangles (shape_mesh.h). */

_Static_assert(MESH_ITEM_VERTS >= SHAPE_ITEM_BOXES * MESH_BLOCK_VERTS, "a held shaped block fits");

/* Two triangles of a face's corners (mesh.c's first order). */
static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* How far across its tile (0 to 1, left to right seen from outside) and up
 * it the point q (cell coordinates) of a face lies: mesh.c's door_uv(),
 * so a part shows the piece of the tile a whole block would there. */
static void tile_at(int face, const float q[3], float *u, float *v)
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

float shape_mesh_rest_y(const Chunk *c, int x, int y, int z)
{
    if (y <= 0 || y > WORLD_HEIGHT)
        return (float)y;
    return (float)y - 1.0f + shape_rest_top(c->blocks[y - 1][z][x], chunk_state(c, x, y - 1, z));
}

/* Does face f of box b lie on its cell's side? */
static bool on_side(const ShapeBox *b, int f)
{
    int axis = f / 2 == 0 ? 0 : f / 2 == 1 ? 1 : 2;

    return f % 2 == 0 ? b->hi[axis] >= 1.0f : b->lo[axis] <= 0.0f;
}

/* Write or count the faces of n boxes. */
static int faces(MeshVertex *out, float x, float y, float z, int block, int state, const ShapeBox *b, int n,
                 int hide, float t, const float tint[3])
{
    int k, f, i, j, m = 0;

    for (k = 0; k < n; k++)
        for (f = 0; f < FACE_COUNT; f++) {
            float uv[4], shade;

            if ((hide & (1 << f)) && on_side(&b[k], f))
                continue;
            if (out == NULL) {
                m += MESH_FACE_VERTS;
                continue;
            }
            blocktex_tile_uv(piston_is_head(block) ? piston_tile(block, state, f) : block_face_tile(block, f), uv);
            shade = mesh_face_shade(f);
            for (i = 0; i < MESH_FACE_VERTS; i++) {
                const signed char *p = mesh_face_corner(f, k_order[i]);
                MeshVertex *v = &out[m++];
                float q[3], fu, fv;

                for (j = 0; j < 3; j++)
                    q[j] = p[j] ? b[k].hi[j] : b[k].lo[j];
                tile_at(f, q, &fu, &fv);
                v->x = x + q[0];
                v->y = y + q[1];
                v->z = z + q[2];
                v->u = uv[0] + (uv[2] - uv[0]) * fu;
                v->v = uv[1] + (uv[3] - uv[1]) * fv;
                v->r = shade * tint[0]; /* circ-: lit or not; BUILD-4: a banner's dye */
                v->g = shade * tint[1];
                v->b = shade * tint[2];
                v->t = t;
            }
        }
    return m;
}

/* The chunk holding local (*x, *z), each at most one step outside c: c,
 * or the neighbour there (NULL when it is missing), *x and *z made its. */
static const Chunk *chunk_at(const Chunk *c, const Chunk *const nb[NB_COUNT], int *x, int *z)
{
    static const signed char k_nb[3][3] = {
        { NB_NEG_X_NEG_Z, NB_NEG_Z, NB_POS_X_NEG_Z },
        { NB_NEG_X, -1, NB_POS_X },
        { NB_NEG_X_POS_Z, NB_POS_Z, NB_POS_X_POS_Z },
    };
    int dx = *x < 0 ? -1 : *x >= CHUNK_SIZE ? 1 : 0, dz = *z < 0 ? -1 : *z >= CHUNK_SIZE ? 1 : 0;

    if (dx == 0 && dz == 0)
        return c;
    *x -= dx * CHUNK_SIZE;
    *z -= dz * CHUNK_SIZE;
    return nb ? nb[k_nb[dz + 1][dx + 1]] : NULL;
}

/* The block at local (x, y, z), x and z at most one step outside the
 * chunk: from the neighbour there, air when it is missing. */
static int block_at(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int y, int z)
{
    if (y < 0)
        return BLOCK_STONE;
    if (y >= WORLD_HEIGHT)
        return BLOCK_AIR;
    c = chunk_at(c, nb, &x, &z);
    return c ? c->blocks[y][z][x] : BLOCK_AIR;
}

/* WORLD-3: the sides of the snow layer at local (x, y, z) a layer beside
 * it at least as tall hides (snow_layer_hide()). */
static int layer_hide(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int y, int z, int state)
{
    int nb_block[FACE_COUNT] = { 0 }, nb_state[FACE_COUNT] = { 0 }, f;

    for (f = 0; f < FACE_COUNT; f++) {
        int lx = x + block_face_dx(f), lz = z + block_face_dz(f);
        const Chunk *o;

        if (f == FACE_POS_Y || f == FACE_NEG_Y)
            continue;
        o = chunk_at(c, nb, &lx, &lz);
        nb_block[f] = o ? o->blocks[y][lz][lx] : BLOCK_AIR;
        nb_state[f] = o ? chunk_state(o, lx, y, lz) : 0;
    }
    return snow_layer_hide(state, nb_block, nb_state);
}

int shape_mesh_cell(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int y, int z, int hide,
                    MeshVertex *out, float ox, float oz, float t)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    int block = c->blocks[y][z][x], state = chunk_state(c, x, y, z), links = 0, n, k;
    int kind = shape_kind(block);
    float tint[3], lit = circ_tint(block, state);

    if (kind == SHAPE_FENCE || kind == SHAPE_PANE || block == BLOCK_RED_DUST) { /* circ-: dust joins */
        int around[FACE_COUNT] = { block_at(c, nb, x + 1, y, z), block_at(c, nb, x - 1, y, z),
                                   block_at(c, nb, x, y + 1, z), block_at(c, nb, x, y - 1, z),
                                   block_at(c, nb, x, y, z + 1), block_at(c, nb, x, y, z - 1) };

        links = shape_links(block, state, around);
    }
    if (kind == SHAPE_LAYER)
        hide |= layer_hide(c, nb, x, y, z, state);
    n = shape_parts(block, state, links, b);
    deco_tint(block, state, tint);
    for (k = 0; k < 3; k++)
        tint[k] *= lit;
    return faces(out, ox + (float)x, (float)y, oz + (float)z, block, state, b, n, hide, t, tint);
}

int shape_mesh_item(MeshVertex *out, float x, float y, float z, int block)
{
    static const float k_white[3] = { 1.0f, 1.0f, 1.0f };
    ShapeBox b[SHAPE_ITEM_BOXES];
    int n = shape_item(block, b);

    return faces(out, x, y, z, block, 0, b, n, 0, 0.0f, k_white);
}

int shape_mesh_hide(const uint8_t *p, const int step[FACE_COUNT], int opaque)
{
    int f, hide = 0;

    for (f = 0; f < FACE_COUNT; f++)
        hide |= (p[step[f]] == opaque) << f;
    return hide;
}
