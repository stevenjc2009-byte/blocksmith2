#ifndef NET_BUF_H
#define NET_BUF_H

#include <stdbool.h>
#include <stdint.h>

/* mp-: the bytes of a multiplayer message, written and read little-endian
 * with every length checked (docs/multiplayer.md). Pure C, no sockets, so
 * the 3DS, the server and the PC tests share it.
 *
 * A writer that runs out of room sets err and writes nothing more; a
 * reader asked for more than is there sets err and gives 0. Nothing is
 * ever read or written outside the buffer: `hi` keeps the highest byte a
 * reader touched (one past it), so a test can prove no read went past n. */

typedef struct {
    uint8_t *p;
    int cap, n;
    bool err;
} NetW;

typedef struct {
    const uint8_t *p;
    int n, pos;
    int hi; /* one past the highest byte read so far */
    bool err;
} NetR;

void netw_init(NetW *w, uint8_t *buf, int cap);
void netw_u8(NetW *w, unsigned v);
void netw_u16(NetW *w, unsigned v);
void netw_u32(NetW *w, uint32_t v);
void netw_i16(NetW *w, int v); /* clamped to -32768 .. 32767 */
void netw_i32(NetW *w, int32_t v);
void netw_bytes(NetW *w, const void *src, int n);
/* A string of at most max bytes (longer is cut): a length byte, then it. */
void netw_str(NetW *w, const char *s, int max);

/* Reads that went past a reader's n: always 0 (the PC tests check). */
extern unsigned long netr_over;

void netr_init(NetR *r, const uint8_t *buf, int n);
unsigned netr_u8(NetR *r);
unsigned netr_u16(NetR *r);
uint32_t netr_u32(NetR *r);
int netr_i8(NetR *r);
int netr_i16(NetR *r);
int32_t netr_i32(NetR *r);
bool netr_bytes(NetR *r, void *dst, int n);
/* A string written by netw_str(): err if longer than max. out (max + 1
 * bytes) ends with a NUL; any byte outside printable ASCII becomes '?'. */
bool netr_str(NetR *r, char *out, int max);

#endif
