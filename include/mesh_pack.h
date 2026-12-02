#ifndef MESH_PACK_H
#define MESH_PACK_H

/* oom- (12-01): a chunk's blocks' mesh in under a third of the memory.
 * MeshVertex is nine floats (36 bytes) and every face six of them (216
 * bytes); in a forest at view 3 the 49 meshes took 29.4 MB of the 32 MB of
 * linear memory, and the next one did not fit, so the game quit. Packed,
 * a vertex is 16 bytes of whole numbers and a face its four corners (64
 * bytes), drawn through one shared list of corner numbers (indices): 0 1 2
 * and 0 2 3 for each face, as mesh.c lays every face's six vertices out.
 * The shader scales each part back (gpu.c: gpu_draw_packed()). Pure C, so
 * the PC tests can run it. */

#include <stdbool.h>
#include <stdint.h>

#include "mesh.h"

typedef struct {
    int16_t x, y, z;    /* position less the chunk's corner (ox, 0, oz), in MESH_PACK_POS ths */
    int16_t t;          /* mesh.h's t (torch light and the sky's darkness), in MESH_PACK_T ths */
    int16_t u, v;       /* texture coordinates, in MESH_PACK_UV ths */
    uint8_t r, g, b, a; /* brightness, in MESH_PACK_RGB ths; a is always 255, unused */
} PackedVertex;

#define MESH_PACK_POS 128.0f   /* every corner of every shape sits on a 128th */
#define MESH_PACK_T 128.0f     /* t = torch (0 .. 1) + 2 * the sky's darkness (whole) */
#define MESH_PACK_UV 16384.0f  /* texture coordinates sit on 4096ths (1.0 still fits) */
#define MESH_PACK_RGB 255.0f
#define MESH_QUAD_VERTS 4      /* a packed face's corners */
#define MESH_QUAD_INDICES 6    /* and its two triangles' corner numbers */
/* The most faces one draw takes: 16-bit corner numbers reach 65536 corners. */
#define MESH_PACK_DRAW_FACES 16384

/* The four corners of a face's six vertices. */
extern const unsigned char k_mesh_pack_corner[MESH_QUAD_VERTS];

/* Pack n vertices (whole faces, MESH_FACE_VERTS each) of a mesh built at
 * chunk corner (ox, oz) into out, MESH_QUAD_VERTS a face: returns how many
 * vertices it wrote, or -1 if they cannot be packed (n not whole faces, a
 * face not laid out 0 1 2 0 2 3, or a value outside what a part holds).
 * Each part is rounded to the nearest step, so comes back within half a
 * step; a whole t (no torch, the sky's darkness only) comes back exactly. */
int mesh_pack(const MeshVertex *in, int n, float ox, float oz, PackedVertex *out);

/* OPT-12: one face of a mesh packed as it is built, from its four corners,
 * all lit and coloured as corner 0: where every part is known to lie in
 * what it holds, none under 0 (a chunk's water), so nothing is checked. It
 * comes out as mesh_pack() packs it. */
void mesh_pack_face(const MeshVertex q[MESH_QUAD_VERTS], PackedVertex out[MESH_QUAD_VERTS]);

/* OPT-12: where a mesh built anew each frame is packed: from the whole
 * block by the eye, in finer steps near it (PACK_NEAR ths of a block within
 * PACK_NEAR_REACH blocks: a turning drop keeps its place to under a tenth
 * of a pixel) than far off (MESH_PACK_POS ths). Two spots, near and far,
 * take everything there is, each thing in one of them. */
#define PACK_NEAR 1024.0f
#define PACK_NEAR_REACH 28.0f /* 1 << 15 steps is 32 blocks */
#define PACK_SPOTS 2
typedef struct {
    float at[3]; /* its corner, in blocks: whole */
    float per;   /* steps a block */
} PackSpot;

/* Spot i of the eye at (x, y, z): 0 near, 1 far. */
void pack_spot(PackSpot *s, float x, float y, float z, int i);

/* Is the thing at (x, y, z) (under 3 blocks across) spot s's? Over
 * PACK_FAR_REACH blocks off it is neither's: too far off to be seen. */
#define PACK_FAR_REACH 250.0f
bool pack_spot_takes(const PackSpot *s, float x, float y, float z);

/* v (over -1 << 15 and under 1 << 15) to the nearest whole: no branch and no
 * library call, for what is packed anew each frame. */
static inline int16_t pack_near(float v)
{
    return (int16_t)((int)(v + 32768.5f) - 32768);
}

/* The place of a corner of a thing spot s takes, and where its texture is
 * (0 to 1); its light and colours (each 0 to 1, t not under 0). */
static inline void pack_spot_place(const PackSpot *s, const MeshVertex *m, PackedVertex *p)
{
    p->x = pack_near((m->x - s->at[0]) * s->per);
    p->y = pack_near((m->y - s->at[1]) * s->per);
    p->z = pack_near((m->z - s->at[2]) * s->per);
    p->u = pack_near(m->u * MESH_PACK_UV);
    p->v = pack_near(m->v * MESH_PACK_UV);
}

static inline void pack_spot_look(const MeshVertex *m, PackedVertex *p)
{
    p->t = pack_near(m->t * MESH_PACK_T);
    p->r = (uint8_t)(m->r * MESH_PACK_RGB + 0.5f);
    p->g = (uint8_t)(m->g * MESH_PACK_RGB + 0.5f);
    p->b = (uint8_t)(m->b * MESH_PACK_RGB + 0.5f);
    p->a = 255;
}

/* n vertices (whole faces, laid out as mesh_pack()'s) of a thing spot s
 * takes, each face lit and coloured as its corner 0: how many vertices it
 * wrote. */
int mesh_pack_spot(const MeshVertex *in, int n, const PackSpot *s, PackedVertex *out);

/* One packed vertex back to a MeshVertex, as the shader reads it. */
void mesh_unpack(const PackedVertex *p, float ox, float oz, MeshVertex *out);

/* The shared corner numbers for faces faces: 0 1 2 0 2 3, 4 5 6 4 6 7, ...
 * (MESH_QUAD_INDICES a face; faces at most MESH_PACK_DRAW_FACES). */
void mesh_pack_indices(uint16_t *out, int faces);

#endif
