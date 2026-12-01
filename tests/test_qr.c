#include <stdlib.h>
#include <string.h>

#include "camscan.h"
#include "qr.h"
#include "seed.h"
#include "seedqr.h"
#include "test.h"

/* Row 9-13: the QR writer (qr.h) and the seed code's reading (seedqr.h):
 * the writer's codes read back by quirc (lib/quirc) as grey pictures, big,
 * small, noisy and in a camera-sized picture; the payload's rules; the
 * code screen read off the bottom screen's own picture. The two independent
 * decoders (OpenCV, zbar) read the same codes in tools/qr_check.py. */

#define CAM_W 320
#define CAM_H 240

static uint32_t s_lcg = 12345u;

static uint32_t rnd(void)
{
    s_lcg = s_lcg * 1664525u + 1013904223u;
    return s_lcg >> 8;
}

/* The code as a grey picture w x h (all 200), at (left, top), scale pixels
 * a module, 255 light and 0 dark; the rest of the picture is paper (255)
 * round the code for quiet modules, then bg. noise: each pixel moved by up
 * to +-noise. */
static void render(const QrCode *q, uint8_t *img, int w, int h, int left, int top, int scale,
                   int quiet, int bg, int noise)
{
    int x, y, span = (q->size + 2 * quiet) * scale;

    memset(img, bg, (size_t)w * (size_t)h);
    for (y = 0; y < span; y++)
        for (x = 0; x < span; x++) {
            int v = qr_dark(q, x / scale - quiet, y / scale - quiet) ? 0 : 255;

            if (left + x < w && top + y < h) {
                if (noise > 0) {
                    v += (int)(rnd() % (unsigned)(2 * noise + 1)) - noise;
                    v = v < 0 ? 0 : v > 255 ? 255 : v;
                }
                img[(top + y) * w + left + x] = (uint8_t)v;
            }
        }
}

static uint8_t s_img[CAM_W * CAM_H];

/* The seed's code read back from a picture: 1 if it read as this seed. */
static int reads_as(uint32_t seed, int scale, int quiet, int noise, int camera)
{
    char payload[SEEDQR_PAYLOAD_SIZE];
    QrCode q;
    uint32_t got = 0xDEADBEEFu;
    int w = camera ? CAM_W : (25 + 2 * quiet) * scale + 8;
    int h = camera ? CAM_H : w;

    seedqr_payload(seed, payload);
    if (!qr_encode(payload, &q))
        return 0;
    render(&q, s_img, w, h, camera ? 77 : 4, camera ? 41 : 4, scale, quiet, camera ? 150 : 255,
           noise);
    return seedqr_read_gray(s_img, w, h, &got) == SEEDQR_SEED && got == seed;
}

static void test_shape(void)
{
    QrCode q;

    CHECK_EQ_INT(qr_encode("BS2SEED:12345", &q), 1);
    CHECK_EQ_INT(q.size, 21); /* 13 bytes: version 1 holds 14 */
    CHECK_EQ_INT(qr_encode("BS2SEED:-2147483648", &q), 1);
    CHECK_EQ_INT(q.size, 25); /* 19 bytes: version 2 */
}

static void test_versions(void)
{
    static const struct { int len, size; } k[] = {
        { 1, 21 }, { 14, 21 }, { 15, 25 }, { 26, 25 }, { 27, 29 }, { 42, 29 }, { 43, 33 }, { 62, 33 },
    };
    char text[80];
    QrCode q;
    int i;

    for (i = 0; i < (int)(sizeof k / sizeof k[0]); i++) {
        memset(text, 'A', sizeof text);
        text[k[i].len] = '\0';
        CHECK_EQ_INT(qr_encode(text, &q), 1);
        CHECK_EQ_INT(q.size, k[i].size);
    }
    memset(text, 'A', 63);
    text[63] = '\0';
    CHECK_EQ_INT(qr_encode(text, &q), 0);
    CHECK_EQ_INT(qr_encode("", &q), 0);
    CHECK_EQ_INT(qr_encode_mask("A", 8, &q), 0);
    CHECK_EQ_INT(qr_encode_mask("A", -1, &q), 0);
}

