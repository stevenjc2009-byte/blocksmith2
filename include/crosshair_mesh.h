#ifndef CROSSHAIR_MESH_H
#define CROSSHAIR_MESH_H

#include "mat4.h"
#include "mesh.h"

/* OPT-6 (12-02): the crosshair drawn by the GPU, the frame's last draw,
 * instead of written into the top screen's picture by the CPU after it
 * (fb_crosshair_bgr8(), which read and wrote back the whole 288 KB
 * picture every frame). The same look, pixel for pixel: the white plus
 * FB_CROSS_LEN long each way with its 1-pixel black edge, plain opaque
 * colour (no blending, no inverting), centred on the 400 x 240 screen.
 * Pure C, so the PC tests run it. */

#define CROSSHAIR_SCREEN_W 400
#define CROSSHAIR_SCREEN_H 240
#define CROSSHAIR_RECTS 4 /* black across, black up, white across, white up */
/* Each rectangle both ways round (12 corners), so no face culling drops it. */
#define CROSSHAIR_VERTS (CROSSHAIR_RECTS * 12)

/* The crosshair's corners into out (CROSSHAIR_VERTS), in screen pixels (x
 * right, y up, z 0), black ones first: brightness 0 or 1, all at texture
 * point (u, v), which must be a white opaque texel (blocktex.h's
 * TILE_CLOUD); t 0. Drawn with the light 1 and no fog: black and white. */
void crosshair_mesh(MeshVertex out[CROSSHAIR_VERTS], float u, float v);

/* Screen pixels (as crosshair_mesh()) to the top screen's clip space. */
void crosshair_mvp(Mat4 *out);

#endif
