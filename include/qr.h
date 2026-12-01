#ifndef QR_H
#define QR_H

#include <stdbool.h>
#include <stdint.h>

/* A small QR code writer (roadmap row 9-13, share a seed by QR code): byte
 * mode, error correction level M, versions 1 to 4 (up to 62 bytes of text),
 * the best of the eight masks by the standard's penalty score. Written from
 * the ISO 18004 rules; the PC tests read its codes with two independent
 * decoders. Pure C, no 3DS calls, so the PC tests can run it. */

#define QR_VERSION_MAX 4
#define QR_SIZE_MAX (QR_VERSION_MAX * 4 + 17) /* 33 modules a side */
#define QR_BYTES_MAX 62                        /* most text version 4 holds at level M */
#define QR_MASKS 8

typedef struct {
    int size;                                /* modules a side: 17 + 4 * version */
    uint8_t dark[QR_SIZE_MAX * QR_SIZE_MAX]; /* 1 dark, 0 light; index y * size + x */
} QrCode;

/* The text as a code, by the mask with the lowest penalty. False if it is
 * empty or longer than QR_BYTES_MAX. */
bool qr_encode(const char *text, QrCode *out);

/* The same with one mask (0 to 7) forced, for the tests. */
bool qr_encode_mask(const char *text, int mask, QrCode *out);

/* Is module (x, y) dark? Off the code reads light (the quiet zone). */
bool qr_dark(const QrCode *q, int x, int y);

/* The mask qr_encode() chose for the code (read back from its format bits),
 * or -1 if they do not read. */
int qr_mask_of(const QrCode *q);

/* The standard's penalty score for the code as drawn (lower is better). */
int qr_penalty(const QrCode *q);

/* The text's data and error correction codewords, interleaved as the code
 * holds them, for the tests: n codewords into out (at most 100); the
 * version in *version. 0 if the text does not fit. */
int qr_codewords(const char *text, uint8_t *out, int *version);

#endif
