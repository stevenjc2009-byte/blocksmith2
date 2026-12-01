#include <string.h>

#include "update_ca.h"
#include "update_pem.h"

/* The update check's roots as PEM (update_pem.h). */

#define LINE 64 /* base64 characters a line */

static const char k_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char k_begin[] = "-----BEGIN CERTIFICATE-----\n";
static const char k_end[] = "-----END CERTIFICATE-----\n";

/* Base64 characters for n DER bytes, padding included. */
static size_t b64_len(unsigned n)
{
    return 4u * ((n + 2) / 3);
}

static size_t one_size(unsigned n)
{
    size_t c = b64_len(n);

    return (sizeof k_begin - 1) + c + (c + LINE - 1) / LINE + (sizeof k_end - 1);
}

size_t upd_pem_size(void)
{
    size_t total = 0;
    int i;

    for (i = 0; i < UPD_CA_COUNT; i++)
        total += one_size(g_upd_ca[i].len);
    return total;
}

/* One certificate at p; returns the end. */
static char *put_one(char *p, const UpdCa *ca)
{
    unsigned i, col = 0;

    memcpy(p, k_begin, sizeof k_begin - 1);
    p += sizeof k_begin - 1;
    for (i = 0; i < ca->len; i += 3) {
        unsigned n = ca->len - i < 3 ? ca->len - i : 3;
        unsigned v = (unsigned)ca->der[i] << 16;
        int k;

        if (n > 1)
            v |= (unsigned)ca->der[i + 1] << 8;
        if (n > 2)
            v |= ca->der[i + 2];
        for (k = 0; k < 4; k++) {
            *p++ = (unsigned)k <= n ? k_b64[(v >> (18 - 6 * k)) & 63] : '=';
            if (++col == LINE) {
                *p++ = '\n';
                col = 0;
            }
        }
    }
    if (col != 0)
        *p++ = '\n';
    memcpy(p, k_end, sizeof k_end - 1);
    return p + sizeof k_end - 1;
}

size_t upd_pem_build(char *out, size_t cap)
{
    size_t need = upd_pem_size();
    char *p = out;
    int i;

    if (cap < need + 1)
        return 0;
    for (i = 0; i < UPD_CA_COUNT; i++)
        p = put_one(p, &g_upd_ca[i]);
    *p = 0;
    return (size_t)(p - out);
}
