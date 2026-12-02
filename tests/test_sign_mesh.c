#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "font.h"
#include "mesh.h"
#include "sign.h"
#include "sign_mesh.h"
#include "test.h"

/* Row 7-10: a sign's words in the world. The letters' pictures in the
 * block picture match the font; each letter is a square on the board's
 * side, just out from it, turned to face out (counter-clockwise from
 * outside, so culled from behind), read left to right and top to bottom as
 * seen from in front, centred, inside the board; only the nearest signs in
 * reach whose block is still a sign are drawn. */

#define L 64
#define NEAR 1e-4

static World s_w;
static Signs s_ss;
static Sign s_one;
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static MeshVertex s_v[SIGN_MESH_VERTS];

/* The font's letters: in order, each one the font draws; ' ' and the rest
 * none. */
static void test_glyph_index(void)
{
    CHECK_EQ_INT(FONT_GLYPHS, 39);
    CHECK_EQ_INT(font_glyph_index('0'), 0);
    CHECK_EQ_INT(font_glyph_index('9'), 9);
    CHECK_EQ_INT(font_glyph_index('-'), 10);
    CHECK_EQ_INT(font_glyph_index('A'), 11);
    CHECK_EQ_INT(font_glyph_index('Z'), 36);
    CHECK_EQ_INT(font_glyph_index('.'), 37); /* a server's address (row 9-15) */
    CHECK_EQ_INT(font_glyph_index(':'), FONT_GLYPHS - 1);
    CHECK_EQ_INT(font_glyph_rows(37)[6] != 0 && font_glyph_rows(37)[0] == 0, 1); /* a dot at the foot */
    CHECK_EQ_INT(font_glyph_rows(38)[1] != 0 && font_glyph_rows(38)[3] == 0 && font_glyph_rows(38)[5] != 0, 1);
    CHECK_EQ_INT(font_glyph_index(' '), -1);
    CHECK_EQ_INT(font_glyph_index('a'), -1);
    CHECK_EQ_INT(font_glyph_index('\0'), -1);
    CHECK_EQ_INT(font_glyph_rows(-1) == NULL && font_glyph_rows(FONT_GLYPHS) == NULL, 1);
    CHECK_EQ_INT(font_glyph_rows(font_glyph_index('I'))[0] != 0, 1);
}

/* Every letter's picture: FONT_W by FONT_H texels, white (row 9-16) and solid where
 * the font has a pixel, clear where it has none. */
