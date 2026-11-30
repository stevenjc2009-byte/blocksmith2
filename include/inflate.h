#ifndef INFLATE_H
#define INFLATE_H

#include <stddef.h>
#include <stdint.h>

/* Row 7-12: unpacking zlib data (RFC 1950 round RFC 1951's deflate), for
 * the PNG pictures of texture packs (png.h). Stored, fixed and dynamic
 * Huffman blocks; no preset dictionary. Everything goes into one buffer
 * the caller gives, never past its end, and nothing is allocated. Pure C,
 * no 3DS calls, so the PC tests run it. */

enum {
    INFLATE_OK = 0,
    INFLATE_SHORT = -1,   /* the data ends too soon */
    INFLATE_BAD = -2,     /* not zlib or deflate data that makes sense */
    INFLATE_FULL = -3,    /* it unpacks to more than the buffer holds */
    INFLATE_CHECK = -4    /* unpacked, but the Adler-32 at its end is wrong */
};

/* Unpack n bytes of zlib data (its 2-byte head, the deflate blocks, its
 * Adler-32) into out, at most cap bytes. *got is how many came out (also
 * on a failure, up to where it stopped). Returns INFLATE_OK or one of the
 * failures above. Bytes after the Adler-32 are ignored. */
int inflate_zlib(const uint8_t *in, size_t n, uint8_t *out, size_t cap, size_t *got);

/* The Adler-32 of n bytes (zlib's check), started from adler (1 at
 * first). */
uint32_t inflate_adler32(uint32_t adler, const uint8_t *p, size_t n);

#endif
