#ifndef SAVE_INTERNAL_H
#define SAVE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "save.h"

/* Byte helpers shared by save.c and save_info.c (the packing halves of
 * save.h): little-endian numbers, and a file's mark, version and CRC. */

static inline void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static inline uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void put_float(uint8_t *p, float f)
{
    uint32_t v;

    memcpy(&v, &f, sizeof v);
    put32(p, v);
}

static inline float get_float(const uint8_t *p)
{
    uint32_t v = get32(p);
    float f;

    memcpy(&f, &v, sizeof f);
    return f;
}

/* Mark and version at the front, CRC of the rest at the end (size bytes in
 * all). */
static inline void seal_as(uint8_t *p, size_t size, const char *mark, uint32_t version)
{
    memcpy(p, mark, 4);
    put32(p + 4, version);
    put32(p + size - 4, save_crc32(p, size - 4));
}

static inline bool sealed_as(const uint8_t *p, size_t size, const char *mark, uint32_t version)
{
    return memcmp(p, mark, 4) == 0 && get32(p + 4) == version &&
           get32(p + size - 4) == save_crc32(p, size - 4);
}

#endif
