#include "net_buf.h"

#include <string.h>

/* mp-: little-endian bytes with every length checked (net_buf.h). */

void netw_init(NetW *w, uint8_t *buf, int cap)
{
    w->p = buf;
    w->cap = cap > 0 ? cap : 0;
    w->n = 0;
    w->err = false;
}

/* Room for k more bytes? Sets err when not. */
static bool room(NetW *w, int k)
{
    if (w->err || k < 0 || w->n > w->cap - k) {
        w->err = true;
        return false;
    }
    return true;
}

void netw_u8(NetW *w, unsigned v)
{
    if (room(w, 1))
        w->p[w->n++] = (uint8_t)v;
}

void netw_u16(NetW *w, unsigned v)
{
    if (!room(w, 2))
        return;
    w->p[w->n++] = (uint8_t)v;
    w->p[w->n++] = (uint8_t)(v >> 8);
}

void netw_u32(NetW *w, uint32_t v)
{
    if (!room(w, 4))
        return;
    w->p[w->n++] = (uint8_t)v;
    w->p[w->n++] = (uint8_t)(v >> 8);
    w->p[w->n++] = (uint8_t)(v >> 16);
    w->p[w->n++] = (uint8_t)(v >> 24);
}

void netw_i16(NetW *w, int v)
{
    if (v < -32768)
        v = -32768;
    if (v > 32767)
        v = 32767;
    netw_u16(w, (unsigned)(uint16_t)(int16_t)v);
}

void netw_i32(NetW *w, int32_t v)
{
    netw_u32(w, (uint32_t)v);
}

void netw_bytes(NetW *w, const void *src, int n)
{
    if (n > 0 && room(w, n)) {
        memcpy(w->p + w->n, src, (size_t)n);
        w->n += n;
    }
}

void netw_str(NetW *w, const char *s, int max)
{
    int len = 0;

    while (s && s[len] && len < max && len < 255)
        len++;
    netw_u8(w, (unsigned)len);
    netw_bytes(w, s, len);
}

unsigned long netr_over;

void netr_init(NetR *r, const uint8_t *buf, int n)
{
    r->p = buf;
    r->n = n > 0 ? n : 0;
    r->pos = 0;
    r->hi = 0;
    r->err = false;
}

/* The k bytes at the read position, or NULL (and err) past the end. */
static const uint8_t *take(NetR *r, int k)
{
    const uint8_t *at;

    if (r->err || k < 0 || r->pos > r->n - k) {
        r->err = true;
        return NULL;
    }
    at = r->p + r->pos;
    r->pos += k;
    if (r->pos > r->hi)
        r->hi = r->pos;
    if (r->hi > r->n)
        netr_over++; /* never: the check above stops it (the tests watch) */
    return at;
}

unsigned netr_u8(NetR *r)
{
    const uint8_t *b = take(r, 1);

    return b ? b[0] : 0;
}

unsigned netr_u16(NetR *r)
{
    const uint8_t *b = take(r, 2);

    return b ? (unsigned)(b[0] | (b[1] << 8)) : 0;
}

uint32_t netr_u32(NetR *r)
{
    const uint8_t *b = take(r, 4);

    return b ? (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24)
             : 0;
}

int netr_i8(NetR *r)
{
    return (int)(int8_t)(uint8_t)netr_u8(r);
}

int netr_i16(NetR *r)
{
    return (int)(int16_t)(uint16_t)netr_u16(r);
}

int32_t netr_i32(NetR *r)
{
    return (int32_t)netr_u32(r);
}

bool netr_bytes(NetR *r, void *dst, int n)
{
    const uint8_t *b = take(r, n);

    if (b == NULL)
        return false;
    if (n > 0)
        memcpy(dst, b, (size_t)n);
    return true;
}

bool netr_str(NetR *r, char *out, int max)
{
    int len = (int)netr_u8(r), i;
    const uint8_t *b;

    out[0] = '\0';
    if (r->err || len > max) {
        r->err = true;
        return false;
    }
    b = take(r, len);
    if (b == NULL)
        return false;
    for (i = 0; i < len; i++)
        out[i] = b[i] >= 32 && b[i] < 127 ? (char)b[i] : '?';
    out[len] = '\0';
    return true;
}
