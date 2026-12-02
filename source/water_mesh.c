#include <stddef.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "blocktex.h"
#include "light.h"
#include "light_sky.h"
#include "chunk_state.h"
#include "shape.h"
#include "shape_face.h"
#include "water.h"
#include "water_look.h"
#include "water_mesh.h"

/* What a cell is to a water face beside it (water_mesh.h): open, solid or
 * water, water being K_WATER plus its level (water_level(): K_WATER a
 * source, then flowing levels 1 to 7, K_FALL falling). */
enum { K_OPEN, K_SOLID, K_SHAPED, K_WATER, /* fxs-: K_SHAPED, a shaped block (shape_face_full()) */ K_FALL = K_WATER + WATER_FALLING, K_KINDS };

/* The cells the water looks at, judged once: local x and z from -1 to
 * CHUNK_SIZE (past the chunk: the four sides and, for the corners' heights,
 * the four corners), y from -1 to WORLD_HEIGHT, at
 * s_kind[y + 1][z + 1][x + 1]. */
#define PAD (CHUNK_SIZE + 2)

static uint8_t s_kind[WORLD_HEIGHT + 2][PAD][PAD];
static uint8_t s_kind_of[256]; /* K_* of every byte */
static float s_height_of[K_KINDS]; /* water_height() of each water kind */
static float s_tint[BIOME_COUNT][3]; /* biome_water_rgb() of every biome (row 4-02) */
static bool s_tables;
static bool s_flowing; /* fill_kinds() met flowing or falling water */
/* The whole tile and a lowered side's rows, of still water's tile (T_STILL)
 * and of flowing water's (T_FLOW, overnight 11-30: water). */
enum { T_STILL, T_FLOW, T_COUNT };
static float s_full[T_COUNT][4], s_low[T_COUNT][4];
static const int k_tiles[T_COUNT] = { TILE_WATER, TILE_WATER_FLOW };

/* One step out of each face (FACE_* order) in s_kind. */
static const int k_pad_step[FACE_COUNT] = { 1, -1, PAD * PAD, -PAD * PAD, PAD, -PAD };

/* Triangles 0 1 2 and 0 2 3 of a face's corners. */
static const unsigned char k_tri[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };

/* The kind of local cell (x, y, z) of neighbour o (K_OPEN if missing). */
static uint8_t kind_in(const Chunk *o, int x, int y, int z)
{
    return o ? s_kind_of[o->blocks[y][z][x]] : K_OPEN;
}

/* fxs-: does the shaped block one step out of face f of local cell
 * (x, y, z) fill the face it turns to the water (shape_face_full())? */
static bool shaped_hides(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int y, int z, int f)
{
    int ox = x + block_face_dx(f), oy = y + (f == FACE_POS_Y) - (f == FACE_NEG_Y), oz = z + block_face_dz(f);

    if (ox < 0 || ox >= CHUNK_SIZE || oz < 0 || oz >= CHUNK_SIZE) {
        c = nb == NULL ? NULL : nb[ox < 0 ? NB_NEG_X : ox >= CHUNK_SIZE ? NB_POS_X : oz < 0 ? NB_NEG_Z : NB_POS_Z];
        ox = (ox + CHUNK_SIZE) % CHUNK_SIZE;
        oz = (oz + CHUNK_SIZE) % CHUNK_SIZE;
    }
    return c != NULL && shape_face_full(c->blocks[oy][oz][ox], chunk_state(c, ox, oy, oz), f ^ 1);
}

