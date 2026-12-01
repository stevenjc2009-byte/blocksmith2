#include <3ds.h>
#include <stdlib.h>
#include <string.h>

#include "mesh_pack.h"
#include "meshes_build.h"

/* oom- (12-01): one chunk mesh into linear memory (meshes_build.h). */

/* A blocks' mesh is built here (the ordinary heap, not linear memory),
 * then packed into linear memory; it grows to the biggest chunk seen. */
static MeshVertex *s_scratch;
static int s_scratch_verts;

int meshes_build_verts(MeshVertex **v, int *n, const Chunk *c, const Chunk *const nb[NB_COUNT],
                       int cx, int cz, MeshesCountFn count, MeshesBuildFn build,
                       MeshesRoomFn room)
{
    int faces = count(c, nb);

    if (faces == 0)
        return MESHES_BUILT;
    *v = room((size_t)faces * MESH_FACE_VERTS * sizeof(MeshVertex), cx, cz);
    if (!*v)
        return MESHES_NO_ROOM;
    *n = build(c, nb, (float)(cx * CHUNK_SIZE), (float)(cz * CHUNK_SIZE), *v,
               faces * MESH_FACE_VERTS);
    if (*n <= 0)
        return MESHES_BROKEN;
    GSPGPU_FlushDataCache(*v, *n * sizeof(MeshVertex));
    return MESHES_BUILT;
}

int meshes_build_blocks(void **v, int *n, bool *packed, const Chunk *c,
                        const Chunk *const nb[NB_COUNT], int cx, int cz, MeshesRoomFn room)
{
    float ox = (float)(cx * CHUNK_SIZE), oz = (float)(cz * CHUNK_SIZE);
    int built = chunk_mesh_count(c, nb) * MESH_FACE_VERTS, q;
    size_t bytes;

    if (built == 0)
        return MESHES_BUILT;
    if (built > s_scratch_verts) {
        MeshVertex *grown = realloc(s_scratch, (size_t)built * sizeof *grown);

        if (!grown)
            return MESHES_NO_ROOM;
        s_scratch = grown;
        s_scratch_verts = built;
    }
    built = chunk_mesh_build(c, nb, ox, oz, s_scratch, built);
    if (built <= 0)
        return MESHES_BROKEN;
    *v = room((size_t)(built / MESH_FACE_VERTS * MESH_QUAD_VERTS) * sizeof(PackedVertex), cx, cz);
    if (!*v)
        return MESHES_NO_ROOM;
    q = mesh_pack(s_scratch, built, ox, oz, *v);
    *packed = q > 0;
    if (q > 0) {
        bytes = (size_t)q * sizeof(PackedVertex);
    } else { /* a shape that does not pack: kept as built */
        linearFree(*v);
        q = built;
        bytes = (size_t)q * sizeof(MeshVertex);
        if (!(*v = room(bytes, cx, cz)))
            return MESHES_NO_ROOM;
        memcpy(*v, s_scratch, bytes);
    }
    GSPGPU_FlushDataCache(*v, bytes);
    *n = q;
    return MESHES_BUILT;
}
