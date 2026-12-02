#ifndef BLOCKTEX_TAG_H
#define BLOCKTEX_TAG_H

/* Row 9-16: the name tag's box (remoteplayer.h): white, see-through
 * (BLOCKTEX_TAG_ALPHA, over the alpha test's cut), in the glyph tiles'
 * last cell, which no letter uses (blocktex_sign.c). */
#define BLOCKTEX_TAG_ALPHA 0x90

/* Its texture rectangle, as blocktex_sub_uv(). */
void blocktex_tag_uv(float uv[4]);

#endif
