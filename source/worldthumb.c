#include "worldthumb.h"

#include <stdlib.h>
#include <string.h>

#include "framebuffer.h"
#include "png.h"
#include "save_io.h"

/* FEAT-6: the worlds' pictures (worldthumb.h). */

void worldthumb_make(const uint8_t *fb, int w, int h, uint32_t px[WORLDTHUMB_PX])
{
    int side = w < h ? w : h, x0 = (w - side) / 2, y0 = (h - side) / 2, u, v, x, y;
    /* fb_crosshair_bgr8()'s box, left out: the rows just over it stand in */
    int lo = -(FB_CROSS_LEN / 2) - 1, hi = FB_CROSS_LEN / 2;

    for (v = 0; v < WORLDTHUMB_SIZE; v++)
        for (u = 0; u < WORLDTHUMB_SIZE; u++) {
            int xa = x0 + u * side / WORLDTHUMB_SIZE, xb = x0 + (u + 1) * side / WORLDTHUMB_SIZE;
            int ya = y0 + v * side / WORLDTHUMB_SIZE, yb = y0 + (v + 1) * side / WORLDTHUMB_SIZE;
            uint32_t r = 0, g = 0, b = 0, n = 0;

            for (x = xa; x < xb; x++)
                for (y = ya; y < yb; y++) {
                    bool aim = x - w / 2 >= lo && x - w / 2 <= hi && y - h / 2 >= lo && y - h / 2 <= hi;
                    int from = aim ? y - (hi - lo + 1) : y;
                    const uint8_t *p = fb + ((size_t)x * (size_t)h + (size_t)(h - 1 - from)) * 3;

                    b += p[0];
                    g += p[1];
                    r += p[2];
                    n++;
                }
            n = n ? n : 1;
            px[v * WORLDTHUMB_SIZE + u] = (r / n) << 24 | (g / n) << 16 | (b / n) << 8 | 0xFFu;
        }
}

static bool path_of(char out[SAVE_PATH_MAX], const char *dir)
{
    return save_join(out, dir, WORLDTHUMB_FILE);
}

bool worldthumb_save(const char *dir, const uint32_t px[WORLDTHUMB_PX])
{
    char path[SAVE_PATH_MAX];
    size_t cap = png_rgba_size(WORLDTHUMB_SIZE, WORLDTHUMB_SIZE), n;
    uint8_t *png;
    bool ok;

    if (!path_of(path, dir) || (png = malloc(cap)) == NULL)
        return false;
    n = png_encode_rgba(px, WORLDTHUMB_SIZE, WORLDTHUMB_SIZE, png, cap);
    ok = n > 0 && save_write_file(path, png, n);
    free(png);
    return ok;
}

/* save_read_file()'s test: the bytes are a PNG of the size, into arg. */
static bool decodes(const uint8_t *buf, long n, void *arg)
{
    int w = 0, h = 0;

    /* png_decode() works in the file's bytes: ours, read just now */
    return png_decode((uint8_t *)buf, (size_t)n, arg, WORLDTHUMB_SIZE, WORLDTHUMB_SIZE, &w, &h) == PNG_OK &&
           w == WORLDTHUMB_SIZE && h == WORLDTHUMB_SIZE;
}

bool worldthumb_load(const char *dir, uint32_t px[WORLDTHUMB_PX])
{
    char path[SAVE_PATH_MAX];
    size_t cap = png_rgba_size(WORLDTHUMB_SIZE, WORLDTHUMB_SIZE) + 1024; /* room for another writer's chunks */
    uint8_t *buf;
    bool ok;

    if (!path_of(path, dir) || (buf = malloc(cap)) == NULL)
        return false;
    ok = save_read_file(path, buf, cap, decodes, px) >= 0;
    free(buf);
    return ok;
}

void worldthumb_draw_bgr8(unsigned char *buf, int w, int h, const uint32_t px[WORLDTHUMB_PX])
{
    const int side = WORLDTHUMB_SIZE * WORLDTHUMB_SCALE, f = WORLDTHUMB_FRAME;
    int x, y;

    for (y = -f; y < side + f; y++)
        for (x = -f; x < side + f; x++) {
            uint32_t c = 0xFFFFFFFFu;

            if (x >= 0 && y >= 0 && x < side && y < side)
                c = px[(y / WORLDTHUMB_SCALE) * WORLDTHUMB_SIZE + x / WORLDTHUMB_SCALE];
            fb_put_bgr8(buf, w, h, WORLDTHUMB_X + x, WORLDTHUMB_Y + y, (unsigned char)(c >> 24),
                        (unsigned char)(c >> 16), (unsigned char)(c >> 8));
        }
}

void worldthumbs_forget(WorldThumbs *t)
{
    memset(t->id, 0, sizeof t->id);
    memset(t->ok, 0, sizeof t->ok);
}

const uint32_t *worldthumbs_chosen(WorldThumbs *t, const char *root, const int *ids, int count,
                                   int top, int sel)
{
    char dir[SAVE_PATH_MAX];
    int i;

    for (i = 0; i < WORLDTHUMB_ROWS; i++) {
        int id = top + i >= 0 && top + i < count ? ids[top + i] : 0;

        if (id == t->id[i])
            continue;
        t->id[i] = id;
        t->ok[i] = id > 0 && save_world_dir(dir, root, id) && worldthumb_load(dir, t->px[i]);
    }
    i = sel - top;
    return i >= 0 && i < WORLDTHUMB_ROWS && t->ok[i] ? t->px[i] : NULL;
}
