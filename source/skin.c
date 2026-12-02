#include <stdbool.h>

#include "block.h"
#include "blocktex_internal.h"
#include "skin.h"

/* The player figure's skin (skin.h), row 7-08. */

const SkinLook skin_default = { 0xC69070u, 0x4A3020u, 0x3050C0u, 0x2A9A9Au,
                                0x3040A0u, 0x505050u, SKIN_STYLE_SHORT };

/* Colour c (0xRRGGBB) scaled to pct % and moved by d. */
static uint32_t shade(uint32_t c, int d, int pct)
{
    return rgb((int)((c >> 16) & 0xFF) * pct / 100 + d, (int)((c >> 8) & 0xFF) * pct / 100 + d,
               (int)(c & 0xFF) * pct / 100 + d);
}

/* Cloth and hair: a little texture from the texel's place. */
static uint32_t cloth(uint32_t c, int x, int y, uint32_t seed)
{
    return shade(c, wobble(hash3((uint32_t)x, (uint32_t)y, seed), 6), 100);
}

/* Row 7-09: is (lx, ly) of the head's square q (0 the face, 1 a side, 2
 * the back, 3 the top) hair in style? Never on the eyes, nose or mouth. */
static bool is_hair(int style, int q, int lx, int ly)
{
    bool edge = lx == 0 || lx == 7; /* the face's sides */

    switch (style) {
    case SKIN_STYLE_LONG: /* down the back and the face's sides, over the ears */
        return q == 0 ? ly < 2 || (ly < 7 && edge) : q == 1 ? ly < 2 || lx < 5 : true;
    case SKIN_STYLE_BUZZ: /* close to the head */
        return q == 0 ? ly < 1 : q == 1 ? ly < 1 || (lx < 2 && ly < 4) : q == 2 ? ly < 3 : true;
    case SKIN_STYLE_FRINGE: /* down over the brow */
        return q == 0 ? ly < 3 || (ly < 5 && edge) : q == 1 ? ly < 3 || (lx < 3 && ly < 6)
                                                   : q == 2 ? ly < 6 : true;
    case SKIN_STYLE_BALD:
        return false;
    default: /* SHORT, as row 7-08 drew it */
        return q == 0 ? ly < 2 || (ly == 2 && edge) : q == 1 ? ly < 2 || (lx < 3 && ly < 6)
                                                    : q == 2 ? ly < 6 : true;
    }
}

/* The head: the face, a side, the back, the top (8 by 8 each). */
static uint32_t head(const SkinLook *k, int x, int y)
{
    int q = (x / 8) + (y / 8) * 2, lx = x % 8, ly = y % 8;

    if (is_hair(k->style, q, lx, ly))
        return cloth(k->hair, x, y, 801 + (uint32_t)q);
    switch (q) {
    case 0: /* the face, as seen from in front */
        if (ly == 3 && (lx == 1 || lx == 6))
            return rgb(240, 240, 240); /* the whites of the eyes */
        if (ly == 3 && (lx == 2 || lx == 5))
            return shade(k->eyes, 0, 100);
        if (ly == 4 && (lx == 3 || lx == 4))
            return shade(k->skin, 0, 85); /* the nose */
        if (ly == 6 && lx >= 2 && lx <= 5)
            return shade(k->skin, 0, 60); /* the mouth */
        return shade(k->skin, 0, 100);
    case 1: /* a side: the back of the head on the left, the face's side on the right */
        if (lx == 4 && (ly == 4 || ly == 5))
            return shade(k->skin, 0, 85); /* the ear */
        return shade(k->skin, 0, 100);
    default: /* the back's neck, a bald top */
        return shade(k->skin, 0, 100);
    }
}

/* The body: shirt, an open collar, the trousers' belt along the bottom. */
static uint32_t body(const SkinLook *k, int x, int y)
{
    if (x < 8 && y == 0 && (x == 3 || x == 4))
        return shade(k->skin, 0, 100); /* the collar */
    if (y == 11 || (y >= 12 && x >= 8))
        return cloth(k->trousers, x, y, 811);
    return cloth(k->shirt, x, y, 812);
}

/* An arm (columns 0..7): short sleeves, then bare to the hand. A leg
 * (columns 8..15): trousers, then shoes. */
