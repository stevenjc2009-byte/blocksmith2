#include <stddef.h>
#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk_mesh.h"
#include "light.h"
#include "light_sky.h"
#include "shape_mesh.h"
#include "water.h"

/* One step out of each face (FACE_* order). */
static const signed char k_step[FACE_COUNT][3] = {
    { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 },
};

/* The neighbour (NB_*) one chunk over by [dz + 1][dx + 1]; the middle is
 * the chunk itself (never looked up). */
static const signed char k_nb_at[3][3] = {
    { NB_NEG_X_NEG_Z, NB_NEG_Z, NB_POS_X_NEG_Z },
    { NB_NEG_X, -1, NB_POS_X },
    { NB_NEG_X_POS_Z, NB_POS_Z, NB_POS_X_POS_Z },
};

/* What a cell is to the faces beside it: nothing (air, a torch, water, a
 * plant), opaque (block_opaque(): it hides every face beside it and shades
 * their corners) or glass (row 5-10: solid but see-through, it hides only
 * the faces of glass beside it and shades nothing). */
enum { PAD_NONE, PAD_OPAQUE, PAD_GLASS };

static int pad_class(int block)
{
    if (shape_kind(block) != SHAPE_NONE) /* shp-: hides nothing (shape_mesh.h) */
        return PAD_NONE;
    return block_opaque(block) ? PAD_OPAQUE : block_solid(block) ? PAD_GLASS : PAD_NONE;
}

/* Does a cell of class o hide the face of a block of class me beside it? */
static bool pad_hides(int o, int me)
{
    return o == PAD_OPAQUE || (o == PAD_GLASS && me == PAD_GLASS);
}

/* The class of the cell at local (x, y, z); x and z are each at most one
 * step outside the chunk. */
static int pad_at(const Chunk *c, const Chunk *const nb[NB_COUNT], int x, int y, int z)
{
    const Chunk *o = c;
    int dx = x < 0 ? -1 : x >= CHUNK_SIZE ? 1 : 0;
    int dz = z < 0 ? -1 : z >= CHUNK_SIZE ? 1 : 0;

    if (y < 0)
        return PAD_OPAQUE;
    if (y >= WORLD_HEIGHT)
        return PAD_NONE;
    if (dx != 0 || dz != 0) {
        o = nb ? nb[k_nb_at[dz + 1][dx + 1]] : NULL;
        x -= dx * CHUNK_SIZE;
        z -= dz * CHUNK_SIZE;
    }
    return o != NULL ? pad_class(o->blocks[y][z][x]) : PAD_NONE;
}

/* The two axes (0 x, 1 y, 2 z) across each face, FACE_* order. */
static const unsigned char k_across[FACE_COUNT][2] = {
    { 1, 2 }, { 1, 2 }, { 0, 2 }, { 0, 2 }, { 0, 1 }, { 0, 1 },
};

/* The cells a count or build looks at, judged once by pad_at()'s rules
 * (fill_pad()): local x and z from -1 to CHUNK_SIZE, y from -1 to
 * WORLD_HEIGHT, at s_pad[y + 1][z + 1][x + 1], each its PAD_* class. One table
 * read per look instead of a solid_at() call: a seen face looks at its own
 * neighbour and eight more for its corner shadows. */
#define PAD (CHUNK_SIZE + 2)

static uint8_t s_pad[WORLD_HEIGHT + 2][PAD][PAD];
static uint8_t s_solid[256];                /* pad_class() of every byte */
static uint8_t s_shape[256];                /* shp-: is the byte a shaped block (shape.h)? */
static float s_bright[LIGHT_TORCH + 1];     /* light_brightness() of every level */
static float s_sky[LIGHT_SKY + 1];          /* light_sky_brightness() of every level (overnight 11-30) */
static float s_tint[BIOME_COUNT][3];        /* biome_grass_rgb() of every biome */
static float s_foliage[BIOME_COUNT][3];     /* biome_foliage_rgb() of every biome (row 4-03) */
static bool s_tables;

/* One step out of each face (FACE_* order) in s_pad, and one step along
 * each axis (0 x, 1 y, 2 z). */
static const int k_pad_step[FACE_COUNT] = { 1, -1, PAD * PAD, -PAD * PAD, PAD, -PAD };
static const int k_pad_axis[3] = { 1, PAD * PAD, PAD };

