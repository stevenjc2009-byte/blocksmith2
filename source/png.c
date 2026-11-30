#include "png.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "inflate.h"
#include "save.h" /* save_crc32(): PNG uses the same CRC-32 */

/* Reading PNG files (row 7-12, png.h); png_write.c writes them. The
 * chunks are walked once: each CRC checked, the IDAT chunks' data moved
 * together at the front of the file's own bytes (always back, never past
 * what is still to be read), then unpacked in one go, unfiltered row by
 * row and turned into 0xRRGGBBAA. */

static const uint8_t SIGNATURE[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };

typedef struct {
    uint32_t w, h;
    int depth, ctype, channels;
    uint8_t plte[256 * 3];
    int plte_n;
    uint8_t alpha[256]; /* each palette colour's alpha (tRNS), 255 if not given */
    bool keyed;         /* grey or RGB: a tRNS colour that is see-through */
    unsigned key[3];
} Head;

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* IHDR's 13 bytes into hd. */
static int header(Head *hd, const uint8_t *d, int max_w, int max_h)
{
    int depth = d[8], ct = d[9];
    bool ok_depth = depth == 8 || ((ct == 0 || ct == 3) && (depth == 1 || depth == 2 || depth == 4));

    hd->w = be32(d);
    hd->h = be32(d + 4);
    hd->depth = depth;
    hd->ctype = ct;
    if (hd->w == 0 || hd->h == 0 || d[10] != 0 || d[11] != 0 || d[12] > 1)
        return PNG_DAMAGED;
    if (ct != 0 && ct != 2 && ct != 3 && ct != 4 && ct != 6)
        return PNG_DAMAGED;
    if (!ok_depth || d[12] != 0) /* 16-bit, or interlaced */
        return PNG_UNSUPPORTED;
    if (hd->w > (uint32_t)max_w || hd->h > (uint32_t)max_h)
        return PNG_TOO_BIG;
    hd->channels = ct == 2 ? 3 : ct == 4 ? 2 : ct == 6 ? 4 : 1;
    return PNG_OK;
}

static int palette(Head *hd, const uint8_t *d, uint32_t len)
{
    if (len == 0 || len % 3 != 0 || len > sizeof hd->plte)
        return PNG_DAMAGED;
    memcpy(hd->plte, d, len);
    hd->plte_n = (int)(len / 3);
    return PNG_OK;
}

static int transparency(Head *hd, const uint8_t *d, uint32_t len)
{
    uint32_t i;

    if (hd->ctype == 3) {
        if (len > (uint32_t)hd->plte_n)
            return PNG_DAMAGED;
        for (i = 0; i < len; i++)
            hd->alpha[i] = d[i];
        return PNG_OK;
    }
    if ((hd->ctype == 0 && len != 2) || (hd->ctype == 2 && len != 6) || hd->ctype >= 4)
        return PNG_DAMAGED;
    for (i = 0; i < len / 2; i++)
        hd->key[i] = (unsigned)d[2 * i] << 8 | d[2 * i + 1];
    hd->keyed = true;
    return PNG_OK;
}

/* Walk the chunks: hd filled, the IDAT data packed at file's front, its
 * length into *zn. */
static int chunks(uint8_t *file, size_t n, Head *hd, int max_w, int max_h, size_t *zn)
{
    size_t pos = 8, zw = 0;
    bool idat = false, idat_done = false;

    if (n < 8 || memcmp(file, SIGNATURE, 8) != 0)
        return PNG_NOT_PNG;
    for (;;) {
        const uint8_t *type, *d;
        uint32_t len;
        int r = PNG_OK;

        if (n - pos < 12)
            return pos == 8 ? PNG_NOT_PNG : PNG_DAMAGED; /* cut short before IEND */
        len = be32(file + pos);
        if (len > n - pos - 12)
            return pos == 8 ? PNG_NOT_PNG : PNG_DAMAGED;
        type = file + pos + 4;
        d = type + 4;
        if (save_crc32(type, (size_t)len + 4) != be32(d + len))
            return PNG_DAMAGED;
        if (pos == 8 && (memcmp(type, "IHDR", 4) != 0 || len != 13))
            return PNG_NOT_PNG;
        if (memcmp(type, "IDAT", 4) == 0) {
            if (idat_done)
                return PNG_DAMAGED; /* IDAT chunks must come one after another */
            memmove(file + zw, d, len);
            zw += len;
            idat = true;
        } else {
            idat_done = idat;
            if (memcmp(type, "IHDR", 4) == 0)
                r = pos == 8 ? header(hd, d, max_w, max_h) : PNG_DAMAGED;
            else if (memcmp(type, "PLTE", 4) == 0)
                r = palette(hd, d, len);
            else if (memcmp(type, "tRNS", 4) == 0)
                r = transparency(hd, d, len);
            else if (memcmp(type, "IEND", 4) == 0)
                break;
            else if ((type[0] & 0x20) == 0)
                r = PNG_UNSUPPORTED; /* a critical chunk this reader does not know */
        }
        if (r != PNG_OK)
            return r;
        pos += (size_t)len + 12;
    }
    if (!idat) /* a palette picture with no PLTE fails on its first pixel */
        return PNG_DAMAGED;
    *zn = zw;
    return PNG_OK;
}

