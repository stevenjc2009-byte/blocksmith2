#ifndef CHUNK_MESH_AO_H
#define CHUNK_MESH_AO_H

/* chunk_mesh.c's corner shadows and light of a seen face, in their own
 * file for chunk_mesh.c's length (opt-mesh 12-02). For chunk_mesh.c and
 * the tests only. */

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"
#include "mesh.h"

/* chunk_mesh.c judges the cells round a chunk once into a padded table:
 * local x and z from -1 to CHUNK_SIZE, so a row is this long. */
#define CHUNK_MESH_PAD (CHUNK_SIZE + 2)

/* What a cell is to the faces beside it: nothing (air, a torch, water, a
 * plant), opaque (block_opaque(): it hides every face beside it and shades
 * their corners) or glass (row 5-10: solid but see-through, it hides only
 * the faces of glass beside it and shades nothing). */
enum { PAD_NONE, PAD_OPAQUE, PAD_GLASS };

/* Fill the brightness tables (light_brightness(), light_sky_brightness()). */
void chunk_mesh_ao_tables(void);

/* The corner shadow levels and light t of face f of the block at local
 * (x, y, z); o is the face's own neighbour in the padded table (see the
 * function). */
void chunk_mesh_face_ao(const uint8_t *o, int x, int y, int z, int f, bool lit, bool shaded,
                        unsigned char ao[4], float t[4]);

/* The light t of a block drawn in its own cell. */
float chunk_mesh_cell_t(int x, int y, int z, bool lit, bool shaded);

/* opt-mesh (12-02), OPT-19: a face with nothing opaque in the eight cells
 * round its own neighbour takes a fast path (every corner open, its light
 * the plain average of four cells): the same bytes. Tests: off makes
 * every face take the full path; the count is the faces that took the
 * fast one so far. On at first. */
void chunk_mesh_ao_fast(bool on);
long chunk_mesh_ao_fast_faces(void);

#endif