/* Judge rows ylo to yhi of s_kind (-1 <= ylo, yhi <= WORLD_HEIGHT). */
static void fill_kinds(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi)
{
    const Chunk *px = nb ? nb[NB_POS_X] : NULL, *nx = nb ? nb[NB_NEG_X] : NULL;
    const Chunk *pz = nb ? nb[NB_POS_Z] : NULL, *nz = nb ? nb[NB_NEG_Z] : NULL;
    const Chunk *pp = nb ? nb[NB_POS_X_POS_Z] : NULL, *np = nb ? nb[NB_NEG_X_POS_Z] : NULL;
    const Chunk *pn = nb ? nb[NB_POS_X_NEG_Z] : NULL, *nn = nb ? nb[NB_NEG_X_NEG_Z] : NULL;
    int i, x, y, z;

    if (!s_tables) {
        for (i = 0; i < 256; i++)
            s_kind_of[i] = block_is_water(i) ? K_WATER + water_level(i)
                           : shape_kind(i) != SHAPE_NONE ? K_SHAPED /* fxs- */
                           : block_solid(i)  ? K_SOLID
                                             : K_OPEN;
        for (i = K_WATER; i < K_KINDS; i++)
            s_height_of[i] = water_height(water_block(i - K_WATER));
        for (i = 0; i < BIOME_COUNT; i++)
            biome_water_rgb(i, s_tint[i]);
        s_tables = true;
    }
    s_flowing = false;
    for (y = ylo; y <= yhi; y++) {
        uint8_t (*row)[PAD] = s_kind[y + 1];

        if (y < 0 || y >= WORLD_HEIGHT) {
            memset(row, y < 0 ? K_SOLID : K_OPEN, sizeof s_kind[0]); /* under: solid; over: open */
            continue;
        }
        s_flowing |= water_row_flowing(c->blocks[y][0], (int)sizeof c->blocks[y]);
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                row[z + 1][x + 1] = s_kind_of[c->blocks[y][z][x]];
        for (i = 0; i < CHUNK_SIZE; i++) {
            row[i + 1][PAD - 1] = kind_in(px, 0, y, i);
            row[i + 1][0] = kind_in(nx, CHUNK_SIZE - 1, y, i);
            row[PAD - 1][i + 1] = kind_in(pz, i, y, 0);
            row[0][i + 1] = kind_in(nz, i, y, CHUNK_SIZE - 1);
        }
        row[PAD - 1][PAD - 1] = kind_in(pp, 0, y, 0);
        row[PAD - 1][0] = kind_in(np, CHUNK_SIZE - 1, y, 0);
        row[0][PAD - 1] = kind_in(pn, 0, y, CHUNK_SIZE - 1);
        row[0][0] = kind_in(nn, CHUNK_SIZE - 1, y, CHUNK_SIZE - 1);
        for (i = 0; i < PAD && !s_flowing; i++) /* the rim, from the neighbours */
            s_flowing = row[0][i] > K_WATER || row[PAD - 1][i] > K_WATER ||
                        row[i][0] > K_WATER || row[i][PAD - 1] > K_WATER;
    }
}

/* Row 4-04: the height up layer y of top corner (X, Z) (local, 0 to
 * CHUNK_SIZE) of a water cell beside it with no water above (water_mesh.h),
 * from the four cells round the corner, in the same order in every chunk
 * so next-door chunks get the very same number. */
