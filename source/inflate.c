#include "inflate.h"

#include <string.h>

/* zlib unpacking (row 7-12, inflate.h). Codes are read a bit at a time
 * with canonical Huffman tables (each length's count, then the symbols in
 * code order), the way RFC 1951 describes them: slow but small, and a
 * texture pack is unpacked once, in the menu. */

#define MAX_BITS 15
#define MAX_LCODES 286 /* literal and length symbols a block may use */
#define MAX_DCODES 30
#define FIXED_LCODES 288

typedef struct {
    const uint8_t *in;
    size_t n, pos;
    uint32_t bitbuf;
    int bitcnt;
    uint8_t *out;
    size_t cap, outn;
    int err; /* INFLATE_OK until something goes wrong */
} Stream;

typedef struct {
    short count[MAX_BITS + 1]; /* how many codes of each length */
    short symbol[FIXED_LCODES]; /* the symbols, shortest code first */
} Huffman;

/* need bits (0 .. 16) from the stream, lowest first; 0 (and err set) if
 * the data runs out. */
static unsigned bits(Stream *s, int need)
{
    uint32_t v;

    while (s->bitcnt < need) {
        if (s->pos >= s->n) {
            s->err = INFLATE_SHORT;
            return 0;
        }
        s->bitbuf |= (uint32_t)s->in[s->pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    v = s->bitbuf & ((1u << need) - 1u);
    s->bitbuf >>= need;
    s->bitcnt -= need;
    return v;
}

/* A table from each symbol's code length (0: unused). False if the lengths
 * ask for more codes than there are (an incomplete set is fine: a code
 * that is not there fails in decode()). */
static int build(Huffman *h, const short *length, int n)
{
    short offs[MAX_BITS + 1];
    int left = 1, len, sym;

    memset(h->count, 0, sizeof h->count);
    for (sym = 0; sym < n; sym++)
        h->count[length[sym]]++;
    for (len = 1; len <= MAX_BITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0)
            return 0;
    }
    offs[1] = 0;
    for (len = 1; len < MAX_BITS; len++)
        offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (sym = 0; sym < n; sym++)
        if (length[sym] != 0)
            h->symbol[offs[length[sym]]++] = (short)sym;
    return 1;
}

/* The next symbol by table h, or -1 (err set) for none. */
static int decode(Stream *s, const Huffman *h)
{
    int code = 0, first = 0, index = 0, len;

    for (len = 1; len <= MAX_BITS; len++) {
        int count = h->count[len];

        code |= (int)bits(s, 1);
        if (s->err)
            return -1;
        if (code - count < first)
            return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    s->err = INFLATE_BAD; /* a code no symbol has */
    return -1;
}

static const short LEN_BASE[29] = { 3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const short LEN_EXTRA[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                     2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const short DIST_BASE[30] = { 1,    2,    3,    4,    5,    7,     9,     13,    17,  25,
                                     33,   49,   65,   97,   129,  193,   257,   385,   513, 769,
                                     1025, 1537, 2049, 3073, 4097, 6145,  8193,  12289, 16385,
                                     24577 };
static const short DIST_EXTRA[30] = { 0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                      6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

/* One block's literals and copies, up to its end-of-block symbol. */
static void codes(Stream *s, const Huffman *lens, const Huffman *dists)
{
    for (;;) {
        int sym = decode(s, lens);

        if (s->err || sym == 256)
            return;
        if (sym < 256) {
            if (s->outn >= s->cap) {
                s->err = INFLATE_FULL;
                return;
            }
            s->out[s->outn++] = (uint8_t)sym;
        } else {
            size_t len, dist;

            sym -= 257;
            if (sym >= 29) {
                s->err = INFLATE_BAD;
                return;
            }
            len = (size_t)LEN_BASE[sym] + bits(s, LEN_EXTRA[sym]);
            sym = decode(s, dists);
            if (s->err)
                return;
            if (sym >= 30) {
                s->err = INFLATE_BAD;
                return;
            }
            dist = (size_t)(unsigned short)DIST_BASE[sym] + bits(s, DIST_EXTRA[sym]);
            if (s->err)
                return;
            if (dist > s->outn) { /* back before the start */
                s->err = INFLATE_BAD;
                return;
            }
            if (len > s->cap - s->outn) {
                s->err = INFLATE_FULL;
                return;
            }
            while (len--) {
                s->out[s->outn] = s->out[s->outn - dist];
                s->outn++;
            }
        }
    }
}

static void stored(Stream *s)
{
    size_t len;

    s->bitbuf = 0; /* the rest of this byte is padding */
    s->bitcnt = 0;
    if (s->pos + 4 > s->n) {
        s->err = INFLATE_SHORT;
        return;
    }
    len = s->in[s->pos] | (size_t)s->in[s->pos + 1] << 8;
    if ((s->in[s->pos] ^ s->in[s->pos + 2]) != 0xFF || /* each byte and its complement */
        (s->in[s->pos + 1] ^ s->in[s->pos + 3]) != 0xFF) {
        s->err = INFLATE_BAD; /* the length and its complement disagree */
        return;
    }
    s->pos += 4;
    if (len > s->n - s->pos) {
        s->err = INFLATE_SHORT;
        return;
    }
    if (len > s->cap - s->outn) {
        s->err = INFLATE_FULL;
        return;
    }
    memcpy(s->out + s->outn, s->in + s->pos, len);
    s->outn += len;
    s->pos += len;
}

static void fixed(Stream *s)
{
    static Huffman lens, dists;
    static int made;

    if (!made) {
        short length[FIXED_LCODES];
        int sym;

        for (sym = 0; sym < FIXED_LCODES; sym++)
            length[sym] = (short)(sym < 144 ? 8 : sym < 256 ? 9 : sym < 280 ? 7 : 8);
        build(&lens, length, FIXED_LCODES);
        for (sym = 0; sym < MAX_DCODES; sym++)
            length[sym] = 5;
        build(&dists, length, MAX_DCODES);
        made = 1;
    }
    codes(s, &lens, &dists);
}

static void dynamic(Stream *s)
{
    static const short ORDER[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    short length[MAX_LCODES + MAX_DCODES];
    Huffman lens, dists;
    int nlen = (int)bits(s, 5) + 257, ndist = (int)bits(s, 5) + 1, ncode = (int)bits(s, 4) + 4;
    int i = 0;

    if (s->err)
        return;
    if (nlen > MAX_LCODES || ndist > MAX_DCODES) {
        s->err = INFLATE_BAD;
        return;
    }
    memset(length, 0, sizeof length);
    for (i = 0; i < ncode; i++)
        length[ORDER[i]] = (short)bits(s, 3);
    if (s->err)
        return;
    if (!build(&lens, length, 19)) {
        s->err = INFLATE_BAD;
        return;
    }
    i = 0;
    while (i < nlen + ndist) {
        int sym = decode(s, &lens), rep, len = 0;

        if (s->err)
            return;
        if (sym < 16) {
            length[i++] = (short)sym;
            continue;
        }
        if (sym == 16) {
            if (i == 0) { /* nothing to repeat */
                s->err = INFLATE_BAD;
                return;
            }
            len = length[i - 1];
            rep = 3 + (int)bits(s, 2);
        } else {
            rep = sym == 17 ? 3 + (int)bits(s, 3) : 11 + (int)bits(s, 7);
        }
        if (s->err)
            return;
        if (i + rep > nlen + ndist) {
            s->err = INFLATE_BAD;
            return;
        }
        while (rep--)
            length[i++] = (short)len;
    }
    if (length[256] == 0 || !build(&lens, length, nlen) || !build(&dists, length + nlen, ndist)) {
        s->err = INFLATE_BAD; /* no end-of-block code, or too many codes */
        return;
    }
    codes(s, &lens, &dists);
}

/* fxp- (12-01): the two sums are brought back under 65521 once every
 * ADLER_RUN bytes, not every byte; the most bytes after which b cannot
 * pass 2^32 (zlib's NMAX), so the sums come out the same. */
#define ADLER_RUN 5552u

uint32_t inflate_adler32(uint32_t adler, const uint8_t *p, size_t n)
{
    uint32_t a = adler & 0xFFFF, b = adler >> 16;

    while (n > 0) {
        size_t run = n < ADLER_RUN ? n : ADLER_RUN;

        n -= run;
        while (run--) {
            a += *p++;
            b += a;
        }
        a %= 65521u;
        b %= 65521u;
    }
    return b << 16 | a;
}

int inflate_zlib(const uint8_t *in, size_t n, uint8_t *out, size_t cap, size_t *got)
{
    Stream s;
    int last = 0;
    uint32_t want;

    memset(&s, 0, sizeof s);
    s.in = in;
    s.n = n;
    s.out = out;
    s.cap = cap;
    *got = 0;
    if (n < 2)
        return INFLATE_SHORT;
    if ((in[0] & 0x0F) != 8 || (in[0] >> 4) > 7 || (in[0] * 256u + in[1]) % 31u != 0 ||
        (in[1] & 0x20) != 0)
        return INFLATE_BAD; /* not deflate, or a preset dictionary */
    s.pos = 2;
    while (!last && !s.err) {
        int type;

        last = (int)bits(&s, 1);
        type = (int)bits(&s, 2);
        if (s.err)
            break;
        if (type == 0)
            stored(&s);
        else if (type == 1)
            fixed(&s);
        else if (type == 2)
            dynamic(&s);
        else
            s.err = INFLATE_BAD;
    }
    *got = s.outn;
    if (s.err)
        return s.err;
    if (s.pos + 4 > n) /* the bits left over are the last byte's padding */
        return INFLATE_SHORT;
    want = (uint32_t)in[s.pos] << 24 | (uint32_t)in[s.pos + 1] << 16 |
           (uint32_t)in[s.pos + 2] << 8 | in[s.pos + 3];
    return inflate_adler32(1, out, s.outn) == want ? INFLATE_OK : INFLATE_CHECK;
}