static int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);

    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

/* Undo each row's filter in place: rows of 1 + stride bytes, bpp bytes to
 * the pixel (at least 1). False for a filter type past 4. */
static bool unfilter(uint8_t *raw, uint32_t h, size_t stride, size_t bpp)
{
    uint32_t y;
    size_t i;

    for (y = 0; y < h; y++) {
        uint8_t *row = raw + (size_t)y * (stride + 1), *cur = row + 1;
        const uint8_t *up = y ? cur - (stride + 1) : NULL;

        for (i = 0; i < stride; i++) {
            int a = i >= bpp ? cur[i - bpp] : 0, b = up ? up[i] : 0;
            int c = up && i >= bpp ? up[i - bpp] : 0;

            switch (row[0]) {
            case 0: break;
            case 1: cur[i] = (uint8_t)(cur[i] + a); break;
            case 2: cur[i] = (uint8_t)(cur[i] + b); break;
            case 3: cur[i] = (uint8_t)(cur[i] + (a + b) / 2); break;
            case 4: cur[i] = (uint8_t)(cur[i] + paeth(a, b, c)); break;
            default: return false;
            }
        }
    }
    return true;
}

/* Sample x of a row of samples depth bits each (1, 2, 4 or 8). */
static unsigned sample(const uint8_t *row, uint32_t x, int depth)
{
    size_t bit = (size_t)x * (size_t)depth;
    int shift = 8 - depth - (int)(bit % 8);

    return (unsigned)(row[bit / 8] >> shift) & ((1u << depth) - 1u);
}

/* One unfiltered row's pixels into out. False for a palette index past
 * the palette's end. */
static bool pixels(const Head *hd, const uint8_t *row, uint32_t *out)
{
    unsigned top = (1u << hd->depth) - 1u;
    uint32_t x;

    for (x = 0; x < hd->w; x++) {
        const uint8_t *p = row + (size_t)x * (size_t)hd->channels;
        unsigned r, g, b, a = 255, v;

        switch (hd->ctype) {
        case 0:
            v = sample(row, x, hd->depth);
            r = g = b = v * 255u / top;
            if (hd->keyed && v == hd->key[0])
                a = 0;
            break;
        case 3:
            v = sample(row, x, hd->depth);
            if (v >= (unsigned)hd->plte_n)
                return false;
            r = hd->plte[3 * v];
            g = hd->plte[3 * v + 1];
            b = hd->plte[3 * v + 2];
            a = hd->alpha[v];
            break;
        case 2:
            r = p[0];
            g = p[1];
            b = p[2];
            if (hd->keyed && r == hd->key[0] && g == hd->key[1] && b == hd->key[2])
                a = 0;
            break;
        case 4:
            r = g = b = p[0];
            a = p[1];
            break;
        default: /* 6 */
            r = p[0];
            g = p[1];
            b = p[2];
            a = p[3];
            break;
        }
        out[x] = (uint32_t)r << 24 | (uint32_t)g << 16 | (uint32_t)b << 8 | a;
    }
    return true;
}

int png_decode(uint8_t *file, size_t n, uint32_t *out, int max_w, int max_h, int *w, int *h)
{
    Head hd;
    size_t zn = 0, stride, raw_n, got;
    uint8_t *raw;
    uint32_t y;
    int r;

    *w = *h = 0;
    memset(&hd, 0, sizeof hd);
    memset(hd.alpha, 255, sizeof hd.alpha);
    r = chunks(file, n, &hd, max_w, max_h, &zn);
    if (r != PNG_OK)
        return r;
    stride = ((size_t)hd.w * (size_t)(hd.channels * hd.depth) + 7) / 8;
    raw_n = (size_t)hd.h * (stride + 1);
    raw = malloc(raw_n);
    if (raw == NULL)
        return PNG_NO_MEMORY;
    if (inflate_zlib(file, zn, raw, raw_n, &got) != INFLATE_OK || got != raw_n ||
        !unfilter(raw, hd.h, stride, (size_t)(hd.channels * hd.depth + 7) / 8))
        r = PNG_DAMAGED;
    for (y = 0; r == PNG_OK && y < hd.h; y++)
        if (!pixels(&hd, raw + (size_t)y * (stride + 1) + 1, out + (size_t)y * hd.w))
            r = PNG_DAMAGED;
    free(raw);
    if (r == PNG_OK) {
        *w = (int)hd.w;
        *h = (int)hd.h;
    }
    return r;
}