static uint32_t limbs(const SkinLook *k, int x, int y)
{
    if (x < 8) {
        if (y >= 12)
            return x < 4 ? cloth(k->shirt, x, y, 821) : shade(k->skin, 0, 90);
        if (y < 4)
            return cloth(k->shirt, x, y, 821);
        return shade(k->skin, 0, y == 11 ? 90 : 100);
    }
    if (y >= 12)
        return x < 12 ? cloth(k->trousers, x, y, 822) : cloth(k->shoes, x, y, 823);
    return y < 9 ? cloth(k->trousers, x, y, 822) : cloth(k->shoes, x, y, 823);
}

uint32_t skin_texel(const SkinLook *look, int tile, int x, int y)
{
    switch (tile) {
    case TILE_SKIN_HEAD:  return head(look, x, y);
    case TILE_SKIN_BODY:  return body(look, x, y);
    case TILE_SKIN_LIMBS: return limbs(look, x, y);
    default:              return 0xFF00FFFFu;
    }
}

/* Each face's square, [part kind][face]: x0, y0, x1, y1. Kind 0 the head,
 * 1 the body, 2 an arm, 3 a leg. FACE_* order: +x, -x, top, bottom, +z
 * (the back), -z (the front). */
static const signed char k_rect[4][FACE_COUNT][4] = {
    { { 8, 0, 16, 8 }, { 8, 0, 16, 8 }, { 8, 8, 16, 16 }, { 0, 7, 8, 8 }, { 0, 8, 8, 16 }, { 0, 0, 8, 8 } },
    { { 8, 0, 12, 12 }, { 8, 0, 12, 12 }, { 0, 12, 8, 16 }, { 8, 12, 16, 16 }, { 8, 0, 16, 12 },
      { 0, 0, 8, 12 } },
    { { 0, 0, 4, 12 }, { 0, 0, 4, 12 }, { 0, 12, 4, 16 }, { 4, 12, 8, 16 }, { 4, 0, 8, 12 }, { 4, 0, 8, 12 } },
    { { 8, 0, 12, 12 }, { 8, 0, 12, 12 }, { 8, 12, 12, 16 }, { 12, 12, 16, 16 }, { 12, 0, 16, 12 },
      { 12, 0, 16, 12 } },
};
static const unsigned char k_kind[SKIN_PARTS] = { 0, 1, 2, 2, 3, 3 };
static const unsigned char k_tile[4] = { TILE_SKIN_HEAD, TILE_SKIN_BODY, TILE_SKIN_LIMBS, TILE_SKIN_LIMBS };

int skin_face(int part, int face, int rect[4])
{
    int i;

    if (part < 0 || part >= SKIN_PARTS || face < 0 || face >= FACE_COUNT)
        return -1;
    for (i = 0; i < 4; i++)
        rect[i] = k_rect[k_kind[part]][face][i];
    return k_tile[k_kind[part]];
}

int skin_first_tile(int skin)
{
    if (skin < 1 || skin > TILE_REMOTE_SKINS)
        return TILE_SKIN_HEAD;
    return TILE_REMOTE_SKIN_FIRST + (skin - 1) * (TILE_SKIN_LIMBS - TILE_SKIN_HEAD + 1);
}

void skin_face_uv(int part, int face, float uv[4])
{
    skin_face_uv_at(part, face, TILE_SKIN_HEAD, uv);
}

void skin_face_uv_at(int part, int face, int first, float uv[4])
{
    int r[4], tile = skin_face(part, face, r);
    float u;

    if (tile < 0) { /* out of range: the face, never a stray tile */
        face = FACE_NEG_Z;
        tile = skin_face(SKIN_HEAD, face, r);
    }
    blocktex_sub_uv(tile - TILE_SKIN_HEAD + first, r[0], r[1], r[2], r[3], uv);
    if (face == FACE_NEG_X) { /* its left is the front: the other way round */
        u = uv[0];
        uv[0] = uv[2];
        uv[2] = u;
    }
}

void skin_paint_at(uint32_t *atlas, const SkinLook *look, int first)
{
    int tile, x, y;

    for (tile = TILE_SKIN_HEAD; tile <= TILE_SKIN_LIMBS; tile++) {
        int at = first + tile - TILE_SKIN_HEAD;
        int left = (at % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
        int top = (at / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                atlas[(top + y) * BLOCKTEX_SIZE + left + x] = skin_texel(look, tile, x, y);
    }
}

void skin_paint(uint32_t *atlas, const SkinLook *look)
{
    skin_paint_at(atlas, look, TILE_SKIN_HEAD);
}
