#include <string.h>

#include "qr.h"

/* The bytes of a code: the text in byte mode, padded, split into blocks,
 * each block's Reed-Solomon check bytes, all interleaved (ISO 18004, error
 * correction level M, versions 1 to 4). */

typedef struct {
    int data;   /* data codewords a block */
    int ec;     /* check codewords a block */
    int blocks; /* blocks of that size */
} Level;

/* Level M of versions 1 to 4. */
static const Level k_level[QR_VERSION_MAX] = {
    { 16, 10, 1 }, { 28, 16, 1 }, { 44, 26, 1 }, { 32, 18, 2 },
};

static uint8_t s_exp[512];
static uint8_t s_log[256];
static bool s_ready;

/* GF(256), x^8 + x^4 + x^3 + x^2 + 1. */
static void gf_init(void)
{
    int i, x = 1;

    if (s_ready)
        return;
    for (i = 0; i < 255; i++) {
        s_exp[i] = (uint8_t)x;
        s_log[x] = (uint8_t)i;
        x <<= 1;
        if (x & 0x100)
            x ^= 0x11D;
    }
    for (i = 255; i < 512; i++)
        s_exp[i] = s_exp[i - 255];
    s_ready = true;
}

static uint8_t gf_mul(uint8_t a, uint8_t b)
{
    return (a == 0 || b == 0) ? 0 : s_exp[s_log[a] + s_log[b]];
}

/* The n check bytes of data[0..len), the remainder of data * x^n over the
 * generator (x - 1)(x - 2)(x - 4)... of degree n. */
static void rs_check(const uint8_t *data, int len, int n, uint8_t *out)
{
    uint8_t gen[32] = { 1 };
    int i, j, deg = 0;

    for (i = 0; i < n; i++) { /* gen *= (x - 2^i) */
        for (j = deg + 1; j > 0; j--)
            gen[j] = (uint8_t)(gen[j - 1] ^ gf_mul(gen[j], s_exp[i]));
        gen[0] = gf_mul(gen[0], s_exp[i]);
        deg++;
    }
    /* gen[] holds the low coefficients first; divide the data by it */
    memset(out, 0, (size_t)n);
    for (i = 0; i < len; i++) {
        uint8_t f = (uint8_t)(data[i] ^ out[0]);

        memmove(out, out + 1, (size_t)n - 1);
        out[n - 1] = 0;
        for (j = 0; j < n; j++)
            out[j] ^= gf_mul(gen[n - 1 - j], f);
    }
}

/* The data codewords for text of len bytes in version v (1 to 4). */
static void fill_data(const char *text, int len, int v, uint8_t *cw)
{
    const Level *lv = &k_level[v - 1];
    int total = lv->data * lv->blocks, bits = 0, i;

    memset(cw, 0, (size_t)total);
#define PUT(value, count)                                                       \
    do {                                                                        \
        int k_;                                                                 \
        for (k_ = (count) - 1; k_ >= 0; k_--, bits++)                           \
            if (((value) >> k_) & 1)                                            \
                cw[bits >> 3] |= (uint8_t)(0x80 >> (bits & 7));                 \
    } while (0)
    PUT(4, 4); /* byte mode 0100 */
    PUT(len, 8);
    for (i = 0; i < len; i++)
        PUT((unsigned char)text[i], 8);
    /* the terminator and the round-up to a byte are zeros already */
    bits = (bits + 4 > total * 8 ? total * 8 : bits + 4);
    bits = (bits + 7) & ~7;
    for (i = bits >> 3; i < total; i++)
        cw[i] = (i - (bits >> 3)) % 2 == 0 ? 0xEC : 0x11;
#undef PUT
}

int qr_codewords(const char *text, uint8_t *out, int *version)
{
    uint8_t data[64], check[2][18];
    int len = (int)strlen(text), v, b, i, n = 0;
    const Level *lv;

    if (len < 1 || len > QR_BYTES_MAX)
        return 0;
    for (v = 1; v <= QR_VERSION_MAX; v++) /* 4 + 8 bits of mode and count, then the text */
        if (12 + 8 * len <= 8 * k_level[v - 1].data * k_level[v - 1].blocks)
            break;
    if (v > QR_VERSION_MAX)
        return 0;
    gf_init();
    lv = &k_level[v - 1];
    fill_data(text, len, v, data);
    for (b = 0; b < lv->blocks; b++)
        rs_check(data + b * lv->data, lv->data, lv->ec, check[b]);
    for (i = 0; i < lv->data; i++)
        for (b = 0; b < lv->blocks; b++)
            out[n++] = data[b * lv->data + i];
    for (i = 0; i < lv->ec; i++)
        for (b = 0; b < lv->blocks; b++)
            out[n++] = check[b][i];
    *version = v;
    return n;
}
