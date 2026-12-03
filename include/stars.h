#ifndef STARS_H
#define STARS_H

#include <stdint.h>

#include "mesh.h"

/* v0.4.0 looks (LIGHT-4): stars. A hundred little squares of sky, each a
 * fixed spot on the sphere that turns about the north-south axis with the
 * sun and moon (the same angle), drawn behind everything with them
 * (skydraw.c). Plain C, no 3DS calls. Only those above the horizon are
 * written, so about half the table: at most STARS_VERTS_MAX vertices
 * (600), six a star, one draw. By day none are drawn (0 vertices). */
#define STARS_N 100
#define STARS_VERTS_MAX (STARS_N * MESH_FACE_VERTS)

/* How strongly the stars show: 1 with the sun well below the horizon
 * (`sun_y` -0.2 or lower), 0 from just under it (-0.02) up, fading
 * between; cloud and rain (`rain`, 0 .. 1) take them out by half strength. */
float stars_fade(float sun_y, float rain);

/* The stars' vertices at sky angle `angle` (radians, the sun's: its
 * direction is (cos, sin, 0)), faded by `fade` from the sky colour `clear`
 * (0xRRGGBBAA) towards white, each in the point `uv` (u0, v0, u1, v1) of
 * the block picture that is pale. Returns how many vertices were written
 * (a multiple of 6, 0 when fade is under 0.02). */
int stars_build(float angle, float fade, uint32_t clear, const float uv[4], MeshVertex out[STARS_VERTS_MAX]);

#endif
