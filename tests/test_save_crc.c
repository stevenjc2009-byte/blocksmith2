#include <stdint.h>
#include <string.h>

#include "inflate.h"
#include "png.h"
#include "save.h"
#include "test.h"

/* fxp- group (12-01): the quicker CRC-32 (save_crc.c, a table) and Adler-32
 * (inflate_adler32() and the PNG writer, the sums brought down once every
 * 5552 bytes) against the bit-a-step and byte-a-step loops they replaced,
 * which are kept here as the reference. */

static uint32_t old_crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < n; i++) {
        crc ^= p[i];
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static uint32_t old_adler32(uint32_t adler, const uint8_t *p, size_t n)
{
    uint32_t a = adler & 0xFFFF, b = adler >> 16;
    size_t i;

    for (i = 0; i < n; i++) {
        a = (a + p[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    return b << 16 | a;
}

#define BUF 20000
#define PIC 64 /* a PIC x PIC picture: 16 KB of raw rows, three runs of sums */

static uint8_t s_buf[BUF];
static uint32_t s_pic[PIC * PIC];
static uint8_t s_png[PIC * PIC * 5 + 1024];

static void fill(uint32_t seed)
{
    int i;

    for (i = 0; i < BUF; i++) {
        seed = seed * 1103515245u + 12345u;
        s_buf[i] = (uint8_t)(seed >> 16);
    }
}

void test_save_crc(void)
{
    static const size_t lens[] = { 0, 1, 2, 3, 7, 64, 5551, 5552, 5553, 11104, 11105, BUF - 9 };
    int i, mism_crc = 0, mism_adler = 0;
    size_t k, size;
    uint8_t one;

    /* Every byte alone: each of the table's 256 entries. */
    for (i = 0; i < 256; i++) {
        one = (uint8_t)i;
        mism_crc += save_crc32(&one, 1) != old_crc32(&one, 1);
        mism_adler += inflate_adler32(1, &one, 1) != old_adler32(1, &one, 1);
    }
    CHECK_EQ_INT(mism_crc, 0);
    CHECK_EQ_INT(mism_adler, 0);
    /* Lengths round the 5552-byte runs, at odd starts, random and all 0xFF
     * (the sums' biggest), and carried on from an earlier sum. */
    mism_crc = mism_adler = 0;
    for (i = 0; i < 3; i++) {
        if (i < 2)
            fill(77u + (uint32_t)i);
        else
            memset(s_buf, 0xFF, BUF);
        for (k = 0; k < sizeof lens / sizeof lens[0]; k++) {
            const uint8_t *p = s_buf + (k & 7);
            uint32_t mid = old_adler32(1, s_buf, 3333);

            mism_crc += save_crc32(p, lens[k]) != old_crc32(p, lens[k]);
            mism_adler += inflate_adler32(1, p, lens[k]) != old_adler32(1, p, lens[k]);
            mism_adler += inflate_adler32(mid, p, lens[k]) != old_adler32(mid, p, lens[k]);
            /* a start whose sums were never brought down: the same too */
            mism_adler += inflate_adler32(0xFFFFFFFFu, p, lens[k]) != old_adler32(0xFFFFFFFFu, p, lens[k]);
        }
    }
    CHECK_EQ_INT(mism_crc, 0);
    CHECK_EQ_INT(mism_adler, 0);
    CHECK_EQ_INT(save_crc32("123456789", 9) == 0xCBF43926u, 1);

    /* The PNG writer's own sums: its zlib data ends with the Adler-32 of the
     * raw rows (a 0 filter byte, then each texel's R G B A), before the
     * IDAT's CRC and the 12-byte IEND. Every texel 0xFFFFFFFF is the
     * sums' biggest. */
    for (i = 0; i < 2; i++) {
        uint32_t raw_adler = 1, want_crc;
        uint8_t row[1 + 4 * PIC];
        int y, x;
        const uint8_t *end;

        for (x = 0; x < PIC * PIC; x++)
            s_pic[x] = i ? 0xFFFFFFFFu : (uint32_t)x * 2654435761u;
        size = png_encode_rgba(s_pic, PIC, PIC, s_png, sizeof s_png);
        CHECK_EQ_INT(size > 0, 1);
        if (size == 0)
            continue;
        for (y = 0; y < PIC; y++) {
            row[0] = 0;
            for (x = 0; x < PIC; x++) {
                uint32_t t = s_pic[y * PIC + x];

                row[1 + 4 * x] = (uint8_t)(t >> 24);
                row[2 + 4 * x] = (uint8_t)(t >> 16);
                row[3 + 4 * x] = (uint8_t)(t >> 8);
                row[4 + 4 * x] = (uint8_t)t;
            }
            raw_adler = old_adler32(raw_adler, row, sizeof row);
        }
        end = s_png + size - 12 - 4 - 4; /* the Adler-32 */
        CHECK_EQ_INT((uint32_t)end[0] << 24 | (uint32_t)end[1] << 16 | (uint32_t)end[2] << 8 | end[3],
                     raw_adler);
        /* and the IDAT's CRC, over its type and data, the old way */
        want_crc = old_crc32(s_png + 33 + 4, (size_t)(end + 4 - (s_png + 33 + 4)));
        end += 4;
        CHECK_EQ_INT((uint32_t)end[0] << 24 | (uint32_t)end[1] << 16 | (uint32_t)end[2] << 8 | end[3],
                     want_crc);
    }
}
