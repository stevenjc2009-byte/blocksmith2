#include "chunk_layers.h"
#include "chunk_mesh.h"

/* fps- (12-01): a whole chunk's faces, the layers chunk_face_layers() says
 * hold them (chunk_mesh.c builds any band of them). */

int chunk_mesh_count(const Chunk *c, const Chunk *const nb[NB_COUNT])
{
    int lo, hi;

    chunk_face_layers(c, nb, &lo, &hi);
    return chunk_mesh_count_rows(c, nb, lo, hi);
}

int chunk_mesh_build(const Chunk *c, const Chunk *const nb[NB_COUNT], float ox, float oz,
                     MeshVertex *out, int max_verts)
{
    int lo, hi;

    chunk_face_layers(c, nb, &lo, &hi);
    return chunk_mesh_build_rows(c, nb, ox, oz, out, max_verts, lo, hi, false);
}