static void test_glyph_pictures(void)
{
    int g, x, y, bad = 0;

    blocktex_build(s_atlas);
    for (g = 0; g < FONT_GLYPHS; g++) {
        const unsigned char *row = font_glyph_rows(g);
        float uv[4];
        int left, top;

        blocktex_glyph_uv(g, uv);
        /* pulled in by BLOCKTEX_INSET at each edge, as every tile's */
        CHECK_NEAR((uv[2] - uv[0]) * BLOCKTEX_SIZE, FONT_W - 2.0 * BLOCKTEX_INSET * BLOCKTEX_SIZE, 0.01);
        CHECK_NEAR((uv[3] - uv[1]) * BLOCKTEX_HEIGHT, FONT_H - 2.0 * BLOCKTEX_INSET_V * BLOCKTEX_HEIGHT, 0.01);
        left = (int)floorf(uv[0] * BLOCKTEX_SIZE + 0.5f);
        top = (int)floorf((1.0f - uv[3]) * BLOCKTEX_HEIGHT + 0.5f);
        CHECK_EQ_INT(left / BLOCKTEX_TILE == (left + FONT_W - 1) / BLOCKTEX_TILE, 1); /* one tile */
        CHECK_EQ_INT((top / BLOCKTEX_TILE) * BLOCKTEX_PER_ROW + left / BLOCKTEX_TILE >= TILE_GLYPHS, 1);
        for (y = 0; y < FONT_H; y++)
            for (x = 0; x < FONT_W; x++) {
                uint32_t t = s_atlas[(top + y) * BLOCKTEX_SIZE + left + x];
                bool ink = (row[y] & (0x10 >> x)) != 0;

                if (ink ? t != 0xFFFFFFFFu : (t & 0xFF) != 0) /* row 9-16: white ink */
                    bad++;
            }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(TILE_COUNT <= BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW, 1);
    /* The board: solid all over (the letters' clear texels show it). */
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            int tx = (TILE_SIGN % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x;
            int ty = (TILE_SIGN / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y;

            if ((s_atlas[ty * BLOCKTEX_SIZE + tx] & 0xFF) != 0xFF)
                bad++;
        }
    CHECK_EQ_INT(bad, 0);
}

/* The way out of face f, and the way to the right and up seen from out
 * there (mesh_face_corner()). */
static void face_axes(int f, float n[3], float right[3])
{
    const signed char *c0 = mesh_face_corner(f, 0), *c1 = mesh_face_corner(f, 1);
    int i;

    n[0] = (float)block_face_dx(f);
    n[1] = 0.0f;
    n[2] = (float)block_face_dz(f);
    for (i = 0; i < 3; i++)
        right[i] = (float)(c1[i] - c0[i]);
}

/* Where the middle of letter k (six vertices on) is: its distance to the
 * right along the face from the sign block's low corner, and its height. */
static void letter_mid(const MeshVertex *v, const float right[3], float *across, float *up)
{
    float mx = 0.0f, my = 0.0f, mz = 0.0f;
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        mx += v[i].x / MESH_FACE_VERTS;
        my += v[i].y / MESH_FACE_VERTS;
        mz += v[i].z / MESH_FACE_VERTS;
    }
    *across = mx * right[0] + mz * right[2];
    *up = my;
}

static void test_letters(void)
{
    static const int k_faces[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };
    int k, i, n;

    memset(&s_one, 0, sizeof s_one);
    s_one.used = true;
    s_one.x = 10;
    s_one.y = L;
    s_one.z = -3;
    sign_set_text(&s_one, "AB C\nI\n\nWWWWWWWWWWWW");
    for (k = 0; k < 4; k++) {
        int f = k_faces[k], out_bad = 0, turn_bad = 0, uv_bad = 0;
        float nrm[3], right[3], a0, a1, a2, u0, u1, u2, plane;

        face_axes(f, nrm, right);
        n = sign_mesh_letters(&s_one, f, s_v);
        CHECK_EQ_INT(n, (3 + 1 + SIGN_LINE_MAX) * MESH_FACE_VERTS); /* no square for a space */
        /* Every vertex just out from the board, and inside it. */
        plane = nrm[0] != 0.0f ? (nrm[0] > 0 ? 11.0f : 10.0f) : (nrm[2] > 0 ? -2.0f : -3.0f);
        for (i = 0; i < n; i++) {
            float d = nrm[0] != 0.0f ? s_v[i].x : s_v[i].z;
            float side = nrm[0] != 0.0f ? s_v[i].z : s_v[i].x;
            float lo = nrm[0] != 0.0f ? -3.0f : 10.0f;

            if (fabsf(d - (plane + SIGN_MESH_LIFT * (nrm[0] + nrm[2]))) > NEAR || side <= lo ||
                side >= lo + 1.0f || s_v[i].y <= L || s_v[i].y >= L + 1)
                out_bad++;
            if (s_v[i].r != 0.0f || s_v[i].g != 0.0f || s_v[i].b != 0.0f) /* row 9-16: white ink drawn black */
                out_bad++;
        }
        CHECK_EQ_INT(out_bad, 0);
        /* Each triangle counter-clockwise seen from out in front. */
        for (i = 0; i < n; i += 3) {
            float e1[3] = { s_v[i + 1].x - s_v[i].x, s_v[i + 1].y - s_v[i].y, s_v[i + 1].z - s_v[i].z };
            float e2[3] = { s_v[i + 2].x - s_v[i].x, s_v[i + 2].y - s_v[i].y, s_v[i + 2].z - s_v[i].z };
            float c[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                           e1[0] * e2[1] - e1[1] * e2[0] };

            if (c[0] * nrm[0] + c[1] * nrm[1] + c[2] * nrm[2] <= 0.0f)
                turn_bad++;
        }
        CHECK_EQ_INT(turn_bad, 0);
        /* Left to right: A, B, C; the next line lower; "I" centred. */
        letter_mid(s_v, right, &a0, &u0);
        letter_mid(s_v + MESH_FACE_VERTS, right, &a1, &u1);
        letter_mid(s_v + 2 * MESH_FACE_VERTS, right, &a2, &u2);
        CHECK_EQ_INT(a0 < a1 && a1 < a2, 1);
        CHECK_NEAR(u0, u2, NEAR);
        letter_mid(s_v + 3 * MESH_FACE_VERTS, right, &a1, &u1);
        CHECK_EQ_INT(u1 < u0, 1);
        CHECK_NEAR(u0 - u1, (float)SIGN_MESH_LINE / SIGN_MESH_PIXELS, NEAR);
        {
            float mid = (nrm[0] != 0.0f ? -3.0f : 10.0f) + 0.5f; /* the board's middle */

            mid = mid * (right[0] + right[2]);
            CHECK_NEAR(a1, mid, NEAR);
        }
        /* The four lines' middles are the board's: line 0's top and line 3's bottom even. */
        letter_mid(s_v + 4 * MESH_FACE_VERTS, right, &a2, &u2);
        CHECK_NEAR((u0 + u2) / 2.0f, L + 0.5f, NEAR);
        /* Each square shows its letter's picture, the right way up and round. */
        for (i = 0; i < n; i += MESH_FACE_VERTS) {
            static const char k_order[] = "ABCIWWWWWWWWWWWW";
            float uv[4], lo_u = 9.0f, hi_u = -9.0f, lo_v = 9.0f, hi_v = -9.0f, mid_at, mid_up;
            int j, g = font_glyph_index(k_order[i / MESH_FACE_VERTS]);

            blocktex_glyph_uv(g, uv);
            for (j = 0; j < MESH_FACE_VERTS; j++) {
                const MeshVertex *v = &s_v[i + j];

                lo_u = v->u < lo_u ? v->u : lo_u;
                hi_u = v->u > hi_u ? v->u : hi_u;
                lo_v = v->v < lo_v ? v->v : lo_v;
                hi_v = v->v > hi_v ? v->v : hi_v;
            }
            if (fabsf(lo_u - uv[0]) > NEAR || fabsf(hi_u - uv[2]) > NEAR || fabsf(lo_v - uv[1]) > NEAR ||
                fabsf(hi_v - uv[3]) > NEAR)
                uv_bad++;
            letter_mid(&s_v[i], right, &mid_at, &mid_up);
            for (j = 0; j < MESH_FACE_VERTS; j++) { /* the left edge gets the left u, the top the top v */
                const MeshVertex *v = &s_v[i + j];
                float at = v->x * right[0] + v->z * right[2];

                if ((at < mid_at) != (fabsf(v->u - uv[0]) < NEAR) || (v->y > mid_up) != (fabsf(v->v - uv[3]) < NEAR))
                    uv_bad++;
            }
        }
        CHECK_EQ_INT(uv_bad, 0);
    }
    /* A full line fits the board. */
    sign_set_text(&s_one, "WWWWWWWWWWWW");
    CHECK_EQ_INT(SIGN_LINE_MAX * (FONT_W + 1) - 1 < SIGN_MESH_PIXELS, 1);
    CHECK_EQ_INT(SIGN_LINES * SIGN_MESH_LINE < SIGN_MESH_PIXELS, 1);
    /* Nothing written: nothing drawn. */
    sign_set_text(&s_one, "");
    CHECK_EQ_INT(sign_mesh_letters(&s_one, FACE_POS_X, s_v), 0);
}

/* Which signs are drawn. */
static void test_build(void)
{
    int i, n;

    test_world_cleared(&s_w);
    sign_init(&s_ss);
    world_set(&s_w, 0, L, 0, BLOCK_SIGN_WEST);
    sign_write(&s_ss, 0, L, 0, "AB");
    n = sign_mesh_build(&s_ss, &s_w, 3.5f, L + 1.6f, 0.5f, s_v);
    CHECK_EQ_INT(n, 2 * MESH_FACE_VERTS);
    CHECK_NEAR(s_v[0].x, 0.0f - SIGN_MESH_LIFT, NEAR); /* on its -x side: the board's */
    /* Words where the block is no longer a sign: not drawn. */
    sign_write(&s_ss, 2, L, 0, "CD");
    world_set(&s_w, 2, L, 0, BLOCK_STONE);
    CHECK_EQ_INT(sign_mesh_build(&s_ss, &s_w, 3.5f, L + 1.6f, 0.5f, s_v), 2 * MESH_FACE_VERTS);
    world_set(&s_w, 2, L, 0, BLOCK_SIGN);
    CHECK_EQ_INT(sign_mesh_build(&s_ss, &s_w, 3.5f, L + 1.6f, 0.5f, s_v), 4 * MESH_FACE_VERTS);
    /* Out of reach: not drawn. */
    CHECK_EQ_INT(sign_mesh_build(&s_ss, &s_w, 3.5f + SIGN_MESH_REACH + 2, L + 1.6f, 0.5f, s_v), 0);
    /* Outside the loaded world (air there): not drawn, and nothing else breaks. */
    sign_write(&s_ss, 500, L, 0, "EF");
    CHECK_EQ_INT(sign_mesh_build(&s_ss, &s_w, 499.5f, L + 1.6f, 0.5f, s_v), 0);
    /* More than SIGN_MESH_SIGNS in reach: the nearest of them. */
    sign_init(&s_ss);
    for (i = 0; i < SIGN_MESH_SIGNS + 6; i++) {
        world_set(&s_w, -i, L, 5, BLOCK_SIGN_SOUTH);
        sign_write(&s_ss, -i, L, 5, i < SIGN_MESH_SIGNS ? "A" : "WW"); /* the far ones: two letters */
    }
    n = sign_mesh_build(&s_ss, &s_w, 0.5f, L + 1.6f, 7.5f, s_v);
    CHECK_EQ_INT(n, SIGN_MESH_SIGNS * MESH_FACE_VERTS);
    /* The same from the far end: the far ones are the near ones now. */
    n = sign_mesh_build(&s_ss, &s_w, -(SIGN_MESH_SIGNS + 5) + 0.5f, L + 1.6f, 7.5f, s_v);
    CHECK_EQ_INT(n, (6 * 2 + SIGN_MESH_SIGNS - 6) * MESH_FACE_VERTS);
    /* Every sign full: still inside SIGN_MESH_VERTS. */
    for (i = 0; i < SIGN_MESH_SIGNS + 6; i++)
        sign_write(&s_ss, -i, L, 5, "WWWWWWWWWWWW\nWWWWWWWWWWWW\nWWWWWWWWWWWW\nWWWWWWWWWWWW");
    CHECK_EQ_INT(sign_mesh_build(&s_ss, &s_w, 0.5f, L + 1.6f, 7.5f, s_v), SIGN_MESH_VERTS);
    for (i = 0; i < SIGN_MESH_SIGNS + 6; i++)
        world_set(&s_w, -i, L, 5, BLOCK_AIR);
    world_set(&s_w, 0, L, 0, BLOCK_AIR);
    world_set(&s_w, 2, L, 0, BLOCK_AIR);
}

void test_sign_mesh(void)
{
    test_glyph_index();
    test_glyph_pictures();
    test_letters();
    test_build();
}
