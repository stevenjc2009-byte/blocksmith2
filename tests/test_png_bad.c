#include <string.h>

#include "png.h"
#include "save.h"
#include "test.h"

/* Row 7-12: the PNG pictures png_decode() turns down, each for its reason
 * and never with a crash, and png_encode_rgba()'s pictures read back
 * whole (test_png.c has the ones it reads). */

static uint8_t s_file[1024];
static uint8_t s_work[1024];
static uint32_t s_px[256 * 256];

static void be32_put(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* A chunk at p, its CRC right; returns the byte after it. */
static uint8_t *chunk(uint8_t *p, const char *type, const uint8_t *d, uint32_t len)
{
    be32_put(p, len);
    memcpy(p + 4, type, 4);
    if (len)
        memcpy(p + 8, d, len);
    be32_put(p + 8 + len, save_crc32(p + 4, (size_t)len + 4));
    return p + 12 + len;
}

static uint8_t *ihdr(uint8_t *p, int w, int h, int depth, int ctype, int interlace)
{
    uint8_t d[13] = { 0 };

    be32_put(d, (uint32_t)w);
    be32_put(d + 4, (uint32_t)h);
    d[8] = (uint8_t)depth;
    d[9] = (uint8_t)ctype;
    d[12] = (uint8_t)interlace;
    return chunk(p, "IHDR", d, 13);
}

/* The 2 x 2 RGBA picture's rows (filter 0 each), and that picture as a
 * PNG in s_file: its size. Its IDAT starts at byte 33 (zdata()). */
static const uint8_t RAW[18] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 9, 10, 11, 12, 13, 14, 15, 16 };

static size_t good(void)
{
    return png_encode_raw(s_file, sizeof s_file, 2, 2, 8, 6, RAW, sizeof RAW, NULL, 0, NULL, 0);
}

static const uint8_t *zdata(uint32_t *len)
{
    *len = (uint32_t)s_file[33] << 24 | (uint32_t)s_file[34] << 16 | (uint32_t)s_file[35] << 8 |
           s_file[36];
    return s_file + 41;
}

static int decode(const uint8_t *f, size_t n, int max)
{
    int w, h, r;

    memcpy(s_work, f, n);
    r = png_decode(s_work, n, s_px, max, max, &w, &h);
    CHECK_EQ_INT(r == PNG_OK || (w == 0 && h == 0), 1); /* a failure says no size */
    return r;
}

/* Signature, IHDR (w x h, depth, colour type, interlace), the good
 * picture's IDAT data in `parts` IDAT chunks (an "abCD" chunk between the
 * first two if between), then IEND if ended: decode()'s answer. */
static int built(int w, int h, int depth, int ctype, int interlace, int parts, bool between,
                 bool ended, const char *extra)
{
    static uint8_t f[1024];
    uint8_t *p = f;
    uint32_t zn, at = 0;
    const uint8_t *z = zdata(&zn);
    int i;

    memcpy(p, s_file, 8);
    p = ihdr(p + 8, w, h, depth, ctype, interlace);
    if (extra != NULL)
        p = chunk(p, extra, (const uint8_t *)"xyz", 3);
    for (i = 0; i < parts; i++) {
        uint32_t len = i == parts - 1 ? zn - at : zn / (uint32_t)parts;

        p = chunk(p, "IDAT", z + at, len);
        at += len;
        if (i == 0 && between)
            p = chunk(p, "abCD", (const uint8_t *)"x", 1);
    }
    if (ended)
        p = chunk(p, "IEND", NULL, 0);
    return decode(f, (size_t)(p - f), 64);
}

static void test_chunks(void)
{
    size_t n = good(), cut;

    CHECK_EQ_INT(n > 0, 1);
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_OK);
    CHECK_EQ_INT(s_px[0] == 0x01020304u && s_px[3] == 0x0D0E0F10u, 1);
    /* The same, built a piece at a time: IDAT in one, two or three chunks
     * one after another, an ancillary chunk before them. */
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 1, false, true, NULL), PNG_OK);
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 3, false, true, NULL), PNG_OK);
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 1, false, true, "teXt"), PNG_OK);
    CHECK_EQ_INT(s_px[3], 0x0D0E0F10u);
    /* Not a PNG: no signature, too short for one, no IHDR first. */
    s_file[1] = 'Q';
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_NOT_PNG);
    good();
    CHECK_EQ_INT(decode(s_file, 7, 64), PNG_NOT_PNG);
    CHECK_EQ_INT(decode(s_file, 8, 64), PNG_NOT_PNG);
    memcpy(s_file + 12, "IHDQ", 4); /* CRC put right, so only the type is wrong */
    be32_put(s_file + 29, save_crc32(s_file + 12, 17));
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_NOT_PNG);
    /* A wrong CRC, in IHDR, in IDAT, in IEND. */
    good();
    s_file[20] ^= 1;
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
    good();
    s_file[45] ^= 1;
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
    good();
    s_file[n - 1] ^= 1;
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
    /* Cut short anywhere after the signature: damaged, never read on. */
    good();
    for (cut = 9; cut < n; cut++)
        CHECK_EQ_INT(decode(s_file, cut, 64), cut < 33 ? PNG_NOT_PNG : PNG_DAMAGED);
    /* No IEND, no IDAT, IDAT split by another chunk. */
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 1, false, false, NULL), PNG_DAMAGED);
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 0, false, true, NULL), PNG_DAMAGED);
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 2, true, true, NULL), PNG_DAMAGED);
    /* A critical chunk this reader does not know. */
    CHECK_EQ_INT(built(2, 2, 8, 6, 0, 1, false, true, "ABCD"), PNG_UNSUPPORTED);
}

