#ifndef TEST_MESH_EDIT_H
#define TEST_MESH_EDIT_H

#include <stdbool.h>

#include "world.h"

/* OPT-4: test_mesh_edit.c's world and checks, for test_mesh_part.c (only
 * one test file may hold meshes.c). */
World *mesh_edit_world(void);
int mesh_edit_settle(void); /* frames until all is meshed; -1 never */
int mesh_edit_wrong(void);  /* meshes not as a fresh whole build */
bool mesh_edit_job_begun(int cx, int cz); /* the stream's job on it, old mesh kept */

/* gpu_draw_packed()'s calls since mesh_edit_draws was set to 0. */
#define MESH_EDIT_DRAWS 256
extern int mesh_edit_draws;
extern const void *mesh_edit_draw_at[MESH_EDIT_DRAWS];
extern int mesh_edit_draw_faces[MESH_EDIT_DRAWS];

#endif
