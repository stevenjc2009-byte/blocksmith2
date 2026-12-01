#include "png.h"

#include <string.h>

#include "inflate.h"
#include "save.h" /* save_crc32() */

/* Writing PNG files (row 7-12, png.h): the zlib data in stored blocks of
 * at most 65535 bytes, each with its 5-byte head, so nothing is squeezed
 * and nothing needs a buffer of its own. */

#define STORED_MAX 65535u

typedef struct {
    uint8_t *p;      /* where the next byte goes */
    size_t left;     /* raw bytes still to come */
    size_t in_block; /* raw bytes the open block still takes */
    uint32_t a, b;   /* the Adler-32's two sums, brought under 65521 ... */
    uint32_t run;    /* ... once every ADLER_RUN bytes (fxp- 12-01) */
} Zout;

/* inflate.c's ADLER_RUN: bytes the sums can take before b could pass 2^32. */
#define ADLER_RUN 5552u

static void be32_put(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* zlib bytes for raw_n bytes of data: head, a stored block's 5-byte head
 * for each 65535 bytes (one empty block for none), the data, Adler-32. */
static size_t zlib_size(size_t raw_n)
{
    size_t blocks = raw_n == 0 ? 1 : (raw_n + STORED_MAX - 1) / STORED_MAX;

    return 2 + blocks * 5 + raw_n + 4;
}

static size_t png_size(size_t raw_n, int plte_n, int trns_n)
{
    return 8 + 25 + (plte_n ? 12 + 3 * (size_t)plte_n : 0) + (trns_n ? 12 + (size_t)trns_n : 0) +
           12 + zlib_size(raw_n) + 12;
}

size_t png_rgba_size(int w, int h)
{
    return png_size((size_t)h * (1 + 4 * (size_t)w), 0, 0);
}

/* One raw byte, a new stored block's head first if the last is full. */
static void zput(Zout *z, uint8_t b)
{
    if (z->in_block == 0) {
        size_t len = z->left < STORED_MAX ? z->left : STORED_MAX;

        z->p[0] = z->left <= STORED_MAX ? 1 : 0; /* the last block? stored */
        z->p[1] = (uint8_t)len;
        z->p[2] = (uint8_t)(len >> 8);
        z->p[3] = (uint8_t)~len;
        z->p[4] = (uint8_t)(~len >> 8);
        z->p += 5;
        z->in_block = len;
    }
    *z->p++ = b;
    z->in_block--;
    z->left--;
    z->a += b; /* the same sums inflate_adler32() makes */
    z->b += z->a;
    if (++z->run == ADLER_RUN) {
        z->a %= 65521u;
        z->b %= 65521u;
        z->run = 0;
    }
}

/* A chunk's length, type and data (already at p + 8, len bytes) sealed
 * with its CRC; returns the byte after it. */
static uint8_t *seal(uint8_t *p, const char *type, size_t len)
{
    be32_put(p, (uint32_t)len);
    memcpy(p + 4, type, 4);
    be32_put(p + 8 + len, save_crc32(p + 4, len + 4));
    return p + 12 + len;
}

/* The signature and IHDR, then PLTE and tRNS if wanted; returns where
 * IDAT starts. */
static uint8_t *head(uint8_t *p, int w, int h, int depth, int ctype, const uint8_t *plte,
                     int plte_n, const uint8_t *trns, int trns_n)
{
    static const uint8_t SIGNATURE[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };

    memcpy(p, SIGNATURE, 8);
    p += 8;
    be32_put(p + 8, (uint32_t)w);
    be32_put(p + 12, (uint32_t)h);
    p[16] = (uint8_t)depth;
    p[17] = (uint8_t)ctype;
    p[18] = p[19] = p[20] = 0; /* deflate, adaptive filters, not interlaced */
    p = seal(p, "IHDR", 13);
    if (plte_n) {
        memcpy(p + 8, plte, 3 * (size_t)plte_n);
        p = seal(p, "PLTE", 3 * (size_t)plte_n);
    }
    if (trns_n) {
        memcpy(p + 8, trns, (size_t)trns_n);
        p = seal(p, "tRNS", (size_t)trns_n);
    }
    return p;
}

/* Open IDAT at p: the zlib head, ready for raw_n bytes through zput(). */
static void idat_open(Zout *z, uint8_t *p, size_t raw_n)
{
    p[8] = 0x78; /* deflate, 32K window */
    p[9] = 0x01; /* no dictionary; 0x7801 is a multiple of 31 */
    z->p = p + 10;
    z->left = raw_n;
    z->in_block = 0;
    z->a = 1;
    z->b = 0;
    z->run = 0;
    if (raw_n == 0) { /* one empty last block */
        memcpy(z->p, "\x01\x00\x00\xFF\xFF", 5);
        z->p += 5;
    }
}

/* Close the zlib data and IDAT that starts at idat, then IEND. */
static void idat_close(Zout *z, uint8_t *idat)
{
    be32_put(z->p, (z->b % 65521u) << 16 | (z->a % 65521u));
    z->p = seal(idat, "IDAT", (size_t)(z->p + 4 - (idat + 8)));
    seal(z->p, "IEND", 0);
}

size_t png_encode_raw(uint8_t *out, size_t cap, int w, int h, int depth, int ctype,
                      const uint8_t *raw, size_t raw_n, const uint8_t *plte, int plte_n,
                      const uint8_t *trns, int trns_n)
{
    size_t size = png_size(raw_n, plte_n, trns_n), i;
    uint8_t *idat;
    Zout z;

    if (size > cap)
        return 0;
    idat = head(out, w, h, depth, ctype, plte, plte_n, trns, trns_n);
    idat_open(&z, idat, raw_n);
    for (i = 0; i < raw_n; i++)
        zput(&z, raw[i]);
    idat_close(&z, idat);
    return size;
}

size_t png_encode_rgba(const uint32_t *px, int w, int h, uint8_t *out, size_t cap)
{
    size_t size;
    uint8_t *idat;
    Zout z;
    int x, y, k;

    if (w < 1 || h < 1)
        return 0;
    size = png_rgba_size(w, h);
    if (size > cap)
        return 0;
    idat = head(out, w, h, 8, 6, NULL, 0, NULL, 0);
    idat_open(&z, idat, (size_t)h * (1 + 4 * (size_t)w));
    for (y = 0; y < h; y++) {
        zput(&z, 0); /* no filter */
        for (x = 0; x < w; x++)
            for (k = 24; k >= 0; k -= 8)
                zput(&z, (uint8_t)(px[(size_t)y * (size_t)w + (size_t)x] >> k));
    }
    idat_close(&z, idat);
    return size;
}
