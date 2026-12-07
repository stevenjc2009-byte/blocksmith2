#include "item_zoom.h"

#include "item.h"

bool zoom_held(int id)
{
    return id == ITEM_ZOOM_LENS;
}

const Mat4 *zoom_proj(Mat4 *scratch, const Mat4 *proj, int id)
{
    if (!zoom_held(id))
        return proj;
    *scratch = *proj;
    scratch->m[0][1] *= ZOOM_FACTOR; /* clip x from view y */
    scratch->m[1][0] *= ZOOM_FACTOR; /* clip y from view x */
    return scratch;
}
