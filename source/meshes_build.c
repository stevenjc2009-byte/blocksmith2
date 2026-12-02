#include <3ds.h>

#include "meshes_build.h"

/* oom- (12-01): one chunk mesh into linear memory (meshes_build.h). */

int meshes_build_packed(PackedVertex **v, int *n, const Chunk *c, const Chunk *const nb[NB_COUNT],
                        int cx, int cz, MeshesCountFn count, MeshesBuildFn build,
                        MeshesRoomFn room)
{
    int faces = count(c, nb);

    if (faces == 0)
        return MESHES_BUILT;
    *v = room((size_t)faces * MESH_QUAD_VERTS * sizeof(PackedVertex), cx, cz);
    if (!*v)
        return MESHES_NO_ROOM;
    *n = build(c, nb, *v, faces) * MESH_QUAD_VERTS;
    if (*n <= 0)
        return MESHES_BROKEN;
    GSPGPU_FlushDataCache(*v, *n * sizeof(PackedVertex));
    return MESHES_BUILT;
}
