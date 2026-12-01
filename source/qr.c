#include "qr.h"

#include <string.h>

/* The picture of a code: finder, timing and alignment patterns, the format
 * bits, the codewords' bits laid in the standard's zig-zag and one of the
 * eight masks over them (ISO 18004, level M). The codewords are in
 * qr_data.c, the penalty score in qr_penalty.c. */

typedef struct {
    QrCode *q;
    uint8_t fn[QR_SIZE_MAX * QR_SIZE_MAX]; /* 1 where a pattern or format bit is, not data */
} Draw;

static void set_fn(Draw *d, int x, int y, bool dark)
{
    if (x < 0 || y < 0 || x >= d->q->size || y >= d->q->size)
        return;
    d->q->dark[y * d->q->size + x] = dark;
    d->fn[y * d->q->size + x] = 1;
}

/* How far (x, y) is from the centre, square rings: the larger of |x|, |y|. */
static int ring(int x, int y)
{
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;

    return ax > ay ? ax : ay;
}

/* A finder, centre (cx, cy), with its light separator: rings 0 and 1 dark,
 * 2 light, 3 dark, 4 light. */
static void finder(Draw *d, int cx, int cy)
{
    int dx, dy;

    for (dy = -4; dy <= 4; dy++)
        for (dx = -4; dx <= 4; dx++) {
            int r = ring(dx, dy);

            set_fn(d, cx + dx, cy + dy, r <= 1 || r == 3);
        }
}

/* The 5 x 5 alignment pattern (versions 2 up), centre (cx, cy): dark, light,
 * dark rings. */
static void align(Draw *d, int cx, int cy)
{
    int dx, dy;

    for (dy = -2; dy <= 2; dy++)
        for (dx = -2; dx <= 2; dx++)
            set_fn(d, cx + dx, cy + dy, ring(dx, dy) != 1);
}

/* The 15 format bits for level M and this mask: 5 bits, 10 of BCH check
 * (generator 0x537), xor 0x5412. */
static unsigned format_bits(int mask)
{
    unsigned data = (unsigned)mask, rem = data;
    int i;

    for (i = 0; i < 10; i++)
        rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
    return ((data << 10) | rem) ^ 0x5412u; /* level M's own two bits are 00 */
}

static void put_format(Draw *d, int mask)
{
    unsigned bits = format_bits(mask);
    int n = d->q->size, i;

#define B(k) (((bits) >> (k)) & 1)
    for (i = 0; i <= 5; i++)
        set_fn(d, 8, i, B(i));
    set_fn(d, 8, 7, B(6));
    set_fn(d, 8, 8, B(7));
    set_fn(d, 7, 8, B(8));
    for (i = 9; i < 15; i++)
        set_fn(d, 14 - i, 8, B(i));
    for (i = 0; i < 8; i++)
        set_fn(d, n - 1 - i, 8, B(i));
    for (i = 8; i < 15; i++)
        set_fn(d, 8, n - 15 + i, B(i));
#undef B
    set_fn(d, 8, n - 8, true); /* the always-dark module */
}

static bool masked(int mask, int x, int y)
{
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

/* Lay the codewords (and the remainder bits, light) up and down the column
 * pairs from the right, skipping the timing column 6, then mask them. */
static void put_data(Draw *d, const uint8_t *cw, int n, int mask)
{
    int size = d->q->size, bit = 0, total = n * 8, right, x, y, j;
    bool up = true;

    for (right = size - 1; right >= 1; right -= 2) {
        if (right == 6)
            right = 5;
        for (j = 0; j < size; j++) {
            y = up ? size - 1 - j : j;
            for (x = right; x >= right - 1; x--) {
                int at = y * size + x;

                if (d->fn[at])
                    continue;
                d->q->dark[at] = bit < total ? (cw[bit >> 3] >> (7 - (bit & 7))) & 1 : 0;
                bit++;
                if (masked(mask, x, y))
                    d->q->dark[at] ^= 1;
            }
        }
        up = !up;
    }
}

static bool build(const char *text, int mask, QrCode *out)
{
    uint8_t cw[100];
    Draw d;
    int version, n = qr_codewords(text, cw, &version), size, i;

    if (n == 0)
        return false;
    size = 17 + 4 * version;
    memset(out, 0, sizeof *out);
    memset(&d, 0, sizeof d);
    out->size = size;
    d.q = out;
    for (i = 0; i < size; i++) { /* timing: dark on even places */
        set_fn(&d, 6, i, i % 2 == 0);
        set_fn(&d, i, 6, i % 2 == 0);
    }
    finder(&d, 3, 3);
    finder(&d, size - 4, 3);
    finder(&d, 3, size - 4);
    if (version >= 2)
        align(&d, size - 7, size - 7);
    put_format(&d, mask); /* after the patterns: it owns its modules */
    put_data(&d, cw, n, mask);
    return true;
}

bool qr_encode_mask(const char *text, int mask, QrCode *out)
{
    return mask >= 0 && mask < QR_MASKS && build(text, mask, out);
}

bool qr_encode(const char *text, QrCode *out)
{
    QrCode tried;
    int m, best = -1, best_score = 0;

    for (m = 0; m < QR_MASKS; m++) {
        int score;

        if (!build(text, m, &tried))
            return false;
        score = qr_penalty(&tried);
        if (best < 0 || score < best_score) {
            best = m;
            best_score = score;
        }
    }
    return build(text, best, out);
}

bool qr_dark(const QrCode *q, int x, int y)
{
    return x >= 0 && y >= 0 && x < q->size && y < q->size && q->dark[y * q->size + x];
}

int qr_mask_of(const QrCode *q)
{
    unsigned bits = 0;
    int i, m;

    for (i = 0; i <= 5; i++)
        bits |= (unsigned)qr_dark(q, 8, i) << i;
    bits |= (unsigned)qr_dark(q, 8, 7) << 6;
    bits |= (unsigned)qr_dark(q, 8, 8) << 7;
    bits |= (unsigned)qr_dark(q, 7, 8) << 8;
    for (i = 9; i < 15; i++)
        bits |= (unsigned)qr_dark(q, 14 - i, 8) << i;
    for (m = 0; m < QR_MASKS; m++)
        if (format_bits(m) == bits)
            return m;
    return -1;
}
