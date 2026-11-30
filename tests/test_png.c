#include <string.h>

#include "png.h"
#include "test.h"

/* Row 7-12: reading PNG pictures (png.h), each colour type and bit depth
 * the reader takes, through png_encode_raw(), and each of the five row
 * filters, in pictures made by Python's zlib and checked with Pillow.
 * test_png_bad.c has the pictures it turns down and the writer's round
 * trip. */

/* F_RGB: 144 bytes, filters 0 1 2 3 4 by row */
static const uint8_t F_RGB[144] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x05,
    0x08, 0x02, 0x00, 0x00, 0x00, 0xE9, 0x3A, 0x0A, 0xB1, 0x00, 0x00, 0x00,
    0x57, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0x60, 0x60, 0x60, 0xD0,
    0x60, 0x66, 0x08, 0x60, 0x63, 0xA8, 0xE0, 0x64, 0x58, 0xC0, 0xC3, 0x70,
    0x82, 0x9F, 0x81, 0x91, 0xDD, 0x08, 0x28, 0xC4, 0x8B, 0x8C, 0x98, 0x80,
    0x42, 0xEC, 0x46, 0xBC, 0xEC, 0x46, 0x52, 0xEC, 0x46, 0xEA, 0xEC, 0x46,
    0x26, 0xEC, 0x46, 0x8E, 0xCC, 0x7C, 0x29, 0x0C, 0x12, 0xD2, 0x52, 0x12,
    0xD2, 0x8A, 0x12, 0xD2, 0xEA, 0x12, 0xD2, 0x7A, 0x12, 0xD2, 0x26, 0x2C,
    0x20, 0x55, 0xCC, 0xBC, 0xEC, 0xCC, 0x52, 0xEC, 0xCC, 0xEA, 0xEC, 0xCC,
    0x26, 0x40, 0x04, 0x00, 0xD3, 0x39, 0x09, 0x50, 0xBB, 0x9A, 0xA5, 0x02,
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};
/* F_RGBA: 132 bytes, filters 0 1 2 3 4 by row */
static const uint8_t F_RGBA[132] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05,
    0x08, 0x06, 0x00, 0x00, 0x00, 0x62, 0xAD, 0x4D, 0xDB, 0x00, 0x00, 0x00,
    0x4B, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x35, 0xCA, 0xAB, 0x11, 0x80,
    0x40, 0x10, 0x04, 0xD1, 0xE6, 0x13, 0xC2, 0xE9, 0xD5, 0xA7, 0xD1, 0x13,
    0x12, 0x01, 0x5C, 0x42, 0x64, 0x40, 0x06, 0x44, 0x02, 0xFA, 0x2C, 0x6B,
    0x61, 0x8A, 0x2A, 0xC4, 0x33, 0x5D, 0x0D, 0xF0, 0x08, 0xCE, 0x06, 0xC7,
    0x0E, 0xDB, 0x80, 0xB8, 0x45, 0xB9, 0x7E, 0xA3, 0x43, 0xA2, 0x62, 0xD5,
    0x94, 0x13, 0x8D, 0x35, 0xA2, 0xF6, 0x88, 0xC5, 0xD4, 0xE7, 0xEF, 0xC0,
    0x07, 0x3E, 0x50, 0xBE, 0xEA, 0xAE, 0x18, 0x40, 0x73, 0x7C, 0xD1, 0xA8,
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};
/* F_PAL2: 104 bytes, filters 0 1 2 3 4 by row */
static const uint8_t F_PAL2[104] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x05,
    0x02, 0x03, 0x00, 0x00, 0x00, 0xF4, 0xF4, 0x1E, 0x4B, 0x00, 0x00, 0x00,
    0x0C, 0x50, 0x4C, 0x54, 0x45, 0x0A, 0x14, 0x1E, 0xC8, 0x64, 0x00, 0x00,
    0xFF, 0x80, 0xFA, 0xFA, 0xFA, 0x83, 0x7D, 0x43, 0x70, 0x00, 0x00, 0x00,
    0x17, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0x90, 0x96, 0x60, 0xDC,
    0xF8, 0x9F, 0x29, 0x2B, 0x83, 0x79, 0x89, 0x0F, 0x4B, 0xD6, 0x5F, 0x00,
    0x20, 0xEB, 0x05, 0x17, 0x18, 0x08, 0x2D, 0x33, 0x00, 0x00, 0x00, 0x00,
    0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};

static uint32_t s_px[64 * 64];
static uint8_t s_file[1024];

static uint32_t rgba(unsigned r, unsigned g, unsigned b, unsigned a)
{
    return (uint32_t)r << 24 | (uint32_t)g << 16 | (uint32_t)b << 8 | a;
}

