#include "camscan.h"

/* The camera's RGB565 as grey, for the QR reader (camscan.h). */

void camscan_grey(const uint16_t *rgb, uint8_t *grey, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        unsigned p = rgb[i];
        unsigned r = (p >> 11) << 3, g = ((p >> 5) & 63u) << 2, b = (p & 31u) << 3;

        /* 0.30 R + 0.59 G + 0.11 B, in 256ths */
        grey[i] = (uint8_t)((r * 77u + g * 151u + b * 28u) >> 8);
    }
}
