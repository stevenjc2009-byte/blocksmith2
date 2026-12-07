#include "build_file.h"

#include <stdio.h>
#include <string.h>

#include "block.h"
#include "save_internal.h"
#include "save_io.h"

/* BUILD-2: builds on the card (build_file.h). */

#define MARK "BS2B"

static uint8_t s_buf[BUILD_FILE_MAX];

size_t build_file_pack(const Build *bd, uint8_t *out)
{
    size_t n = (size_t)bd->clip_dim[0] * (size_t)bd->clip_dim[1] * (size_t)bd->clip_dim[2];
    size_t size = BUILD_FILE_HEAD + n + 4;
    int k;

    for (k = 0; k < 3; k++)
        put32(out + 8 + 4 * k, (uint32_t)bd->clip_dim[k]);
    memcpy(out + BUILD_FILE_HEAD, bd->clip, n);
    seal_as(out, size, MARK, BUILD_FILE_VERSION);
    return size;
}

/* A whole file the game will take (save_read_file()'s test). */
static bool whole(const uint8_t *in, long n, void *arg)
{
    long long cells = 1, i;
    int k;

    (void)arg;
    if (n < BUILD_FILE_HEAD + 4)
        return false;
    for (k = 0; k < 3; k++) {
        uint32_t d = get32(in + 8 + 4 * k);

        if (d < 1 || d > BUILD_MAX_BLOCKS)
            return false;
        cells *= d;
        if (cells > BUILD_MAX_BLOCKS)
            return false;
    }
    if ((long long)n != BUILD_FILE_HEAD + cells + 4 || !sealed_as(in, (size_t)n, MARK, BUILD_FILE_VERSION))
        return false;
    for (i = 0; i < cells; i++)
        if (!block_id_ok(in[BUILD_FILE_HEAD + i]))
            return false;
    return true;
}

bool build_file_unpack(Build *bd, const uint8_t *in, long n)
{
    int k;

    if (!whole(in, n, NULL))
        return false;
    for (k = 0; k < 3; k++)
        bd->clip_dim[k] = (int)get32(in + 8 + 4 * k);
    memcpy(bd->clip, in + BUILD_FILE_HEAD, (size_t)(n - BUILD_FILE_HEAD - 4));
    bd->has_clip = true;
    return true;
}

bool build_file_path(char out[SAVE_PATH_MAX], const char *root, int slot)
{
    int r;

    if (slot < 0 || slot >= BUILD_SLOTS)
        return false;
    r = snprintf(out, SAVE_PATH_MAX, "%s/builds/build%d.dat", root, slot + 1);
    return r > 0 && r < SAVE_PATH_MAX - 4; /* room for its ".tmp" */
}

bool build_file_save(const Build *bd, const char *root, int slot)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];

    if (!bd->has_clip || !build_file_path(path, root, slot) || !save_join(dir, root, "builds") ||
        !save_make_dirs(dir))
        return false;
    return save_write_file(path, s_buf, build_file_pack(bd, s_buf));
}

bool build_file_load(Build *bd, const char *root, int slot)
{
    char path[SAVE_PATH_MAX];
    long n;

    if (!build_file_path(path, root, slot))
        return false;
    n = save_read_file(path, s_buf, sizeof s_buf, whole, NULL);
    return n > 0 && build_file_unpack(bd, s_buf, n);
}
