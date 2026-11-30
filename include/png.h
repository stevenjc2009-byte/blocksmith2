#ifndef PNG_H
#define PNG_H

#include <stddef.h>
#include <stdint.h>

/* Row 7-12: reading and writing PNG pictures, for texture packs
 * (texpack.h). Pure C, no 3DS calls, so the PC tests run it.
 *
 * Read: not interlaced; grey (bit depth 1, 2, 4 or 8), RGB (8), palette
 * (1, 2, 4 or 8), grey with alpha (8) or RGBA (8); a tRNS chunk's
 * see-through colours are kept. Anything else (16-bit, interlaced, an
 * unknown chunk the file says is critical) is turned down, never guessed
 * at. Every chunk's CRC is checked. Pixels come out as 0xRRGGBBAA, row by
 * row from the top, like blocktex_build()'s picture.
 *
 * Write: RGBA, 8 bits, no filters, the zlib data in stored (not squeezed)
 * blocks: big, but simple, and any paint program reads it. */

enum {
    PNG_OK = 0,
    PNG_NOT_PNG = -1,   /* no PNG signature, or no IHDR first */
    PNG_DAMAGED = -2,   /* a chunk cut short, a CRC wrong, the pixels not unpacking */
    PNG_UNSUPPORTED = -3, /* a kind of PNG this reader does not take */
    PNG_TOO_BIG = -4,   /* wider or taller than the caller allows */
    PNG_NO_MEMORY = -5
};

/* Decode the n bytes of a PNG file. The picture must be at most max_w by
 * max_h; its pixels go into out (room for max_w * max_h), width and height
 * into *w and *h. file is used as working space and comes back changed.
 * Returns PNG_OK or one of the failures above; on a failure out may be
 * part written and *w, *h are 0. Allocates one buffer while it works
 * (the filtered rows) and always frees it. */
int png_decode(uint8_t *file, size_t n, uint32_t *out, int max_w, int max_h, int *w, int *h);

/* Bytes png_encode_rgba() writes for a w x h picture. */
size_t png_rgba_size(int w, int h);

/* Write a w x h picture (0xRRGGBBAA, row by row from the top) as a PNG
 * into out, which holds cap bytes. Returns the PNG's size, or 0 if cap is
 * too small or w or h is not 1 or more. */
size_t png_encode_rgba(const uint32_t *px, int w, int h, uint8_t *out, size_t cap);

/* The lower-level writer png_encode_rgba() uses, which the tests also use
 * to make every kind of PNG the reader takes: the signature, IHDR (w, h,
 * depth, colour type, not interlaced), PLTE (plte_n colours, 3 bytes each)
 * and tRNS (trns_n bytes) if their counts are not 0, the raw rows (each
 * row's filter byte then its bytes, raw_n in all) as stored zlib blocks in
 * one IDAT, then IEND. Returns the size, or 0 if cap is too small. */
size_t png_encode_raw(uint8_t *out, size_t cap, int w, int h, int depth, int ctype,
                      const uint8_t *raw, size_t raw_n, const uint8_t *plte, int plte_n,
                      const uint8_t *trns, int trns_n);

#endif
