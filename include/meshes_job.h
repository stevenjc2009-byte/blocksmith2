#ifndef MESHES_JOB_H
#define MESHES_JOB_H

#include <stdbool.h>
#include <stddef.h>

#include "mesh_job.h"
#include "world.h"

/* fps- (12-01): meshes.c's chunk mesh jobs (mesh_job.h): the stream's a
 * piece at a time within a frame's time (MESHES_FRAME), so walking into new
 * chunks no longer costs a frame or two a chunk, or whole (meshes.h); an
 * edit's whole, at once. Only meshes.c uses this. 3DS calls, so not in the
 * PC tests. */

/* In meshes_job.c. */

/* meshes_stream()'s jobs (stream_work.h) after its tidy-up. */
bool meshes_job_work(World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                     int view, int jobs);

/* Loaded chunk (cx, cz)'s meshes built now, whole; the stream's job starts
 * again after (there is one scratch list: mesh_job.h). */
bool meshes_job_now(const World *w, int cx, int cz);

/* OPT-4 (12-06): the same after an edit, but only rows rows[0] ..
 * rows[1] - 1 (mesh_bands_rows()) of its blocks' mesh built anew, the rest
 * of the old list kept (mesh_bands.h); its water's mesh whole. Whole
 * (meshes_job_now()) when the old list will not do: none, unpacked, the
 * stream's job on it, or waiting since an earlier edit. */
bool meshes_job_part(const World *w, int cx, int cz, const int rows[2]);

/* meshes_rebuild_around()'s chunks to rebuild now: meshes_job_now(), or
 * meshes_job_part() when called from meshes_rebuild_cell(). */
bool meshes_job_edited(const World *w, int cx, int cz);

/* Slot [j][i]'s meshes were freed: a job on it is dropped. */
void meshes_job_freed(int i, int j);

/* opt-mesh (12-02): an edit touched the n chunks in touched
 * (world_touched_chunks()): writes to now those to rebuild at once (its
 * own chunk; more only when the waiting list is full) and returns how
 * many; the rest wait (mesh_edits.h). meshes_job_waiting() rebuilds the
 * first waiting chunk (one) or all of them, those still built; false only
 * if built wrong. meshes_job_edits_clear() forgets them (meshes_free()). */
int meshes_job_edit(const int touched[WORLD_TOUCHED_MAX][2], int n, int now[WORLD_TOUCHED_MAX][2]);
bool meshes_job_waiting(const World *w, bool one);
void meshes_job_edits_clear(void);

/* In meshes.c, on the slots' meshes. */

void *meshes_job_room(size_t bytes, int cx, int cz); /* room() for a job */
void meshes_job_meshed(int cx, int cz, bool meshed); /* begun, or dropped */
bool meshes_job_stale(int cx, int cz);               /* no longer meshed */
void meshes_job_free(int cx, int cz);                /* free_mesh(): a load */
bool meshes_job_put(const MeshJob *jb);              /* done: its meshes in */

#endif
