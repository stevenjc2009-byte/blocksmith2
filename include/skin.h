#ifndef SKIN_H
#define SKIN_H

#include <stdint.h>

#include "blocktex.h"

/* Row 7-08: the player figure's skin, drawn in code like the block tiles.
 * A look is a handful of colours; skin_texel() paints the three skin
 * tiles (TILE_SKIN_HEAD, TILE_SKIN_BODY, TILE_SKIN_LIMBS) from one, and
 * skin_face() says which part of which tile goes on each face of each of
 * the figure's boxes (figure.h). The figure only asks skin_face(), so row
 * 7-09 (choose your look) can paint another look into the atlas with
 * skin_paint() and the figure needs nothing new. Pure C, no 3DS calls.
 *
 * The head tile is four 8 by 8 squares: the face (top left), a side (top
 * right: its left the back of the head, its right the front), the back
 * (bottom left), the top (bottom right). The body tile: the front (8 by
 * 12, top left), the back (top right, its first 4 columns also the
 * sides), the top and the bottom (8 by 4, under them). The limbs tile: an
 * arm's side and front and a leg's side and front (4 by 12 each, left to
 * right), and under them the arm's top and bottom and the leg's top and
 * bottom (4 by 4 each). */

/* The figure's boxes, in figure.h's order. */
enum {
    SKIN_HEAD,
    SKIN_BODY,
    SKIN_ARM_R,
    SKIN_ARM_L,
    SKIN_LEG_R,
    SKIN_LEG_L,
    SKIN_PARTS
};

/* Row 7-09's hair styles: SHORT as row 7-08 drew it; LONG down the back
 * and framing the face; BUZZ cut close; FRINGE over the brow; BALD. */
enum {
    SKIN_STYLE_SHORT,
    SKIN_STYLE_LONG,
    SKIN_STYLE_BUZZ,
    SKIN_STYLE_FRINGE,
    SKIN_STYLE_BALD,
    SKIN_STYLES
};

/* Colours as 0xRRGGBB; style a SKIN_STYLE_* (row 7-09; out of range: SHORT). */
typedef struct {
    uint32_t skin, hair, eyes, shirt, trousers, shoes;
    int style;
} SkinLook;

/* Out of the box: light brown skin, dark brown hair, blue eyes, a teal
 * shirt, blue trousers, grey shoes, short hair. */
extern const SkinLook skin_default;

/* The texel (0xRRGGBBAA, solid) at (x, y), 0..15 from the top left, of
 * skin tile tile in look; a loud magenta for any other tile. */
uint32_t skin_texel(const SkinLook *look, int tile, int x, int y);

/* Part part's face face (FACE_*): its tile, and in rect the texels it
 * takes, x0, y0, x1, y1 (one past the end) from the tile's top left.
 * -1 for a part or face out of range. */
int skin_face(int part, int face, int rect[4]);

/* The same as texture coordinates (blocktex_sub_uv()), turned for the
 * face: the -x side shows its square the other way round, so both sides
 * have the front of the head towards the face. */
void skin_face_uv(int part, int face, float uv[4]);

/* Paint look's three tiles into atlas (blocktex_build()'s picture). */
void skin_paint(uint32_t *atlas, const SkinLook *look);

/* Other players wear their own looks: skin 0 is the one above
 * (TILE_SKIN_HEAD, the next two after it), skin n from 1 to
 * TILE_REMOTE_SKINS the n-th set of three tiles from
 * TILE_REMOTE_SKIN_FIRST. skin_first_tile() is a skin's head tile (any
 * other number: skin 0's); skin_paint_at() paints look's three tiles
 * starting at tile first; skin_face_uv_at() is skin_face_uv() on the
 * tiles from first. */
int skin_first_tile(int skin);
void skin_paint_at(uint32_t *atlas, const SkinLook *look, int first);
void skin_face_uv_at(int part, int face, int first, float uv[4]);

#endif
