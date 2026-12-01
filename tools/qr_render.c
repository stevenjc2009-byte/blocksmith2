/* Row 9-13: writes the game's own QR codes as PNGs for an independent
 * decoder (tools/qr_check.py). Host tool, built by qr_check.py:
 *
 *   qr_render <outdir> <count> <mode> [scale]
 *
 * count seeds: the edge seeds first, then seed_random() ones. Each code is
 * <outdir>/c<i>.png (8 pixels a module, 4 modules of quiet zone unless
 * scale says otherwise) and a line "c<i>.png <text>" in <outdir>/manifest.txt.
 *   normal     the code as qr_encode() makes it
 *   damage     the same with 4 data modules flipped (error correction mends it)
 *   badformat  the format bits of the next mask over the data of this one
 *              (a reader must not read it as the text)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "png.h"
#include "qr.h"
#include "seedqr.h"

static unsigned s_lcg = 99u;

static unsigned rnd(void)
{
    s_lcg = s_lcg * 1664525u + 1013904223u;
    return s_lcg >> 8;
}

static int in_format(int n, int x, int y)
{
    return (y == 8 && (x <= 8 || x >= n - 8)) || (x == 8 && (y <= 8 || y >= n - 8));
}

/* Is (x, y) a data module? Not a finder or its separator, timing line,
 * format bit or alignment pattern (version 2 up): good enough to put
 * damage where the data is. */
static int in_data(int n, int x, int y)
{
    if (x == 6 || y == 6 || in_format(n, x, y))
        return 0;
    if ((x < 9 && y < 9) || (x >= n - 8 && y < 9) || (x < 9 && y >= n - 8))
        return 0;
    if (n >= 25 && x >= n - 9 && x <= n - 5 && y >= n - 9 && y <= n - 5)
        return 0;
    return 1;
}

int main(int argc, char **argv)
{
    static uint32_t px[(QR_SIZE_MAX + 8) * 8 * (QR_SIZE_MAX + 8) * 8];
    static uint8_t png[400000];
    static const uint32_t edge[] = { 0u, 1u, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 2026u, 10u, 99999u };
    char path[512], text[SEEDQR_PAYLOAD_SIZE];
    int count, i, scale = 8, quiet = 4;
    const char *mode;
    FILE *man, *f;

    if (argc < 4) {
        fprintf(stderr, "usage: qr_render outdir count normal|damage|badformat [scale]\n");
        return 2;
    }
    count = atoi(argv[2]);
    mode = argv[3];
    if (argc > 4)
        scale = atoi(argv[4]);
    snprintf(path, sizeof path, "%s/manifest.txt", argv[1]);
    man = fopen(path, "w");
    if (man == NULL)
        return 1;
    for (i = 0; i < count; i++) {
        QrCode q, other;
        uint32_t seed = i < (int)(sizeof edge / sizeof edge[0]) ? edge[i]
                                                                 : seed_random((uint64_t)i * 104729u + 7u);
        int mask, x, y, span, n;
        size_t size;

        seedqr_payload(seed, text);
        if (!qr_encode(text, &q))
            return 1;
        n = q.size;
        if (strcmp(mode, "damage") == 0) {
            for (x = 0; x < 4;) {
                int dx = (int)(rnd() % (unsigned)n), dy = (int)(rnd() % (unsigned)n);

                if (in_data(n, dx, dy)) {
                    q.dark[dy * n + dx] ^= 1;
                    x++;
                }
            }
        } else if (strcmp(mode, "badformat") == 0) {
            mask = qr_mask_of(&q);
            if (!qr_encode_mask(text, (mask + 1) % QR_MASKS, &other))
                return 1;
            for (y = 0; y < n; y++)
                for (x = 0; x < n; x++)
                    if (in_format(n, x, y) && !(x == 8 && y == n - 8))
                        q.dark[y * n + x] = other.dark[y * n + x];
        }
        span = (n + 2 * quiet) * scale;
        for (y = 0; y < span; y++)
            for (x = 0; x < span; x++)
                px[y * span + x] =
                    qr_dark(&q, x / scale - quiet, y / scale - quiet) ? 0x000000FFu : 0xFFFFFFFFu;
        size = png_encode_rgba(px, span, span, png, sizeof png);
        if (size == 0)
            return 1;
        snprintf(path, sizeof path, "%s/c%d.png", argv[1], i);
        f = fopen(path, "wb");
        if (f == NULL || fwrite(png, 1, size, f) != size)
            return 1;
        fclose(f);
        fprintf(man, "c%d.png %s\n", i, text);
    }
    fclose(man);
    return 0;
}
