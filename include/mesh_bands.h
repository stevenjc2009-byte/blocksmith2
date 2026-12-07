#ifndef MESH_BANDS_H
#define MESH_BANDS_H

/* OPT-4 (12-06): a chunk's blocks' mesh in 16-high bands. The mesh is
 * still one list a chunk (the faces go up through y, mesh_job.h), and
 * band[b] says how many of its faces come before row b * MESH_BAND_ROWS,
 * band[MESH_BANDS] all of them. So
 * - an edit rebuilds only the bands it can change (mesh_bands_rows()) and
 *   keeps the rest of the old list as it was (mesh_bands_join()): the list
 *   comes out face for face as a whole build gives it;
 * - drawing takes only the run of bands the camera may see
 *   (mesh_bands_run()), still one draw a chunk.
 * One list a chunk, not one a band: at seed 2026, view 3, a chunk's faces
 * lie in 12 to 19 rows (1.84 bands), and a draw a band was measured at
 * 32/34/29 draws for 22/30/16 (bench, 12-06). Pure C, so the PC tests can
 * run it. */

#include <stdbool.h>

#include "chunk_mesh.h"
#include "mat4.h"
#include "mesh_pack.h"
#include "world.h"

#define MESH_BAND_ROWS 16
#define MESH_BANDS (WORLD_HEIGHT / MESH_BAND_ROWS)

/* The rows, rows[0] .. rows[1] - 1, whole bands, whose faces a change to
 * block (x, y, z) can change, in its chunk and the chunks beside it:
 * - its faces and the faces and corner shadows round it: a row each way;
 * - torch light, which goes LIGHT_REACH cells from a torch (light.h);
 * - sky light (light_sky.h): the cells under it down to the first opaque
 *   block below it in its column see the sky or not (or through one more
 *   or one fewer leaf), and from them light spills LIGHT_SKY_REACH cells;
 * a cell's light shows on the faces beside it: one more row. */
void mesh_bands_rows(const World *w, int x, int y, int z, int rows[2]);

/* Of the faces band[] counts (a chunk (cx, cz)'s), the run from the first
 * band with faces mvp may show to the last: *first face and *faces of
 * them. False when it shows none. The bands between are taken too (no
 * band between two seen ones is unseen, the view being one convex box). */
bool mesh_bands_run(const int band[MESH_BANDS + 1], const Mat4 *mvp, int cx, int cz, int *first,
                    int *faces);

/* Rows rows[0] .. rows[1] - 1 (whole bands) of loaded chunk c at (cx, cz),
 * built and packed anew into *out (the ordinary heap, the caller frees it;
 * NULL when none), *faces of them, count[k] of them in band rows[0] / 16 + k.
 * Returns MESHES_BUILT (meshes_build.h), MESHES_NO_ROOM when the heap has
 * none, or MESHES_BROKEN when they do not pack (mesh_pack()): the caller
 * builds the whole chunk instead. Works the light out anew (light_forget()). */
int mesh_bands_build(const Chunk *c, const Chunk *const nb[NB_COUNT], int cx, int cz, const int rows[2],
                     PackedVertex **out, int *faces, int count[MESH_BANDS]);

/* How many faces the old list (its band[] in old_band) has once rows[0] ..
 * rows[1] - 1 are those mesh_bands_build() gave (count[]). */
int mesh_bands_joined(const int old_band[MESH_BANDS + 1], const int rows[2], const int count[MESH_BANDS]);

/* Into out (room for mesh_bands_joined() faces): the old list's faces
 * under rows[0], the new ones (mid, mid_faces), the old ones from
 * rows[1] up; band[] for it into new_band. */
void mesh_bands_join(const PackedVertex *old, const int old_band[MESH_BANDS + 1], const int rows[2],
                     const PackedVertex *mid, const int count[MESH_BANDS], PackedVertex *out,
                     int new_band[MESH_BANDS + 1]);

#endif
