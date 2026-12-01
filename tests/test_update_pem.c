#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "update_ca.h"
#include "update_pem.h"

/* ssl- group: the roots as PEM (update_pem.h) decode back to the table's
 * DER, byte for byte, in the layout libcurl's CA blob reads. */

static int b64v(char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 26;
    if (c >= '0' && c <= '9')
        return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* Decode the base64 between two markers into out; returns bytes, -1 bad. */
static int decode(const char *s, const char *end, unsigned char *out)
{
    unsigned acc = 0;
    int bits = 0, n = 0;

    for (; s < end; s++) {
        if (*s == '\n' || *s == '=')
            continue;
        if (b64v(*s) < 0)
            return -1;
        acc = acc << 6 | (unsigned)b64v(*s);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[n++] = (unsigned char)(acc >> bits);
        }
    }
    return n;
}

static void roundtrip(void)
{
    size_t need = upd_pem_size();
    char *pem = malloc(need + 1);
    unsigned char *der = malloc(4096);
    const char *p = pem;
    int i, longest = 0;

    CHECK_EQ_INT((pem != NULL && der != NULL), 1);
    CHECK_EQ_INT((upd_pem_build(pem, need + 1) == need), 1);
    CHECK_EQ_INT((strlen(pem) == need), 1);
    for (i = 0; i < UPD_CA_COUNT; i++) {
        const char *b = strstr(p, "-----BEGIN CERTIFICATE-----\n");
        const char *e = b ? strstr(b, "-----END CERTIFICATE-----\n") : NULL;
        const char *q;
        int n;

        CHECK_EQ_INT((b == p && e != NULL), 1);
        if (b == NULL || e == NULL)
            break;
        b += 28;
        n = decode(b, e, der);
        CHECK_EQ_INT((n == (int)g_upd_ca[i].len), 1);
        CHECK_EQ_INT((n == (int)g_upd_ca[i].len && memcmp(der, g_upd_ca[i].der, g_upd_ca[i].len) == 0), 1);
        for (q = b; q < e;) { /* no line over 64 characters */
            const char *nl = memchr(q, '\n', (size_t)(e - q));
            int len;

            CHECK_EQ_INT((nl != NULL), 1); /* every line ends in LF */
            if (nl == NULL)
                break;
            len = (int)(nl - q);
            if (len > longest)
                longest = len;
            q = nl + 1;
        }
        p = e + 26;
    }
    CHECK_EQ_INT((*p == 0), 1); /* nothing after the last one */
    CHECK_EQ_INT((longest == 64), 1);
    CHECK_EQ_INT((strchr(pem, '\r') == NULL), 1);
    free(pem);
    free(der);
}

static void small(void)
{
    size_t need = upd_pem_size();
    char *buf = malloc(need + 1);

    CHECK_EQ_INT((buf != NULL), 1);
    CHECK_EQ_INT((upd_pem_build(buf, need) == 0), 1); /* no room for the ending 0 */
    CHECK_EQ_INT((upd_pem_build(buf, 0) == 0), 1);
    CHECK_EQ_INT((upd_pem_build(buf, need + 1) == need), 1);
    free(buf);
}

void test_update_pem(void)
{
    roundtrip();
    small();
}