/* Judge rows ylo to yhi of s_pad (-1 <= ylo, yhi <= WORLD_HEIGHT). */
static void fill_pad(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi)
{
    const Chunk *at[3][3];
    int i, j, x, y, z;

    if (!s_tables) {
        for (i = 0; i < 256; i++) {
            s_solid[i] = (uint8_t)pad_class(i);
            s_shape[i] = shape_kind(i) != SHAPE_NONE;
        }
        for (i = 0; i <= LIGHT_TORCH; i++)
            s_bright[i] = light_brightness(i);
        for (i = 0; i <= LIGHT_SKY; i++)
            s_sky[i] = light_sky_brightness(i);
        for (i = 0; i < BIOME_COUNT; i++)
            biome_grass_rgb(i, s_tint[i]);
        for (i = 0; i < BIOME_COUNT; i++)
            biome_foliage_rgb(i, s_foliage[i]);
        s_tables = true;
    }
    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++)
            at[j][i] = (i == 1 && j == 1) ? c : nb ? nb[k_nb_at[j][i]] : NULL;
    for (y = ylo; y <= yhi; y++) {
        if (y < 0 || y >= WORLD_HEIGHT) {
            memset(s_pad[y + 1], y < 0 ? PAD_OPAQUE : PAD_NONE, sizeof s_pad[0]); /* under: solid; over: air */
            continue;
        }
        for (z = -1; z <= CHUNK_SIZE; z++) {
            int dz = z < 0 ? 0 : z >= CHUNK_SIZE ? 2 : 1, lz = z - (dz - 1) * CHUNK_SIZE;
            const Chunk *w = at[dz][0], *m = at[dz][1], *e = at[dz][2];
            uint8_t *out = s_pad[y + 1][z + 1];

            out[0] = w ? s_solid[w->blocks[y][lz][CHUNK_SIZE - 1]] : 0;
            if (m)
                for (x = 0; x < CHUNK_SIZE; x++)
                    out[x + 1] = s_solid[m->blocks[y][lz][x]];
            else
                memset(out + 1, 0, CHUNK_SIZE);
            out[PAD - 1] = e ? s_solid[e->blocks[y][lz][0]] : 0;
        }
    }
}

/* The corner shadow levels and light t (chunk_mesh.h) of face f of the
 * block at local (x, y, z), corners in mesh_face_corner() order; torch
 * light only when lit (light_build() found a torch), else 0; sky light
 * (overnight 11-30: lighting) only when shaded (light_sky_build() found a
 * cell under the open sky's full level), else full. Each corner averages
 * both over the same cells. o is the face's own neighbour in s_pad. */
static void face_ao(const uint8_t *o, int x, int y, int z, int f, bool lit, bool shaded,
                    unsigned char ao[4], float t[4])
{
    int out[3] = { x + k_step[f][0], y + k_step[f][1], z + k_step[f][2] };
    int a = k_across[f][0], b = k_across[f][1], i, j, k;
    int sa = k_pad_axis[a], sb = k_pad_axis[b];
    bool solid[3][3]; /* the layer outside the face, [b step + 1][a step + 1]: opaque? */
    float br[3][3];   /* its cells' torch brightness, when lit */
    float sk[3][3];   /* and sky brightness, when shaded */

    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++) {
            solid[j][i] = (i != 1 || j != 1) && o[(i - 1) * sa + (j - 1) * sb] == PAD_OPAQUE;
            if (lit || shaded) {
                int p[3] = { out[0], out[1], out[2] };

                p[a] += i - 1;
                p[b] += j - 1;
                br[j][i] = lit ? s_bright[light_level(p[0], p[1], p[2])] : 0.0f;
                sk[j][i] = shaded ? s_sky[light_sky_level(p[0], p[1], p[2])] : 1.0f;
            }
        }
    for (k = 0; k < 4; k++) {
        const signed char *q = mesh_face_corner(f, k);
        int da = q[a] ? 2 : 0, db = q[b] ? 2 : 0;
        int s1 = solid[1][da], s2 = solid[db][1], cr = solid[db][da];
        float sum, ssum;
        int n = 1;

        ao[k] = (unsigned char)((s1 && s2) ? 0 : MESH_AO_OPEN - s1 - s2 - cr);
        if (!lit && !shaded) {
            t[k] = 0.0f;
            continue;
        }
        sum = br[1][1];
        ssum = sk[1][1];
        if (!s1) {
            sum += br[1][da];
            ssum += sk[1][da];
            n++;
        }
        if (!s2) {
            sum += br[db][1];
            ssum += sk[db][1];
            n++;
        }
        if (!(s1 && s2) && !cr) {
            sum += br[db][da];
            ssum += sk[db][da];
            n++;
        }
        t[k] = shaded ? light_vertex_t(sum / (float)n, ssum / (float)n) : sum / (float)n;
    }
}

/* The light t of a block drawn in its own cell (a plant, ladder, door, bed,
 * rail or shaped block): that cell's torch and sky light (overnight 11-30:
 * lighting). */
