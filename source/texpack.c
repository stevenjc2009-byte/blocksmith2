#include "texpack.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "blocktex.h"
#include "png.h"
#include "save_io.h"

/* Texture packs on the SD card (row 7-12, texpack.h). */

#define ATLAS_TEXELS (BLOCKTEX_TEXELS)

bool texpack_name_valid(const char *name)
{
    size_t n = strlen(name), i;

    if (n == 0 || n > TEXPACK_NAME_MAX)
        return false;
    for (i = 0; i < n; i++) {
        char c = name[i];

        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '-' || c == '_'))
            return false;
    }
    return true;
}

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

/* Names compared with letters' case ignored: below 0 if a sorts first. */
static int name_order(const char *a, const char *b)
{
    for (; *a != '\0' && upper(*a) == upper(*b); a++, b++)
        ;
    return (unsigned char)upper(*a) - (unsigned char)upper(*b);
}

int texpack_list(const char *root, char names[][TEXPACK_NAME_SIZE], int cap)
{
    char dir[SAVE_PATH_MAX], sub[SAVE_PATH_MAX];
    DIR *d;
    struct dirent *e;
    int n = 0;

    if (cap <= 0 || !save_join(dir, root, TEXPACK_DIR) || (d = opendir(dir)) == NULL)
        return 0;
    while ((e = readdir(d)) != NULL) {
        DIR *is;
        int i;

        if (!texpack_name_valid(e->d_name) || !save_join(sub, dir, e->d_name) ||
            (is = opendir(sub)) == NULL)
            continue; /* a bad name, or a file */
        closedir(is);
        if (n == cap) {
            if (name_order(e->d_name, names[n - 1]) >= 0)
                continue;
            n--; /* the last by name goes */
        }
        for (i = n; i > 0 && name_order(names[i - 1], e->d_name) > 0; i--)
            memcpy(names[i], names[i - 1], TEXPACK_NAME_SIZE);
        strcpy(names[i], e->d_name);
        n++;
    }
    closedir(d);
    return n;
}

/* Is the tile whose top-left texel is at (tx, ty) wholly see-through? */
static bool clear_tile(const uint32_t *pic, int tx, int ty)
{
    int x, y;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            if ((pic[(ty + y) * BLOCKTEX_SIZE + tx + x] & 0xFF) != 0)
                return false;
    return true;
}

int texpack_overlay(uint32_t *atlas, const uint32_t *pack)
{
    int tile, y, copied = 0;

    for (tile = 0; tile < BLOCKTEX_TILES; tile++) {
        int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
        int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

        if (clear_tile(pack, tx, ty))
            continue; /* left out: the game's own stays */
        for (y = 0; y < BLOCKTEX_TILE; y++)
            memcpy(atlas + (ty + y) * BLOCKTEX_SIZE + tx, pack + (ty + y) * BLOCKTEX_SIZE + tx,
                   BLOCKTEX_TILE * sizeof *atlas);
        copied++;
    }
    return copied;
}

/* pack name's atlas.png, read whole into a buffer of its own (*file, *n):
 * TEXPACK_LOADED if it was, or why not. */
static int read_pack(const char *root, const char *name, uint8_t **file, long *n)
{
    char path[SAVE_PATH_MAX];
    FILE *f;
    int len = snprintf(path, sizeof path, "%s/%s/%s/%s", root, TEXPACK_DIR, name, TEXPACK_FILE);

    *file = NULL;
    if (len <= 0 || len >= (int)sizeof path || (f = fopen(path, "rb")) == NULL)
        return TEXPACK_MISSING;
    if (fseek(f, 0, SEEK_END) != 0 || (*n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return TEXPACK_BAD;
    }
    if (*n > TEXPACK_FILE_MAX) {
        fclose(f);
        return TEXPACK_TOO_BIG;
    }
    *file = malloc(*n > 0 ? (size_t)*n : 1);
    if (*file == NULL) {
        fclose(f);
        return TEXPACK_NO_MEMORY;
    }
    if (fread(*file, 1, (size_t)*n, f) != (size_t)*n) {
        fclose(f);
        free(*file);
        *file = NULL;
        return TEXPACK_BAD;
    }
    fclose(f);
    return TEXPACK_LOADED;
}

int texpack_build(const char *root, const char *name, uint32_t *atlas)
{
    uint8_t *file;
    uint32_t *pic;
    long n = 0;
    int r, w, h, got;

    blocktex_build(atlas);
    if (name[0] == '\0')
        return TEXPACK_BUILTIN;
    if (!texpack_name_valid(name))
        return TEXPACK_MISSING;
    r = read_pack(root, name, &file, &n);
    if (r != TEXPACK_LOADED)
        return r;
    pic = calloc(ATLAS_TEXELS, sizeof *pic); /* zeros: a 256 x 256 pack leaves page 2 clear */
    if (pic == NULL) {
        free(file);
        return TEXPACK_NO_MEMORY;
    }
    /* Decoded aside, and only laid over the atlas whole: a picture that
     * fails half way leaves the game's own untouched. */
    got = png_decode(file, (size_t)n, pic, BLOCKTEX_SIZE, BLOCKTEX_HEIGHT, &w, &h);
    /* Row 9-02: 256 x 256 (page 1 only: a pack made before the sheet grew)
     * or 256 x 512 (both pages). */
    if (got == PNG_TOO_BIG ||
        (got == PNG_OK && (w != BLOCKTEX_SIZE || (h != BLOCKTEX_SIZE && h != BLOCKTEX_HEIGHT))))
        r = TEXPACK_WRONG_SIZE;
    else if (got == PNG_NO_MEMORY)
        r = TEXPACK_NO_MEMORY;
    else if (got != PNG_OK)
        r = TEXPACK_BAD;
    else
        texpack_overlay(atlas, pic);
    free(pic);
    free(file);
    return r;
}

int texpack_write_template(const char *root)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    size_t cap = png_rgba_size(BLOCKTEX_SIZE, BLOCKTEX_HEIGHT), size;
    uint32_t *atlas = malloc(ATLAS_TEXELS * sizeof *atlas);
    uint8_t *png = malloc(cap);
    bool ok = false;
    int len = snprintf(dir, sizeof dir, "%s/%s/%s", root, TEXPACK_DIR, TEXPACK_TEMPLATE);

    if (atlas != NULL && png != NULL && len > 0 && len < (int)sizeof dir &&
        save_join(path, dir, TEXPACK_FILE) && save_make_dirs(dir)) {
        blocktex_build(atlas);
        size = png_encode_rgba(atlas, BLOCKTEX_SIZE, BLOCKTEX_HEIGHT, png, cap);
        ok = size == cap && save_write_file(path, png, size);
    }
    free(png);
    free(atlas);
    return ok ? TEXPACK_SAVED : TEXPACK_NOT_SAVED;
}

const char *texpack_status_text(int status)
{
    static const char *const TEXT[TEXPACK_STATUSES] = {
        "BUILT-IN IN USE",   "PACK IN USE",          "NO ATLAS PNG - BUILT-IN",
        "FILE TOO BIG - BUILT-IN", "BAD PNG - BUILT-IN", "BAD SIZE - BUILT-IN",
        "NO MEMORY - BUILT-IN", "TEMPLATE SAVED",     "TEMPLATE NOT SAVED",
    };

    return status >= 0 && status < TEXPACK_STATUSES ? TEXT[status] : "";
}