static float corner_height(int y, int X, int Z)
{
    static const int k_round[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
    float sum = 0.0f;
    int i, n = 0;
    bool still = true, topped = false;

    for (i = 0; i < 4; i++) {
        int k = s_kind[y + 1][Z + k_round[i][1]][X + k_round[i][0]];
        int up = s_kind[y + 2][Z + k_round[i][1]][X + k_round[i][0]];

        if (up >= K_WATER) {
            still &= up == K_WATER;
            topped |= k >= K_WATER;
        }
        if (k >= K_WATER) {
            still &= k == K_WATER;
            sum += s_height_of[k];
            n++;
        }
    }
    if (still)
        return WATER_TOP; /* only still water round it: as row 4-01 */
    return topped ? 1.0f : sum / (float)n;
}

/* The layers [*lo, *hi) holding any water; false if none. */
static bool water_layers(const Chunk *c, int *lo, int *hi)
{
    int y;

    for (y = 0; y < WORLD_HEIGHT && !water_row_has(c->blocks[y][0], (int)sizeof c->blocks[y]); y++)
        ;
    if (y == WORLD_HEIGHT)
        return false;
    *lo = y;
    for (y = WORLD_HEIGHT; !water_row_has(c->blocks[y - 1][0], (int)sizeof c->blocks[y - 1]); y--)
        ;
    *hi = y;
    return true;
}

/* The four corners (OPT-12) of one face of the water cell at local
 * (x, y, z), its top corners h[dx + 2 * dz] high (dx, dz 0 or 1 across the
 * cell). A lowered side (low: a
 * side of a cell with no water above) shows the tile's rows up to each top
 * corner's height, so the ripples are not squeezed. Its colours are the
 * face's shade times its column's biome water colour (rgb).
 * Overnight 11-30: water. Which tile (tex, T_*): a top running way dir
 * (water_look.h) shows flowing water's turned that way; WATER_DIR_NONE
 * shows the tile upright. */
static void put_face(MeshVertex out[MESH_QUAD_VERTS], float ox, float oz, int x, int y, int z, int f,
                     const float h[4], int tex, int dir, bool low, float t, const float rgb[3])
{
    const float *full = s_full[tex], *uv = low ? s_low[tex] : full;
    float shade = mesh_face_shade(f), r = shade * rgb[0], g = shade * rgb[1], b = shade * rgb[2];
    int c;

    for (c = 0; c < MESH_QUAD_VERTS; c++) {
        const signed char *p = mesh_face_corner(f, c);
        float hc = h[p[0] + 2 * p[2]];
        MeshVertex *v = &out[c];

        v->x = ox + (float)x + (float)p[0];
        v->y = (float)y + (p[1] ? hc : 0.0f);
        v->z = oz + (float)z + (float)p[2];
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
        if (c < 2)
            v->v = uv[1];
        else if (!low || hc == WATER_TOP)
            v->v = uv[3];
        else
            v->v = full[3] - (1.0f - hc) * ((float)BLOCKTEX_TILE / (float)BLOCKTEX_HEIGHT);
        if (dir != WATER_DIR_NONE) {
            float tv[2];

            water_top_uv(dir, p[0], p[2], full, tv);
            v->u = tv[0];
            v->v = tv[1];
        }
        v->r = r;
        v->g = g;
        v->b = b;
        v->t = t;
    }
}

/* OPT-12: face number n of the mesh from its corners: packed (its four,
 * from the chunk's own corner) or its two triangles. */
static void write_face(const MeshVertex q[MESH_QUAD_VERTS], int n, void *out, bool packed)
{
    int i;

    if (packed) {
        mesh_pack_face(q, (PackedVertex *)out + n * MESH_QUAD_VERTS);
        return;
    }
    for (i = 0; i < MESH_FACE_VERTS; i++)
        ((MeshVertex *)out)[n * MESH_FACE_VERTS + i] = q[k_tri[i]];
}

/* The heights of the top corners of the water cell at local (x, y, z)
 * (put_face()): a cell with water above fills its cell; with no flowing
 * water near, still water is WATER_TOP high (row 4-01); else each corner
 * from the cells round it (corner_height()). */
static void cell_heights(int y, int x, int z, bool topped, float h[4])
{
    int i;

    for (i = 0; i < 4; i++)
        h[i] = topped ? 1.0f : !s_flowing ? WATER_TOP : corner_height(y, x + (i & 1), z + (i >> 1));
}

/* Overnight 11-30: water. Which tile face f of a water cell of kind k
 * shows, its top running way dir: a top that runs, and the sides of
 * flowing and falling water, flowing water's tile, its streaks running
 * down the sides (falls pour) and downhill on the top; a flat top, every
 * bottom and the sides of still water, still water's (as row 4-01). */
static int face_tile(int f, int k, int dir)
{
    if (f == FACE_POS_Y)
        return dir == WATER_DIR_NONE ? T_STILL : T_FLOW;
    return f == FACE_NEG_Y || k == K_WATER ? T_STILL : T_FLOW;
}

/* Count the faces (out NULL) or write them (PackedVertex or MeshVertex);
 * the face count, or -1 when they would not fit in max_faces. reuse: take the last light builds'
 * levels when they stand for these rows (light_reuse(), fxp- 12-01). */
static int walk(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                void *out, int max_faces, bool packed, bool reuse)
{
    int x, y, z, f, n = 0, lo, hi;
    bool lit = false, shaded = false;

    if (!water_layers(c, &lo, &hi))
        return 0;
    fill_kinds(c, nb, lo - 1, hi);
    if (out) {
        for (f = 0; f < T_COUNT; f++) {
            blocktex_tile_uv(k_tiles[f], s_full[f]);
            blocktex_sub_uv(k_tiles[f], 0, BLOCKTEX_TILE - WATER_TOP_TEXELS, BLOCKTEX_TILE,
                            BLOCKTEX_TILE, s_low[f]); /* a lowered side: the tile's bottom rows */
        }
        if (!(reuse && light_reuse(c, nb, lo, hi - 1, &lit)))
            lit = light_build(c, nb, lo, hi - 1);
        if (!(reuse && light_sky_reuse(c, nb, lo, hi - 1, &shaded)))
            shaded = light_sky_build(c, nb, lo, hi - 1); /* overnight 11-30: lighting */
    }
    for (y = lo; y < hi; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                const uint8_t *p = &s_kind[y + 1][z + 1][x + 1];
                bool topped, ready = false;
                float t = 0.0f, h[4];
                int dir = WATER_DIR_NONE;

                if (*p < K_WATER)
                    continue;
                topped = p[k_pad_step[FACE_POS_Y]] >= K_WATER;
                for (f = 0; f < FACE_COUNT; f++) {
                    int k = p[k_pad_step[f]];

                    if (f == FACE_POS_Y ? k >= K_WATER
                                        : k != K_OPEN && (k != K_SHAPED || shaped_hides(c, nb, x, y, z, f)))
                        continue;
                    if (out) {
                        MeshVertex q[MESH_QUAD_VERTS];

                        if (n >= max_faces)
                            return -1;
                        if (!ready) { /* once a cell, at its first face */
                            cell_heights(y, x, z, topped, h);
                            t = lit ? light_brightness(light_level(x, y, z)) : 0.0f;
                            dir = water_top_dir(h); /* overnight 11-30: water */
                            if (shaded) /* overnight 11-30: lighting */
                                t = light_vertex_t(t, light_sky_brightness(light_sky_level(x, y, z)));
                            ready = true;
                        }
                        put_face(q, ox, oz, x, y, z, f, h, face_tile(f, *p, dir),
                                 f == FACE_POS_Y ? dir : WATER_DIR_NONE,
                                 !topped && f != FACE_POS_Y && f != FACE_NEG_Y, t,
                                 s_tint[c->biome[z][x] < BIOME_COUNT ? c->biome[z][x] : 0]);
                        write_face(q, n, out, packed);
                    }
                    n++;
                }
            }
    return n;
}

int water_mesh_count(const Chunk *c, const Chunk *const nb[NB_COUNT])
{
    return walk(c, nb, 0.0f, 0.0f, NULL, 0, false, false);
}

int water_mesh_build(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                     MeshVertex *out, int max_verts)
{
    int n = walk(c, nb, ox, oz, out, max_verts / MESH_FACE_VERTS, false, false);

    return n < 0 ? -1 : n * MESH_FACE_VERTS;
}

int water_mesh_packed(const Chunk *c, const Chunk *const nb[NB_COUNT], PackedVertex *out,
                      int max_faces)
{
    return walk(c, nb, 0.0f, 0.0f, out, max_faces, true, false);
}

int water_mesh_packed_after(const Chunk *c, const Chunk *const nb[NB_COUNT], PackedVertex *out,
                            int max_faces)
{
    return walk(c, nb, 0.0f, 0.0f, out, max_faces, true, true);
}
