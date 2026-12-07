#ifndef MESHES_H
#define MESHES_H

#include <stdbool.h>

#include "mat4.h"
#include "mesh.h"
#include "mesh_pack.h"
#include "water_flow.h"
#include "world.h"

/* The world's chunk meshes, in linear memory for the GPU: one per world
 * slot, for the chunk in that slot (world.h), and its water's (row 4-01,
 * water_mesh.h), built and freed with it. Built and freed between frames
 * only: gpu_frame_end() has waited for the GPU, so an old mesh is no longer
 * being read. 3DS calls, so not in the PC tests. */

#define MESHES_ALL (-1) /* meshes_stream(): every job left */
#define MESHES_FRAME (-2) /* fps- (12-01): a frame's time of pieces (meshes_job.h) */

/* Keep world w round the player's chunk (pcx, pcz) out to view distance
 * view (stream.h): put away the far chunks and the meshes that should go,
 * then run up to jobs jobs (MESHES_ALL: until none are left; MESHES_FRAME:
 * pieces of them for a few ms, a chunk's meshes put in once all of its
 * pieces are done, over a few frames). False only if
 * a mesh was built wrong (its count and build disagree, a bug); oom-
 * (12-01): short of memory, far chunks go undrawn for now (mesh_pool.h). */
bool meshes_stream(World *w, int pcx, int pcz, int view, int jobs);

/* Rebuild the built meshes a change to block (x, y, z) touches (a chunk
 * still waiting for its mesh gets the change when it is built). False only
 * if built wrong. The other chunks whose torch light it changes (row 3-03,
 * light_touched_box()) are marked stale: their old meshes stay drawn and
 * meshes_stream() rebuilds them like new ones, nearest first, one job at a
 * time, so a torch's pool of light spreads over a few frames; so do those
 * whose sky light it changes (light_sky_touched_box(): a shaft into a cave
 * lights the cave far past the touched chunks). A change to a
 * torch is told by w->torch_edits moving on since the last call. */
bool meshes_rebuild_around(const World *w, int x, int y, int z);

/* OPT-4 (12-06): the same when only block (x, y, z) changed (with what
 * falls or hangs from it, a door's other half: rows within torch light's
 * reach of it): of each chunk rebuilt at once only the 16-high bands the
 * change can reach (mesh_bands.h). hand.c's edits; a change of many
 * blocks (a build job's chunk, a chunk's edits set again by the server)
 * keeps meshes_rebuild_around(). In meshes_job.c. */
bool meshes_rebuild_cell(const World *w, int x, int y, int z);

/* After farm_grow() changed (x, y, z): wheat as meshes_rebuild_around();
 * a tree grown from a sapling (sapling.h) rebuilds every built mesh it can
 * touch, and marks stale those within torch light's reach of it. False only
 * if built wrong. */
bool meshes_rebuild_grown(const World *w, const int at[3]);

/* Rebuild the built meshes the n changes the flowing water just made touch
 * (water_flow.h: f->changed after water_flow_update()), each once: only a
 * chunk's water mesh, as the blocks' mesh treats water as air, but both
 * where a torch was washed away, and the chunks round a washed-away torch
 * marked stale for its light as meshes_rebuild_around() does. False only if
 * built wrong. */
bool meshes_water_changed(const World *w, const WaterFlowChange *ch, int n);

/* Every mesh mvp may show (OPT-1, view_cull.h: the rest are skipped),
 * drawn with mvp (between gpu_frame_begin() and gpu_frame_end();
 * meshes_draw.c), the nearest to the eye at (ex, ez) first (OPT-20). OPT-4:
 * of a packed mesh only the run of 16-high bands mvp may show
 * (mesh_bands_run()), still one draw; none when it shows none. */
void meshes_draw(const Mat4 *mvp, float ex, float ez);

/* Every chunk's water, drawn with mvp see-through (gpu_see_through()): one
 * draw for each chunk that has any, after everything in the world it may
 * show (the chunks, the clouds, the rain and the bits), before the held
 * block. Leaves see-through off. Overnight 11-30: water: the chunks farthest
 * from the eye at (ex, ez) first (view_cull.h since OPT-20), and the water tiles moved
 * on to the time's pictures first (gpu_water_animate()). OPT-1: only the
 * chunks mvp may show. */
void meshes_draw_water(const Mat4 *mvp, float ex, float ez);

/* OPT-1 (12-02): what world slot (i, j) holds, for meshes_draw.c: its
 * blocks' mesh (verts vertices; packed: mesh_pack.h's PackedVertex, else
 * MeshVertex; NULL none), its water's (packed), and the chunk they are from. */
typedef struct {
    const void *mesh;
    int verts;
    bool packed;
    const PackedVertex *water;
    int water_verts;
    int cx, cz;
    const int *band; /* OPT-4: the blocks' mesh's band[] (mesh_bands.h) */
} MeshesSlot;

void meshes_slot(int i, int j, MeshesSlot *out);

/* PERF-1 (12-02): for the FPS counter's stats line. The slots meshes_draw()
 * drew last frame; the slots that hold a mesh or water now. */
/* IMP-1: is a chunk still waiting to be loaded or meshed round the player? */
bool meshes_busy(const World *w);
int meshes_drawn(void);
int meshes_held(void);
int meshes_part_count(void); /* OPT-4: edits that rebuilt only some bands, so far */

/* Free every mesh. */
void meshes_free(void);

#endif