static void test_patterns(void)
{
    QrCode q;
    int i, n, f;

    CHECK_EQ_INT(qr_encode("BS2SEED:-2147483648", &q), 1);
    n = q.size;
    CHECK_EQ_INT(n, 25);
    for (f = 0; f < 3; f++) { /* the three finders: 7 x 7, dark edge, light ring, dark core */
        int ox = f == 1 ? n - 7 : 0, oy = f == 2 ? n - 7 : 0, x, y;

        for (y = 0; y < 7; y++)
            for (x = 0; x < 7; x++) {
                int edge = x == 0 || x == 6 || y == 0 || y == 6;
                int core = x >= 2 && x <= 4 && y >= 2 && y <= 4;

                CHECK_EQ_INT(qr_dark(&q, ox + x, oy + y), edge || core);
            }
    }
    for (i = 8; i < n - 8; i++) { /* the timing lines */
        CHECK_EQ_INT(qr_dark(&q, i, 6), i % 2 == 0);
        CHECK_EQ_INT(qr_dark(&q, 6, i), i % 2 == 0);
    }
    CHECK_EQ_INT(qr_dark(&q, 8, n - 8), 1); /* the always-dark module */
    CHECK_EQ_INT(qr_dark(&q, 18, 18), 1);   /* version 2's alignment pattern: core, light ring, edge */
    CHECK_EQ_INT(qr_dark(&q, 17, 18), 0);
    CHECK_EQ_INT(qr_dark(&q, 16, 18), 1);
    CHECK_EQ_INT(qr_dark(&q, -1, 0), 0); /* off the code reads light */
    CHECK_EQ_INT(qr_dark(&q, n, 0), 0);
}

/* The mask chosen has the lowest penalty, and its number is in the format
 * bits; the rule penalises what it should. */
static void test_mask_choice(void)
{
    char payload[SEEDQR_PAYLOAD_SIZE];
    QrCode best, other;
    int s, m, seen[QR_MASKS] = { 0 };

    for (s = 0; s < 60; s++) {
        uint32_t seed = rnd() * 31u + (uint32_t)s;
        int chosen, lowest = 1;

        seedqr_payload(seed, payload);
        CHECK_EQ_INT(qr_encode(payload, &best), 1);
        chosen = qr_mask_of(&best);
        CHECK_EQ_INT(chosen >= 0 && chosen < QR_MASKS, 1);
        seen[chosen]++;
        for (m = 0; m < QR_MASKS; m++) {
            CHECK_EQ_INT(qr_encode_mask(payload, m, &other), 1);
            CHECK_EQ_INT(qr_mask_of(&other), m);
            if (qr_penalty(&other) < qr_penalty(&best))
                lowest = 0;
        }
        CHECK_EQ_INT(lowest, 1);
    }
    for (m = 0, s = 0; m < QR_MASKS; m++)
        s += seen[m] > 0;
    CHECK_EQ_INT(s >= 3, 1); /* the choice is not one mask every time */
    /* a solid light square scores worse than a busy one */
    memset(&other, 0, sizeof other);
    other.size = 21;
    CHECK_EQ_INT(qr_penalty(&other) > 500, 1);
}

static void test_round_trip(void)
{
    static const uint32_t edge[] = { 0u, 1u, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 2026u, 10u,
                                     99999u, 0x80000001u };
    int i, ok = 0, n = 0;

    for (i = 0; i < (int)(sizeof edge / sizeof edge[0]); i++, n++)
        ok += reads_as(edge[i], 4, 4, 0, 0);
    for (i = 0; i < 200; i++, n++)
        ok += reads_as(seed_random((uint64_t)i * 977u + 5u), 4, 4, 0, 0);
    CHECK_EQ_INT(ok, n); /* 209 of 209 */
}

static void test_small_and_noisy(void)
{
    int i, small2 = 0, small3 = 0, noisy = 0, cam = 0, cam_noisy = 0, thin = 0;

    for (i = 0; i < 40; i++) {
        uint32_t seed = seed_random((uint64_t)i * 4099u + 11u);

        small2 += reads_as(seed, 2, 4, 0, 0);          /* 2 pixels a module */
        small3 += reads_as(seed, 3, 4, 0, 0);
        noisy += reads_as(seed, 4, 4, 60, 0);          /* grey noise on every pixel */
        cam += reads_as(seed, 3, 4, 0, 1);             /* in a camera-sized picture on grey */
        cam_noisy += reads_as(seed, 3, 4, 40, 1);
        thin += reads_as(seed, 4, 2, 0, 0);            /* a thin quiet zone */
    }
    CHECK_EQ_INT(small2, 40);
    CHECK_EQ_INT(small3, 40);
    CHECK_EQ_INT(noisy, 40);
    CHECK_EQ_INT(cam, 40);
    CHECK_EQ_INT(cam_noisy, 40);
    CHECK_EQ_INT(thin, 40);
}