/* The pixels the Python-made pictures hold (its rgb_px() and the rest). */
static uint32_t rgb_px(int x, int y)
{
    return rgba((unsigned)(x * 40 + y * 7) & 255, (unsigned)(y * 50 + x * 3) & 255,
                (unsigned)(x * y * 13) & 255, 255);
}

static uint32_t rgba_px(int x, int y)
{
    return rgba((unsigned)(x * 60), (unsigned)(y * 60), (unsigned)(x * y * 20),
                (unsigned)(255 - x * 30 - y * 10));
}

static const uint8_t PAL[12] = { 10, 20, 30, 200, 100, 0, 0, 255, 128, 250, 250, 250 };

static uint32_t pal_px(int x, int y)
{
    int i = (x + 2 * y) % 4;

    return rgba(PAL[3 * i], PAL[3 * i + 1], PAL[3 * i + 2], 255);
}

/* Decode a copy of the n bytes at f (png_decode() works in its input). */
static int decode(const uint8_t *f, size_t n, int *w, int *h)
{
    static uint8_t work[1024];

    memcpy(work, f, n);
    return png_decode(work, n, s_px, 64, 64, w, h);
}

/* How many of the w x h pixels decoded are not what px() says. */
static int wrong(int w, int h, uint32_t (*px)(int x, int y))
{
    int x, y, bad = 0;

    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            bad += s_px[y * w + x] != px(x, y);
    return bad;
}

/* Rows filtered 0, 1, 2, 3, 4 from the top (Sub, Up, Average, Paeth),
 * squeezed with dynamic codes: what a paint program writes. */
static void test_filters(void)
{
    int w, h;

    CHECK_EQ_INT(decode(F_RGB, sizeof F_RGB, &w, &h), PNG_OK);
    CHECK_EQ_INT(w == 6 && h == 5, 1);
    CHECK_EQ_INT(wrong(6, 5, rgb_px), 0);
    CHECK_EQ_INT(decode(F_RGBA, sizeof F_RGBA, &w, &h), PNG_OK);
    CHECK_EQ_INT(w == 4 && h == 5, 1);
    CHECK_EQ_INT(wrong(4, 5, rgba_px), 0);
    /* 2 bits a pixel: the filters work on whole bytes, one to the left. */
    CHECK_EQ_INT(decode(F_PAL2, sizeof F_PAL2, &w, &h), PNG_OK);
    CHECK_EQ_INT(w == 7 && h == 5, 1);
    CHECK_EQ_INT(wrong(7, 5, pal_px), 0);
}

/* A w x 1 picture of one row (its filter byte 0 first) through
 * png_encode_raw() and png_decode(): PNG_OK or why not. */
static int one_row(int w, int depth, int ctype, const uint8_t *row, size_t n,
                   const uint8_t *plte, int plte_n, const uint8_t *trns, int trns_n)
{
    uint8_t raw[64];
    size_t size;
    int dw, dh, r;

    raw[0] = 0;
    memcpy(raw + 1, row, n);
    size = png_encode_raw(s_file, sizeof s_file, w, 1, depth, ctype, raw, n + 1, plte, plte_n,
                          trns, trns_n);
    if (size == 0)
        return 99;
    memset(s_px, 0xA5, sizeof s_px);
    r = decode(s_file, size, &dw, &dh);
    return r == PNG_OK && (dw != w || dh != 1) ? 98 : r;
}

