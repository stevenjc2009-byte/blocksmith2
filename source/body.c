#include "body.h"

#include <math.h>
#include <stddef.h>

#include "block.h"
#include "player.h"
#include "shape_world.h"

/* fxs-: bodies against the blocks (body.h), moved out of player.c so the
 * animals and vehicles meet the shaped blocks as the player does. */

/* Touching is not overlapping: a box face exactly on a block face, or a
 * float rounding hair past it, does not count as inside the block. */
#define EPS 1e-4f

static int down(float v)
{
    return (int)floorf(v);
}

/* Cell (i, j, k)'s shaped block's boxes (shape_boxes()), in world units. */
static int shape_cell(const World *w, int b, int i, int j, int k, ShapeBox out[SHAPE_BOXES_MAX])
{
    float at[3] = { (float)i, (float)j, (float)k };
    int kind = shape_kind(b), links = kind == SHAPE_FENCE || kind == SHAPE_PANE ? world_shape_links(w, i, j, k) : 0;
    int n = shape_boxes(b, world_shape_state(w, i, j, k), links, out), m, a;

    for (m = 0; m < n; m++)
        for (a = 0; a < 3; a++) {
            out[m].lo[a] += at[a];
            out[m].hi[a] += at[a];
        }
    return n;
}

/* body_cell_boxes() with the cell's block b already looked up. A shaped
 * block is only ever in a loaded chunk (world_get() gives air elsewhere). */
static int cell_boxes(const World *w, int b, int i, int j, int k, ShapeBox out[SHAPE_BOXES_MAX])
{
    float at[3] = { (float)i, (float)j, (float)k };
    int a;

    if (b == BLOCK_LILY_PAD) { /* BLK-21: a leaf to stand on, a sixteenth thick, on the cell's floor */
        for (a = 0; a < 3; a++) {
            out[0].lo[a] = at[a];
            out[0].hi[a] = at[a] + (a == 1 ? 1.0f / 16.0f : 1.0f);
        }
        return 1;
    }
    if (shape_kind(b) == SHAPE_NONE) {
        if (!player_solid(w, i, j, k))
            return 0;
        for (a = 0; a < 3; a++) {
            out[0].lo[a] = at[a];
            out[0].hi[a] = at[a] + 1.0f;
        }
        return 1;
    }
    return shape_cell(w, b, i, j, k, out);
}

int body_cell_boxes(const World *w, int i, int j, int k, ShapeBox out[SHAPE_BOXES_MAX])
{
    return cell_boxes(w, j >= 0 && j < WORLD_HEIGHT ? world_get(w, i, j, k) : BLOCK_AIR, i, j, k, out);
}

/* One cell lower is looked at too, last (a hit in the body's own cells
 * usually ends the look first), for a fence's top half. */
bool body_box_hits(const World *w, const float lo[3], const float hi[3], int axis, int dir, float *edge)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    bool hit = false;
    int i, j, k, n, m, a, id, j0 = down(lo[1] + EPS), j1 = down(hi[1] - EPS), jj;

    for (jj = j0; jj <= j1 + 1; jj++)
        for (j = jj > j1 ? j0 - 1 : jj, k = down(lo[2] + EPS); k <= down(hi[2] - EPS); k++)
            for (i = down(lo[0] + EPS); i <= down(hi[0] - EPS); i++) {
                id = j >= 0 && j < WORLD_HEIGHT ? world_get(w, i, j, k) : BLOCK_AIR;
                if (j < j0 && shape_kind(id) != SHAPE_FENCE && shape_kind(id) != SHAPE_GATE)
                    continue; /* under the body: only a fence's or gate's top half reaches up */
                n = cell_boxes(w, id, i, j, k, b);
                for (m = 0; m < n; m++) {
                    for (a = 0; a < 3; a++)
                        if (b[m].lo[a] >= hi[a] - EPS || b[m].hi[a] <= lo[a] + EPS)
                            break;
                    if (a < 3)
                        continue; /* apart, or only touching */
                    if (edge == NULL)
                        return true;
                    if (!hit || (dir > 0 ? b[m].lo[axis] < *edge : b[m].hi[axis] > *edge))
                        *edge = dir > 0 ? b[m].lo[axis] : b[m].hi[axis];
                    hit = true;
                }
            }
    return hit;
}

bool body_point_solid(const World *w, float x, float y, float z, float *top)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    int i = down(x), j = down(y), k = down(z), cell, n, m;

    for (cell = j; cell >= j - 1; cell--) { /* the cell, then the one under: a fence's top half */
        int id = cell >= 0 && cell < WORLD_HEIGHT ? world_get(w, i, cell, k) : BLOCK_AIR;

        if (shape_kind(id) == SHAPE_NONE) {
            if (cell != j || !block_solid(id))
                continue;
            if (top != NULL)
                *top = (float)(j + 1);
            return true;
        }
        n = shape_cell(w, id, i, cell, k, b);
        for (m = 0; m < n; m++)
            if (x >= b[m].lo[0] && x < b[m].hi[0] && y >= b[m].lo[1] && y < b[m].hi[1] &&
                z >= b[m].lo[2] && z < b[m].hi[2]) {
                if (top != NULL)
                    *top = b[m].hi[1];
                return true;
            }
    }
    return false;
}