static float cell_t(int x, int y, int z, bool lit, bool shaded)
{
    float torch = lit ? s_bright[light_level(x, y, z)] : 0.0f;

    return shaded ? light_vertex_t(torch, s_sky[light_sky_level(x, y, z)]) : torch;
}

/* Multiply a face's colours by a biome's grass tint. Only the top of grass
 * is tinted: its sides show dirt with a thin fringe of grass, and tinting
 * the whole face would tint the dirt too. */
static void tint_face(MeshVertex *v, const float rgb[3])
{
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        v[i].r *= rgb[0];
        v[i].g *= rgb[1];
        v[i].b *= rgb[2];
    }
}

/* Birch and spruce leaves keep one colour wherever they grow (row 4-03). */
static const float k_birch_rgb[3] = { 0.85f, 0.84f, 0.77f };
static const float k_spruce_rgb[3] = { 0.65f, 0.76f, 0.88f };

/* The tint of every face of leaf block b, or of a grass-tinted plant, in
 * biome `biome`; NULL for a block that is not tinted (the grass top is
 * tinted by its caller). */
static const float *block_tint(int b, int biome)
{
    int i = biome < BIOME_COUNT ? biome : 0;

    if (b == BLOCK_BIRCH_LEAVES)
        return k_birch_rgb;
    if (b == BLOCK_SPRUCE_LEAVES)
        return k_spruce_rgb;
    if (b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES)
        return s_foliage[i];
    if (b == BLOCK_SHORT_GRASS || b == BLOCK_FERN)
        return s_tint[i];
    return NULL;
}

bool chunk_face_visible(const Chunk *c, const Chunk *const nb[NB_COUNT],
                        int x, int y, int z, int face)
{
    if (face < 0 || face >= FACE_COUNT)
        return false;
    return !pad_hides(pad_at(c, nb, x + k_step[face][0], y + k_step[face][1], z + k_step[face][2]),
                      pad_at(c, nb, x, y, z));
}

int chunk_mesh_count_rows(const Chunk *c, const Chunk *const nb[NB_COUNT], int lo, int hi)
{
    int x, y, z, f, n = 0;

    if (lo >= hi)
        return 0;
    fill_pad(c, nb, lo - 1, hi);
    for (y = lo; y < hi; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                const uint8_t *p = &s_pad[y + 1][z + 1][x + 1];
                int b = c->blocks[y][z][x];

                if (b == BLOCK_AIR || block_is_water(b)) /* water: water_mesh.h */
                    continue;
                if (b == BLOCK_TORCH || b == BLOCK_LANTERN) { /* blk-: the lantern */
                    n += b == BLOCK_TORCH ? MESH_TORCH_FACES : MESH_LANTERN_FACES;
                    continue;
                }
                if (block_is_plant(b) || b == BLOCK_COBWEB) {
                    n += MESH_PLANT_FACES;
                    continue;
                }
                if (block_is_ladder(b)) { /* row 5-10 */
                    n += MESH_LADDER_FACES;
                    continue;
                }
                if (block_is_door(b) || block_is_cocoa(b)) { /* row 5-10; dye-: a pod, as many */
                    n += MESH_DOOR_FACES;
                    continue;
                }
                if (block_is_bed(b)) {
                    n += MESH_BED_FACES;
                    continue;
                }
                if (block_is_rail(b)) { /* row 6-06 */
                    n += MESH_RAIL_FACES;
                    continue;
                }
                if (s_shape[b]) { /* shp- */
                    n += shape_mesh_cell(c, nb, x, y, z, shape_mesh_hide(p, k_pad_step, PAD_OPAQUE), NULL,
                                         0.0f, 0.0f, 0.0f) / MESH_FACE_VERTS;
                    continue;
                }
                for (f = 0; f < FACE_COUNT; f++)
                    n += !pad_hides(p[k_pad_step[f]], s_solid[b]);
            }
    return n;
}

