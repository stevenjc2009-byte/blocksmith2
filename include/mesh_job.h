#ifndef MESH_JOB_H
#define MESH_JOB_H

/* fps- (12-01): one chunk's two meshes (its blocks', chunk_mesh.h, packed
 * by mesh_pack.h, and its water's, water_mesh.h) built a piece at a time,
 * so the stream (meshes.c) can spread a chunk over frames. Whole, a chunk
 * took 56 ms on an Old 3DS (88 at most; measured in Azahar walking into new
 * chunks at seed 2026's forest), and a frame has 33: each one cost a frame
 * or two. The pieces, in order:
 * - the torch light, then the sky light, of every row the blocks' mesh
 *   looks at (light.h, light_sky.h), worked out once for the whole chunk;
 * - MESH_JOB_ROWS face layers at a time, built into a scratch list in the
 *   ordinary heap (counted first only when the list is too short for them:
 *   opt-mesh 12-02), after the rows before them, so the list
 *   comes out as chunk_mesh_build() writes it (every piece takes the light
 *   worked out above, or works it out again if something else used the
 *   light since);
 * - MESH_JOB_FACES faces at a time packed into the room the first of these
 *   pieces asked for (a mesh that does not pack is kept as built, at once);
 * - the water's mesh, with the same light (water_mesh_packed_after()).
 * The meshes come out exactly as meshes.c built them whole before.
 *
 * Between pieces no block of the chunk or its eight neighbours may change,
 * and the chunks must stay where they are: meshes.c drops a job when
 * either may have happened and starts the chunk again. There is one
 * scratch list, so one job at a time may be between pieces. Pure C, so the
 * PC tests can run it: memory comes through MeshJobOps. */

#include <stdbool.h>
#include <stddef.h>

#include "chunk_mesh.h"
#include "mesh_bands.h"
#include "mesh_pack.h"
#include "meshes_build.h"

#define MESH_JOB_ROWS 4     /* face layers a piece */
#define MESH_JOB_FACES 1024 /* faces packed a piece */

typedef struct {
    /* bytes for chunk (cx, cz)'s mesh where the GPU reads it; NULL: no room */
    void *(*room)(void *ctx, size_t bytes, int cx, int cz);
    void (*release)(void *ctx, void *p);                   /* what room() gave */
    void (*flush)(void *ctx, const void *p, size_t bytes); /* written: out to the GPU */
    void *ctx;
} MeshJobOps;

enum { MESH_JOB_LIGHT, MESH_JOB_SKY, MESH_JOB_BUILD, MESH_JOB_PACK, MESH_JOB_WATER };

typedef struct {
    bool on;     /* started and not done or dropped */
    int stage;   /* MESH_JOB_* */
    int cx, cz;
    const Chunk *c, *nb[NB_COUNT];
    int lo, hi, y;      /* the face layers lo .. hi - 1; the next to build */
    int counted, built; /* vertices counted and built so far */
    int counts;         /* bands counted before building (opt-mesh: only when the scratch was short) */
    int faces;          /* faces packed so far */
    /* Once done: what it came to (MESHES_*, meshes_build.h); when built,
     * the blocks' mesh (packed: PackedVertex, else MeshVertex) and the
     * water's (OPT-12: always packed), from room() and now the caller's, NULL when none. */
    int result;
    void *mesh;
    int verts;
    bool packed;
    PackedVertex *water;
    int water_verts;
    int band[MESH_BANDS + 1]; /* OPT-4: the blocks' mesh's faces under each band (mesh_bands.h) */
} MeshJob;

/* Start on loaded chunk c at (cx, cz), neighbours nb (NB_* order). */
void mesh_job_start(MeshJob *j, const Chunk *c, const Chunk *const nb[NB_COUNT], int cx, int cz);

/* The next piece. True when that was the last: j->on is false and
 * j->result says what it came to (with no room or built wrong, the job has
 * given back all it took). */
bool mesh_job_step(MeshJob *j, const MeshJobOps *ops);

/* Every piece left, at once. */
void mesh_job_finish(MeshJob *j, const MeshJobOps *ops);

/* Stop a job that is on, giving back what it took. */
void mesh_job_drop(MeshJob *j, const MeshJobOps *ops);

/* opt-mesh (12-02): give the scratch list back to the heap (no job may
 * be between pieces); the next job grows it again. */
void mesh_job_release(void);

/* opt-mesh (12-02), OPT-17: a frame with no job between pieces. After
 * MESH_JOB_IDLE_FRAMES of them in a row with no band built (5 s at 30 fps)
 * the scratch list, grown to the biggest chunk yet, goes back to the heap;
 * a band built starts the count again, so building now and then keeps it
 * (no malloc a frame). mesh_job_scratch_bytes(): what it holds now. */
#define MESH_JOB_IDLE_FRAMES 150
void mesh_job_idle(void);
size_t mesh_job_scratch_bytes(void);

#endif
