#include "blocktex_internal.h"

/* shp-: the shaped blocks' own tile (shape.h). The rest wear their
 * material's tiles. */

/* The oak trapdoor: boards running across (seams on rows 5 and 10) in a
 * darker frame two texels wide all round, two iron hinge straps on the
 * left (rows 3-4 and 11-12, columns 2-6) lit along their top. Every texel
 * drawn: it is a solid hatch. */
static uint32_t trapdoor(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 140), 6);

    if (x >= 2 && x <= 6 && (y == 3 || y == 4 || y == 11 || y == 12))
        return y == 3 || y == 11 ? rgb(148, 148, 154) : rgb(86, 86, 92);
    if (x <= 1 || x >= 14 || y <= 1 || y >= 14)
        d -= 22;
    else if (y == 5 || y == 10)
        d -= 14;
    return rgb(178 + d, 138 + d, 84 + d * 6 / 10);
}

uint32_t blocktex_shape_texel(int tile, int x, int y)
{
    (void)tile; /* TILE_TRAPDOOR, the only one */
    return trapdoor(x, y);
}
