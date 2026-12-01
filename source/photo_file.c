#include "photo_file.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "photo.h"
#include "png.h"
#include "save_io.h"

/* A photo's file (photo_file.h, row 7-11). */

void photo_rows(const uint8_t *fb, int w, int h, uint8_t *raw)
{
    int x, y;

    for (y = 0; y < h; y++) {
        *raw++ = 0; /* no filter */
        for (x = 0; x < w; x++) {
            const uint8_t *px = fb + ((size_t)x * (size_t)h + (size_t)(h - 1 - y)) * 3;

            *raw++ = px[2]; /* red */
            *raw++ = px[1];
            *raw++ = px[0];
        }
    }
}

static size_t raw_size(int w, int h)
{
    return (size_t)h * (1 + 3 * (size_t)w);
}

size_t photo_png_size(int w, int h)
{
    /* As png_write.c counts it: signature, IHDR, IDAT and IEND, and in
     * the IDAT the zlib head, a 5-byte head per stored block of 65535
     * bytes, the rows and the Adler-32. */
    size_t raw_n = raw_size(w, h);

    return 8 + 25 + 12 + 12 + 2 + (raw_n + 65534) / 65535 * 5 + raw_n + 4;
}

size_t photo_png(const uint8_t *fb, int w, int h, uint8_t *raw, uint8_t *out, size_t cap)
{
    if (cap < photo_png_size(w, h))
        return 0;
    photo_rows(fb, w, h, raw);
    return png_encode_raw(out, cap, w, h, 8, 2, raw, raw_size(w, h), NULL, 0, NULL, 0);
}

int photo_name_number(const char *name)
{
    int i, n = 0;

    if (strlen(name) != 14)
        return 0;
    for (i = 0; i < 6; i++)
        if (tolower((unsigned char)name[i]) != "photo_"[i])
            return 0;
    for (i = 6; i < 10; i++) {
        if (!isdigit((unsigned char)name[i]))
            return 0;
        n = n * 10 + (name[i] - '0');
    }
    for (i = 10; i < 14; i++)
        if (tolower((unsigned char)name[i]) != ".png"[i - 10])
            return 0;
    return n;
}

int photo_free(const char *dir, int max)
{
    static uint8_t used[PHOTO_MAX / 8 + 1];
    DIR *d;
    struct dirent *e;
    int n, hi = 0;

    if (max > PHOTO_MAX)
        max = PHOTO_MAX;
    memset(used, 0, sizeof used);
    if ((d = opendir(dir)) != NULL) {
        while ((e = readdir(d)) != NULL) {
            n = photo_name_number(e->d_name);
            if (n < 1 || n > max)
                continue;
            used[n >> 3] |= (uint8_t)(1u << (n & 7));
            if (n > hi)
                hi = n;
        }
        closedir(d);
    }
    if (hi < max)
        return hi + 1;
    for (n = 1; n <= max; n++)
        if (!(used[n >> 3] & (1u << (n & 7))))
            return n;
    return -1;
}

bool photo_path(char out[SAVE_PATH_MAX], const char *dir, int n)
{
    int len = snprintf(out, SAVE_PATH_MAX, "%s/photo_%04d.png", dir, n);

    return len > 0 && len < SAVE_PATH_MAX;
}

/* size bytes of png written whole to path; a part-written file removed. */
static bool write_file(const char *path, const uint8_t *png, size_t size)
{
    FILE *f = fopen(path, "wb");
    bool ok;

    if (f == NULL)
        return false;
    ok = fwrite(png, 1, size, f) == size;
    ok = fclose(f) == 0 && ok;
    if (!ok)
        remove(path);
    return ok;
}

int photo_save(const char *dir, int max, const uint8_t *fb, int w, int h, int *number)
{
    char path[SAVE_PATH_MAX];
    size_t size = photo_png_size(w, h);
    uint8_t *raw, *png;
    int n, said = PHOTO_MSG_FAILED;

    if (!save_make_dirs(dir))
        return PHOTO_MSG_FAILED;
    n = photo_free(dir, max);
    if (n < 0)
        return PHOTO_MSG_FULL;
    if (!photo_path(path, dir, n))
        return PHOTO_MSG_FAILED;
    raw = malloc(raw_size(w, h));
    png = malloc(size);
    if (raw != NULL && png != NULL && photo_png(fb, w, h, raw, png, size) == size &&
        write_file(path, png, size)) {
        *number = n;
        said = PHOTO_MSG_SAVED;
    }
    free(raw);
    free(png);
    return said;
}
