#include <string.h>

#include "inflate.h"
#include "test.h"

/* Row 7-12: unpacking zlib data (inflate.h) for texture packs' PNGs. The
 * packed data below was made by Python's zlib:
 * level 0 for a stored block, Z_FIXED for fixed codes, level 9 on 600
 * bytes for dynamic codes (each block's type checked below), and a sync
 * flush for more than one block. */

/* stored 30, fixed 34, dynamic 73, multi 89 bytes */
static const uint8_t STORED[30] = {
    0x78, 0x01, 0x01, 0x13, 0x00, 0xEC, 0xFF, 0x68, 0x65, 0x6C, 0x6C, 0x6F,
    0x2C, 0x20, 0x73, 0x74, 0x6F, 0x72, 0x65, 0x64, 0x20, 0x62, 0x6C, 0x6F,
    0x63, 0x6B, 0x46, 0xCE, 0x07, 0x1D,
};
static const uint8_t FIXED[34] = {
    0x78, 0x01, 0x4B, 0x4C, 0x4A, 0x4E, 0x84, 0x21, 0x85, 0x8C, 0xD4, 0x9C,
    0x9C, 0x7C, 0x4C, 0x52, 0x47, 0x21, 0x2D, 0xB3, 0x22, 0x35, 0x45, 0x21,
    0x39, 0x3F, 0x25, 0xB5, 0x18, 0x00, 0xC2, 0xB0, 0x11, 0xF3,
};
static const uint8_t DYNAMIC[73] = {
    0x78, 0xDA, 0xED, 0xCC, 0xC1, 0x11, 0xC0, 0x20, 0x08, 0x00, 0xB0, 0x59,
    0x69, 0x45, 0xE1, 0x14, 0xC4, 0x43, 0x61, 0xFD, 0xBE, 0xBB, 0x83, 0x19,
    0x20, 0x40, 0xD5, 0xC3, 0x1E, 0x50, 0xD7, 0x84, 0xB9, 0x57, 0xC1, 0x53,
    0x40, 0x26, 0x99, 0xBE, 0x0D, 0x98, 0xE3, 0x0D, 0xA2, 0x44, 0x18, 0x82,
    0x83, 0x77, 0x5A, 0x46, 0x57, 0x5E, 0xD6, 0x7A, 0x35, 0x6B, 0xC2, 0x7E,
    0xC4, 0x17, 0x36, 0xB8, 0xC9, 0x4D, 0xFE, 0xC9, 0x07, 0x06, 0x60, 0xFD,
    0x0A,
};
static const uint8_t MULTI[89] = {
    0x78, 0xDA, 0x4A, 0xCB, 0x2C, 0x2A, 0x2E, 0x51, 0x28, 0x48, 0x2C, 0x2A,
    0x51, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xED, 0xCC, 0xC1, 0x11, 0xC0,
    0x20, 0x08, 0x00, 0xB0, 0x59, 0x69, 0x45, 0xE1, 0x14, 0xC4, 0x43, 0x61,
    0xFD, 0xFE, 0x3B, 0x83, 0x19, 0x20, 0x40, 0xD5, 0xC3, 0x1E, 0x50, 0xD7,
    0x84, 0xB9, 0x57, 0xC1, 0x53, 0x40, 0x26, 0x99, 0xBE, 0x0D, 0x98, 0xE3,
    0x0D, 0xA2, 0x44, 0x18, 0x82, 0x83, 0x77, 0x5A, 0x46, 0x57, 0x5E, 0xD6,
    0x7A, 0x35, 0x6B, 0xC2, 0x7E, 0xC4, 0x17, 0xB6, 0x9B, 0xDC, 0xE4, 0x97,
    0x7C, 0xC9, 0xAE, 0x01, 0x38,
};
/* Level 9 on 291 bytes of 9 letters at very different counts: its
 * code-length codes come in lengths 2, 3 and 4 (7 and 8 differ). */
