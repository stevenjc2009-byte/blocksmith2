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

/* Slot [j][i]'s meshes were freed: a job on it is dropped. */
void meshes_job_freed(int i, int j);

/* In meshes.c, on the slots' meshes. */

void *meshes_job_room(size_t bytes, int cx, int cz); /* room() for a job */
void meshes_job_meshed(int cx, int cz, bool meshed); /* begun, or dropped */
bool meshes_job_stale(int cx, int cz);               /* no longer meshed */
void meshes_job_free(int cx, int cz);                /* free_mesh(): a load */
bool meshes_job_put(const MeshJob *jb);              /* done: its meshes in */

#endif