static void test_grey(void)
{
    static const uint8_t KEY[2] = { 0, 128 };

    CHECK_EQ_INT(one_row(3, 8, 0, (const uint8_t[]){ 0, 128, 255 }, 3, NULL, 0, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(0, 0, 0, 255) && s_px[1] == rgba(128, 128, 128, 255), 1);
    CHECK_EQ_INT(s_px[2] == rgba(255, 255, 255, 255), 1);
    /* tRNS: grey 128 is see-through. */
    CHECK_EQ_INT(one_row(3, 8, 0, (const uint8_t[]){ 0, 128, 255 }, 3, NULL, 0, KEY, 2), PNG_OK);
    CHECK_EQ_INT((s_px[0] & 0xFF) == 255 && s_px[1] == rgba(128, 128, 128, 0), 1);
    /* 1, 2 and 4 bits a pixel, stretched to 0 .. 255. */
    CHECK_EQ_INT(one_row(4, 1, 0, (const uint8_t[]){ 0xB0 }, 1, NULL, 0, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(255, 255, 255, 255) && s_px[1] == rgba(0, 0, 0, 255), 1);
    CHECK_EQ_INT(s_px[2] == rgba(255, 255, 255, 255) && s_px[3] == s_px[2], 1);
    CHECK_EQ_INT(one_row(4, 2, 0, (const uint8_t[]){ 0x1B }, 1, NULL, 0, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(0, 0, 0, 255) && s_px[1] == rgba(85, 85, 85, 255), 1);
    CHECK_EQ_INT(s_px[2] == rgba(170, 170, 170, 255) && s_px[3] == rgba(255, 255, 255, 255), 1);
    CHECK_EQ_INT(one_row(3, 4, 0, (const uint8_t[]){ 0x0F, 0x50 }, 2, NULL, 0, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(0, 0, 0, 255) && s_px[1] == rgba(255, 255, 255, 255), 1);
    CHECK_EQ_INT(s_px[2], rgba(85, 85, 85, 255));
    /* Grey with alpha. */
    CHECK_EQ_INT(one_row(2, 8, 4, (const uint8_t[]){ 10, 20, 200, 100 }, 4, NULL, 0, NULL, 0),
                 PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(10, 10, 10, 20) && s_px[1] == rgba(200, 200, 200, 100), 1);
}

static void test_colour(void)
{
    static const uint8_t KEY[6] = { 0, 4, 0, 5, 0, 6 };
    static const uint8_t PLTE[9] = { 1, 2, 3, 40, 50, 60, 250, 251, 252 };
    static const uint8_t ALPHA[1] = { 0x80 };

    /* RGB, then with tRNS's colour see-through. */
    CHECK_EQ_INT(one_row(2, 8, 2, (const uint8_t[]){ 1, 2, 3, 4, 5, 6 }, 6, NULL, 0, NULL, 0),
                 PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(1, 2, 3, 255) && s_px[1] == rgba(4, 5, 6, 255), 1);
    CHECK_EQ_INT(one_row(2, 8, 2, (const uint8_t[]){ 1, 2, 3, 4, 5, 6 }, 6, NULL, 0, KEY, 6),
                 PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(1, 2, 3, 255) && s_px[1] == rgba(4, 5, 6, 0), 1);
    /* RGBA. */
    CHECK_EQ_INT(one_row(1, 8, 6, (const uint8_t[]){ 1, 2, 3, 4 }, 4, NULL, 0, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0], rgba(1, 2, 3, 4));
    /* Palette, 8 bits, colour 0 half see-through by tRNS. */
    CHECK_EQ_INT(one_row(3, 8, 3, (const uint8_t[]){ 2, 0, 1 }, 3, PLTE, 3, ALPHA, 1), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(250, 251, 252, 255) && s_px[1] == rgba(1, 2, 3, 0x80), 1);
    CHECK_EQ_INT(s_px[2], rgba(40, 50, 60, 255));
    /* 4 bits, and 1 bit over two bytes. */
    CHECK_EQ_INT(one_row(3, 4, 3, (const uint8_t[]){ 0x10, 0x20 }, 2, PLTE, 3, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(40, 50, 60, 255) && s_px[1] == rgba(1, 2, 3, 255), 1);
    CHECK_EQ_INT(s_px[2], rgba(250, 251, 252, 255));
    CHECK_EQ_INT(one_row(9, 1, 3, (const uint8_t[]){ 0x55, 0x80 }, 2, PLTE, 2, NULL, 0), PNG_OK);
    CHECK_EQ_INT(s_px[0] == rgba(1, 2, 3, 255) && s_px[1] == rgba(40, 50, 60, 255), 1);
    CHECK_EQ_INT(s_px[7] == rgba(40, 50, 60, 255) && s_px[8] == rgba(40, 50, 60, 255), 1);
    /* An index past the palette's end, a palette picture with no palette,
     * more tRNS entries than colours. */
    CHECK_EQ_INT(one_row(2, 8, 3, (const uint8_t[]){ 0, 3 }, 2, PLTE, 3, NULL, 0), PNG_DAMAGED);
    CHECK_EQ_INT(one_row(2, 8, 3, (const uint8_t[]){ 0, 1 }, 2, NULL, 0, NULL, 0), PNG_DAMAGED);
    CHECK_EQ_INT(one_row(2, 8, 3, (const uint8_t[]){ 0, 0 }, 2, PLTE, 1, KEY, 2), PNG_DAMAGED);
    /* A tRNS of the wrong size for RGB, and one where no tRNS may be. */
    CHECK_EQ_INT(one_row(2, 8, 2, (const uint8_t[]){ 1, 2, 3, 4, 5, 6 }, 6, NULL, 0, KEY, 2),
                 PNG_DAMAGED);
    CHECK_EQ_INT(one_row(1, 8, 6, (const uint8_t[]){ 1, 2, 3, 4 }, 4, NULL, 0, KEY, 2),
                 PNG_DAMAGED);
}

void test_png(void)
{
    test_filters();
    test_grey();
    test_colour();
}