static const uint8_t SPREAD[135] = {
    0x78, 0xDA, 0x3D, 0x4F, 0x89, 0x91, 0x03, 0x31, 0x0C, 0x6A, 0x07, 0xF4,
    0xBA, 0xFF, 0xEA, 0x0E, 0x94, 0xE4, 0xE4, 0x99, 0x95, 0x8D, 0x00, 0xB1,
    0x80, 0x6A, 0x2B, 0x0B, 0x08, 0x90, 0x04, 0x12, 0x0F, 0x51, 0x48, 0xDF,
    0x29, 0x30, 0x70, 0x78, 0xEB, 0xA8, 0xCC, 0x3B, 0x24, 0xF5, 0x09, 0xC9,
    0xA8, 0xF6, 0xCC, 0x6C, 0x0B, 0xFA, 0xE0, 0x98, 0x16, 0x23, 0x6C, 0x89,
    0x93, 0x8D, 0x46, 0x03, 0x23, 0xF4, 0xCB, 0xFA, 0x37, 0x65, 0xBF, 0x5B,
    0xA2, 0x35, 0x44, 0xA6, 0xFA, 0xF3, 0x50, 0x34, 0x3D, 0xE4, 0xB4, 0x9C,
    0xB4, 0xE9, 0x4A, 0xDA, 0xC6, 0x6B, 0x9D, 0xA0, 0x3F, 0xC1, 0x2C, 0x8D,
    0x4B, 0xED, 0x54, 0x6E, 0x79, 0xF9, 0xF8, 0x34, 0x29, 0xFE, 0xA2, 0xE2,
    0xBB, 0xC6, 0xEC, 0x8D, 0xFB, 0x41, 0x3B, 0x45, 0x68, 0x87, 0xEF, 0x16,
    0x72, 0x89, 0xFF, 0xE2, 0x38, 0xF2, 0x29, 0xD3, 0xD9, 0xFE, 0x00, 0xDE,
    0x3E, 0x2F, 0x04,
};
/* adler32 Wikipedia = 0x11E60398 */

static uint8_t s_out[1024];
static uint8_t s_in[128];

/* The text the dynamic block packs: the generator's dyn_text(). */
static void dyn_text(uint8_t *p, int n)
{
    int i;

    for (i = 0; i < n; i++)
        p[i] = (uint8_t)((i * i * 7 + i / 3) % 23 + 'a');
}

/* The first block's type, from the 2 bits after its last-block bit. */
static int block_type(const uint8_t *z)
{
    return (z[2] >> 1) & 3;
}

static void test_blocks(void)
{
    uint8_t want[600];
    size_t got = 0;

    /* Stored, then fixed, then dynamic Huffman codes, each whole. */
    CHECK_EQ_INT(block_type(STORED), 0);
    CHECK_EQ_INT(inflate_zlib(STORED, sizeof STORED, s_out, sizeof s_out, &got), INFLATE_OK);
    CHECK_EQ_INT((int)got, 19);
    CHECK_EQ_INT(memcmp(s_out, "hello, stored block", 19), 0);

    CHECK_EQ_INT(block_type(FIXED), 1);
    CHECK_EQ_INT(inflate_zlib(FIXED, sizeof FIXED, s_out, sizeof s_out, &got), INFLATE_OK);
    CHECK_EQ_INT((int)got, 49);
    CHECK_EQ_INT(memcmp(s_out, "abcabcabcabc hello hello hello hello, fixed codes", 49), 0);

    CHECK_EQ_INT(block_type(DYNAMIC), 2);
    dyn_text(want, 600);
    memset(s_out, 0, sizeof s_out);
    CHECK_EQ_INT(inflate_zlib(DYNAMIC, sizeof DYNAMIC, s_out, sizeof s_out, &got), INFLATE_OK);
    CHECK_EQ_INT((int)got, 600);
    CHECK_EQ_INT(memcmp(s_out, want, 600), 0);

    /* Code-length codes of different lengths, read in their odd order. */
    CHECK_EQ_INT(block_type(SPREAD), 2);
    CHECK_EQ_INT(inflate_zlib(SPREAD, sizeof SPREAD, s_out, sizeof s_out, &got), INFLATE_OK);
    CHECK_EQ_INT((int)got, 291);
    CHECK_EQ_INT(inflate_adler32(1, s_out, got) == 0xDE3E2F04u, 1);

    /* More than one block: the first's text, then the rest after an
     * empty stored block. */
    memset(s_out, 0, sizeof s_out);
    CHECK_EQ_INT(inflate_zlib(MULTI, sizeof MULTI, s_out, sizeof s_out, &got), INFLATE_OK);
    CHECK_EQ_INT((int)got, 611);
    CHECK_EQ_INT(memcmp(s_out, "first part ", 11), 0);
    CHECK_EQ_INT(memcmp(s_out + 11, want, 600), 0);

    /* Exactly room enough is enough; a byte less is full. */
    CHECK_EQ_INT(inflate_zlib(DYNAMIC, sizeof DYNAMIC, s_out, 600, &got), INFLATE_OK);
    CHECK_EQ_INT(inflate_zlib(DYNAMIC, sizeof DYNAMIC, s_out, 599, &got), INFLATE_FULL);
    CHECK_EQ_INT((int)got <= 599, 1);
    CHECK_EQ_INT(inflate_zlib(STORED, sizeof STORED, s_out, 18, &got), INFLATE_FULL);
    CHECK_EQ_INT(inflate_zlib(FIXED, sizeof FIXED, s_out, 48, &got), INFLATE_FULL);
}

