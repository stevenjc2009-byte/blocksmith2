#include <string.h>

#include "quirc.h"
#include "seedqr.h"

/* Reading a seed from a grey picture with quirc (lib/quirc, ISC licence). */

static struct quirc *s_q;
static int s_w, s_h;

static struct quirc *reader(int w, int h)
{
    if (s_q != NULL && (s_w != w || s_h != h))
        seedqr_read_end();
    if (s_q == NULL) {
        s_q = quirc_new();
        if (s_q != NULL && quirc_resize(s_q, w, h) < 0) {
            quirc_destroy(s_q);
            s_q = NULL;
        }
        s_w = w;
        s_h = h;
    }
    return s_q;
}

void seedqr_read_end(void)
{
    if (s_q != NULL)
        quirc_destroy(s_q);
    s_q = NULL;
}

SeedQrRead seedqr_read_gray(const uint8_t *gray, int w, int h, uint32_t *seed)
{
    static struct quirc_code code; /* about 3 KB and 9 KB: off the stack */
    static struct quirc_data data;
    SeedQrRead found = SEEDQR_NOTHING;
    struct quirc *q = reader(w, h);
    uint8_t *image;
    int i, n, iw, ih;

    if (q == NULL)
        return SEEDQR_NOTHING;
    image = quirc_begin(q, &iw, &ih);
    memcpy(image, gray, (size_t)w * (size_t)h);
    quirc_end(q);
    n = quirc_count(q);
    for (i = 0; i < n; i++) {
        quirc_extract(q, i, &code);
        if (quirc_decode(&code, &data) != QUIRC_SUCCESS)
            continue;
        if (data.data_type == QUIRC_DATA_TYPE_BYTE &&
            seedqr_parse((const char *)data.payload, (size_t)data.payload_len, seed))
            return SEEDQR_SEED;
        found = SEEDQR_FOREIGN;
    }
    return found;
}