static void test_header(void)
{
    good();
    /* Too big for the caller, by width or height. */
    CHECK_EQ_INT(decode(s_file, good(), 1), PNG_TOO_BIG);
    CHECK_EQ_INT(built(1, 2, 8, 6, 0, 1, false, true, NULL), PNG_DAMAGED); /* rows don't fit */
    /* Kinds not read: 16 bits, interlaced, 2-bit RGB; nonsense: no width,
     * colour type 1, interlace 2. */
    CHECK_EQ_INT(built(2, 2, 16, 6, 0, 1, false, true, NULL), PNG_UNSUPPORTED);
    CHECK_EQ_INT(built(2, 2, 8, 6, 1, 1, false, true, NULL), PNG_UNSUPPORTED);
    CHECK_EQ_INT(built(2, 2, 2, 2, 0, 1, false, true, NULL), PNG_UNSUPPORTED);
    CHECK_EQ_INT(built(0, 2, 8, 6, 0, 1, false, true, NULL), PNG_DAMAGED);
    CHECK_EQ_INT(built(2, 2, 8, 1, 0, 1, false, true, NULL), PNG_DAMAGED);
    CHECK_EQ_INT(built(2, 2, 8, 6, 2, 1, false, true, NULL), PNG_DAMAGED);
    {
        size_t n = good();
        int w = 0, h = 0;

        memcpy(s_work, s_file, n);
        CHECK_EQ_INT(png_decode(s_work, n, s_px, 2, 1, &w, &h), PNG_TOO_BIG);
        memcpy(s_work, s_file, n);
        CHECK_EQ_INT(png_decode(s_work, n, s_px, 2, 2, &w, &h), PNG_OK);
        CHECK_EQ_INT(w == 2 && h == 2, 1);
    }
}

static void test_rows(void)
{
    uint8_t raw[sizeof RAW];
    size_t n;

    /* Filter type 5: there is none. */
    memcpy(raw, RAW, sizeof raw);
    raw[9] = 5;
    n = png_encode_raw(s_file, sizeof s_file, 2, 2, 8, 6, raw, sizeof raw, NULL, 0, NULL, 0);
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
    /* A byte short of the rows, and a byte over. */
    n = png_encode_raw(s_file, sizeof s_file, 2, 2, 8, 6, RAW, sizeof RAW - 1, NULL, 0, NULL, 0);
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
    memcpy(raw, RAW, sizeof raw);
    n = png_encode_raw(s_file, sizeof s_file, 2, 1, 8, 6, raw, sizeof raw, NULL, 0, NULL, 0);
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
    /* The zlib data spoilt (CRC put right): damaged, not a crash. */
    n = good();
    s_file[41 + 4] ^= 0xFF; /* the stored block's length, its complement now wrong */
    be32_put(s_file + n - 16, save_crc32(s_file + 37, n - 16 - 37));
    CHECK_EQ_INT(decode(s_file, n, 64), PNG_DAMAGED);
}

/* The writer's pictures read back as written: 256 x 256 (raw rows past
 * 65535 bytes, so several stored blocks) and the smallest, 1 x 1. */
static void test_round_trip(void)
{
    static uint32_t pic[256 * 256];
    static uint8_t png[270000];
    uint32_t seed = 12345;
    size_t size, i;
    int w = 0, h = 0, bad = 0;

    for (i = 0; i < 256 * 256; i++) {
        seed = seed * 1103515245u + 12345u;
        pic[i] = seed ^ (seed >> 13);
    }
    size = png_rgba_size(256, 256);
    CHECK_EQ_INT(size <= sizeof png, 1);
    CHECK_EQ_INT(png_encode_rgba(pic, 256, 256, png, size - 1) == 0, 1); /* no room */
    CHECK_EQ_INT(png_encode_rgba(pic, 256, 256, png, size) == size, 1);
    CHECK_EQ_INT(png_decode(png, size, s_px, 256, 256, &w, &h), PNG_OK);
    CHECK_EQ_INT(w == 256 && h == 256, 1);
    for (i = 0; i < 256 * 256; i++)
        bad += s_px[i] != pic[i];
    CHECK_EQ_INT(bad, 0);
    size = png_encode_rgba(pic, 1, 1, png, sizeof png);
    CHECK_EQ_INT(size == png_rgba_size(1, 1), 1);
    CHECK_EQ_INT(png_decode(png, size, s_px, 1, 1, &w, &h) == PNG_OK && s_px[0] == pic[0], 1);
    CHECK_EQ_INT(png_encode_rgba(pic, 0, 1, png, sizeof png) == 0, 1);
}

void test_png_bad(void)
{
    test_chunks();
    test_header();
    test_rows();
    test_round_trip();
}