int chunk_mesh_build_rows(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                          MeshVertex *out, int max_verts, int lo, int hi, bool reuse)
{
    int x, y, z, f, n = 0;
    bool lit, shaded;

    if (lo >= hi)
        return 0;
    /* The cells the faces look into: one layer under lo up to hi. */
    fill_pad(c, nb, lo - 1, hi);
    if (!(reuse && light_reuse(c, nb, lo - 1, hi, &lit))) /* fps- */
        lit = light_build(c, nb, lo - 1, hi);
    if (!(reuse && light_sky_reuse(c, nb, lo - 1, hi, &shaded)))
        shaded = light_sky_build(c, nb, lo - 1, hi); /* overnight 11-30: lighting */
    for (y = lo; y < hi; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                const uint8_t *p = &s_pad[y + 1][z + 1][x + 1];
                int b = c->blocks[y][z][x];

                if (b == BLOCK_AIR || block_is_water(b)) /* water: water_mesh.h */
                    continue;
                if (b == BLOCK_TORCH || b == BLOCK_LANTERN) { /* blk-: the lantern */
                    if (n + (b == BLOCK_TORCH ? MESH_TORCH_VERTS : MESH_LANTERN_VERTS) > max_verts)
                        return -1;
                    n += (b == BLOCK_TORCH ? mesh_torch : mesh_lantern)(out + n, ox + (float)x, shape_mesh_rest_y(c, x, y, z), oz + (float)z); /* fxs- */
                    continue;
                }
                if (block_is_plant(b) || b == BLOCK_COBWEB) { /* crossed quads (row 4-03; itm-: the cobweb) */
                    const float *tint = block_tint(b, c->biome[z][x]);

                    if (n + MESH_PLANT_VERTS > max_verts)
                        return -1;
                    mesh_plant(out + n, ox + (float)x, (float)y, oz + (float)z, block_face_tile(b, 0),
                               cell_t(x, y, z, lit, shaded));
                    if (tint != NULL)
                        for (f = 0; f < MESH_PLANT_FACES; f++)
                            tint_face(out + n + f * MESH_FACE_VERTS, tint);
                    n += MESH_PLANT_VERTS;
                    continue;
                }
                if (block_is_ladder(b)) { /* a panel on its wall (row 5-10) */
                    if (n + MESH_LADDER_VERTS > max_verts)
                        return -1;
                    n += mesh_ladder(out + n, ox + (float)x, (float)y, oz + (float)z, b, MESH_LADDER_GAP,
                                     cell_t(x, y, z, lit, shaded));
                    continue;
                }
                if (block_is_door(b) || block_is_cocoa(b)) { /* a thin box on one side (row 5-10); dye-: a pod */
                    if (n + MESH_DOOR_VERTS > max_verts)
                        return -1;
                    n += (block_is_cocoa(b) ? mesh_cocoa : mesh_door)(out + n, ox + (float)x, (float)y,
                                                                      oz + (float)z, b, false,
                                                                      cell_t(x, y, z, lit, shaded));
                    continue;
                }
                if (block_is_bed(b)) { /* a low box over the cell (row 5-10) */
                    if (n + MESH_BED_VERTS > max_verts)
                        return -1;
                    n += mesh_bed(out + n, ox + (float)x, (float)y, oz + (float)z, b,
                                  cell_t(x, y, z, lit, shaded));
                    continue;
                }
                if (block_is_rail(b)) { /* a flat quad on the floor, or a slope (row 6-06) */
                    if (n + MESH_RAIL_VERTS > max_verts)
                        return -1;
                    n += mesh_rail(out + n, ox + (float)x, (float)y, oz + (float)z, b,
                                   cell_t(x, y, z, lit, shaded));
                    continue;
                }
                if (s_shape[b]) { /* shp-: its boxes (shape_mesh.h) */
                    if (n + SHAPE_MESH_VERTS > max_verts &&
                        n + shape_mesh_cell(c, nb, x, y, z, shape_mesh_hide(p, k_pad_step, PAD_OPAQUE),
                                            NULL, 0, 0, 0) > max_verts)
                        return -1;
                    n += shape_mesh_cell(c, nb, x, y, z, shape_mesh_hide(p, k_pad_step, PAD_OPAQUE), out + n, ox, oz,
                                         cell_t(x, y, z, lit, shaded));
                    continue;
                }
                for (f = 0; f < FACE_COUNT; f++) {
                    const uint8_t *o = p + k_pad_step[f];
                    unsigned char ao[4];
                    float t[4];

                    if (pad_hides(*o, s_solid[b]))
                        continue;
                    if (n + MESH_FACE_VERTS > max_verts)
                        return -1;
                    face_ao(o, x, y, z, f, lit, shaded, ao, t);
                    mesh_face_lit(out + n, ox + (float)x, (float)y, oz + (float)z, f,
                                  block_face_tile(b, f), ao, t);
                    if (b == BLOCK_GRASS && f == FACE_POS_Y) /* the biome's tint (row 4-02) */
                        tint_face(out + n, s_tint[c->biome[z][x] < BIOME_COUNT ? c->biome[z][x] : 0]);
                    else if (b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES) /* leaves: every face (row 4-03) */
                        tint_face(out + n, block_tint(b, c->biome[z][x]));
                    n += MESH_FACE_VERTS;
                }
            }
    return n;
}