static void test_adler(void)
{
    const uint8_t *w = (const uint8_t *)"Wikipedia";

    CHECK_EQ_INT(inflate_adler32(1, w, 9) == 0x11E60398u, 1);
    CHECK_EQ_INT(inflate_adler32(inflate_adler32(1, w, 4), w + 4, 5) == 0x11E60398u, 1);
    CHECK_EQ_INT(inflate_adler32(1, w, 0) == 1u, 1);
    /* Long enough that both sums wrap past 65521 many times. */
    memset(s_out, 0xFF, sizeof s_out);
    CHECK_EQ_INT(inflate_adler32(1, s_out, sizeof s_out) == 0x79A6FC2Eu, 1);
}

/* in with byte at spoilt to v: what inflate_zlib() says. */
static int spoilt(const uint8_t *in, size_t n, size_t at, uint8_t v)
{
    size_t got;

    memcpy(s_in, in, n);
    s_in[at] = v;
    return inflate_zlib(s_in, n, s_out, sizeof s_out, &got);
}

static void test_bad(void)
{
    size_t got, n;

    /* Cut short anywhere: never OK, never past the buffer. */
    for (n = 0; n < sizeof DYNAMIC; n++) {
        int r = inflate_zlib(DYNAMIC, n, s_out, sizeof s_out, &got);

        CHECK_EQ_INT(r == INFLATE_SHORT || r == INFLATE_BAD, 1);
    }
    for (n = 0; n < sizeof STORED; n++)
        CHECK_EQ_INT(inflate_zlib(STORED, n, s_out, sizeof s_out, &got), INFLATE_SHORT);
    /* The head: not deflate, a window past 32K, a check that is no
     * multiple of 31, a preset dictionary. */
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, 0, 0x77), INFLATE_BAD);
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, 0, 0x88), INFLATE_BAD);
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, 1, (uint8_t)(STORED[1] ^ 1)), INFLATE_BAD);
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, 1, 0x20), INFLATE_BAD); /* 0x7820: FDICT */
    /* A stored length whose complement disagrees. */
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, 5, (uint8_t)(STORED[5] ^ 1)), INFLATE_BAD);
    /* Block type 3, which deflate never uses. */
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, 2, 0x07), INFLATE_BAD);
    /* A wrong Adler-32: unpacked, but said so. */
    CHECK_EQ_INT(spoilt(STORED, sizeof STORED, sizeof STORED - 1,
                        (uint8_t)(STORED[sizeof STORED - 1] ^ 0x40)), INFLATE_CHECK);
    CHECK_EQ_INT(spoilt(DYNAMIC, sizeof DYNAMIC, sizeof DYNAMIC - 2,
                        (uint8_t)(DYNAMIC[sizeof DYNAMIC - 2] ^ 1)), INFLATE_CHECK);
    /* A fixed block reaching back before the start: a length-3 code
     * (257: 0000001) then distance code 5 (one extra bit, 0: 7 back) at
     * the very start, then the end code. */
    {
        static const uint8_t BACK[] = { 0x78, 0x01, 0x03, 0x52, 0x00, 0x00, 0x00, 0x00, 0x01 };

        CHECK_EQ_INT(inflate_zlib(BACK, sizeof BACK, s_out, sizeof s_out, &got), INFLATE_BAD);
    }
    /* A dynamic block whose code lengths are over-subscribed (HCLEN 4,
     * every code-length code 1 bit long). */
    {
        static const uint8_t OVER[] = { 0x78, 0x01, 0x05, 0x00, 0x92, 0x04, 0, 0, 0, 0, 0, 1 };

        CHECK_EQ_INT(inflate_zlib(OVER, sizeof OVER, s_out, sizeof s_out, &got), INFLATE_BAD);
    }
    /* Spoilt anywhere in the dynamic data (but its last byte, whose top
     * bits are padding): never OK and never a crash. */
    for (n = 2; n < sizeof DYNAMIC - 5; n++) {
        int r = spoilt(DYNAMIC, sizeof DYNAMIC, n, (uint8_t)(DYNAMIC[n] ^ 0x10));

        CHECK_EQ_INT(r != INFLATE_OK, 1);
    }
}

void test_inflate(void)
{
    test_blocks();
    test_adler();
    test_bad();
}
