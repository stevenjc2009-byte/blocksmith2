#include "shape_face.h"

#include "block.h"
#include "shape.h"

/* fxs-: shape_face_full() (shape_face.h). Boxes are on a 1/16 grid, so the
 * face is checked at the middle of each of its 16 x 16 squares. */
#define GRID 16

bool shape_face_full(int block, int state, int f)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    int kind = shape_kind(block), axis = f / 2, u = axis == 0 ? 1 : 0, v = axis == 2 ? 1 : 2, n, m, i, j;

    if (kind != SHAPE_STAIRS && kind != SHAPE_SLAB && kind != SHAPE_TRAPDOOR)
        return false; /* links do not matter to these three */
    n = shape_parts(block, state, 0, b);
    for (i = 0; i < GRID; i++)
        for (j = 0; j < GRID; j++) {
            float pu = (i + 0.5f) / GRID, pv = (j + 0.5f) / GRID;

            for (m = 0; m < n; m++)
                if ((f % 2 == 0 ? b[m].hi[axis] >= 1.0f : b[m].lo[axis] <= 0.0f) && b[m].lo[u] <= pu &&
                    pu <= b[m].hi[u] && b[m].lo[v] <= pv && pv <= b[m].hi[v])
                    break;
            if (m == n)
                return false;
        }
    return true;
}

float shape_rest_top(int block, int state)
{
    ShapeBox b[SHAPE_BOXES_MAX];
    float top = -1.0f;
    int n, m;

    if (shape_kind(block) == SHAPE_NONE)
        return 1.0f;
    n = shape_parts(block, state, 0, b);
    for (m = 0; m < n; m++)
        if (b[m].lo[0] <= 0.5f && 0.5f <= b[m].hi[0] && b[m].lo[2] <= 0.5f && 0.5f <= b[m].hi[2] &&
            b[m].hi[1] > top)
            top = b[m].hi[1];
    return top < 0.0f || top > 1.0f ? 1.0f : top;
}