static void test_foreign(void)
{
    QrCode q;
    uint32_t got = 0xDEADBEEFu;
    int w = (21 + 8) * 4, i;

    CHECK_EQ_INT(qr_encode("HELLO WORLD", &q), 1);
    render(&q, s_img, w, w, 0, 0, 4, 4, 255, 0);
    CHECK_EQ_INT(seedqr_read_gray(s_img, w, w, &got), SEEDQR_FOREIGN);
    CHECK_EQ_INT(qr_encode("BS2SEED:abc", &q), 1); /* ours by name, but no seed */
    render(&q, s_img, w, w, 0, 0, 4, 4, 255, 0);
    CHECK_EQ_INT(seedqr_read_gray(s_img, w, w, &got), SEEDQR_FOREIGN);
    CHECK_EQ_INT(qr_encode("bs2seed:5", &q), 1);
    render(&q, s_img, w, w, 0, 0, 4, 4, 255, 0);
    CHECK_EQ_INT(seedqr_read_gray(s_img, w, w, &got), SEEDQR_FOREIGN);
    CHECK_EQ_INT((int)got, (int)0xDEADBEEFu); /* a refused code leaves the seed alone */
    memset(s_img, 255, sizeof s_img); /* a blank picture, and noise */
    CHECK_EQ_INT(seedqr_read_gray(s_img, w, w, &got), SEEDQR_NOTHING);
    for (i = 0; i < w * w; i++)
        s_img[i] = (uint8_t)rnd();
    CHECK_EQ_INT(seedqr_read_gray(s_img, w, w, &got), SEEDQR_NOTHING);
    seedqr_read_end();
    CHECK_EQ_INT(seedqr_read_gray(s_img, w, w, &got), SEEDQR_NOTHING); /* after end: made again */
    seedqr_read_end();
    seedqr_read_end(); /* twice is fine */
}

/* A few modules flipped are mended by the error correction; a great many
 * are not read as any seed, never as a different one. */
static void test_damage(void)
{
    char payload[SEEDQR_PAYLOAD_SIZE];
    QrCode q;
    uint32_t seed = 31337u, got = 0;
    int n, w, flips, tries, ok_few = 0, wrong = 0, mended = 0;

    seedqr_payload(seed, payload);
    for (tries = 0; tries < 20; tries++) {
        CHECK_EQ_INT(qr_encode(payload, &q), 1);
        n = q.size;
        w = (n + 8) * 4;
        for (flips = 0; flips < 3; flips++) { /* 3 data modules: well within level M */
            int x = 9 + (int)(rnd() % (unsigned)(n - 9)), y = 9 + (int)(rnd() % (unsigned)(n - 9));

            q.dark[y * n + x] ^= 1;
        }
        render(&q, s_img, w, w, 0, 0, 4, 4, 255, 0);
        got = 0;
        mended += seedqr_read_gray(s_img, w, w, &got) == SEEDQR_SEED && got == seed;
    }
    CHECK_EQ_INT(mended, 20);
    for (tries = 0; tries < 20; tries++) {
        SeedQrRead r;

        CHECK_EQ_INT(qr_encode(payload, &q), 1);
        n = q.size;
        w = (n + 8) * 4;
        for (flips = 0; flips < 140; flips++) { /* far past what 16 check bytes can mend */
            int x = 9 + (int)(rnd() % (unsigned)(n - 9)), y = 9 + (int)(rnd() % (unsigned)(n - 9));

            q.dark[y * n + x] ^= 1;
        }
        render(&q, s_img, w, w, 0, 0, 4, 4, 255, 0);
        got = 0xDEADBEEFu;
        r = seedqr_read_gray(s_img, w, w, &got);
        ok_few += r != SEEDQR_SEED;
        wrong += r == SEEDQR_SEED && got != seed;
    }
    CHECK_EQ_INT(ok_few, 20);
    CHECK_EQ_INT(wrong, 0);
    seedqr_read_end();
}

static void test_grey(void)
{
    uint16_t px[4] = { 0x0000, 0xFFFF, 0xF800, 0x07E0 }; /* black, white, red, green */
    uint8_t g[4];

    camscan_grey(px, g, 4);
    CHECK_EQ_INT(g[0], 0);
    CHECK_EQ_INT(g[1] >= 245, 1);
    CHECK_EQ_INT(g[3] > g[2], 1); /* green is lighter than red */
    CHECK_EQ_INT(g[2] > 50 && g[2] < 100, 1);
}

void test_qr(void);
void test_seedqr(void);

void test_qr(void)
{
    test_shape();
    test_versions();
    test_patterns();
    test_mask_choice();
    test_round_trip();
    test_small_and_noisy();
    test_foreign();
    test_damage();
    test_grey();
    test_seedqr();
}
