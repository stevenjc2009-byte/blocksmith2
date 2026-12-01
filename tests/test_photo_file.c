#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "framebuffer.h"
#include "photo.h"
#include "photo_file.h"
#include "png.h"
#include "save_io.h"
#include "test.h"
#include "test_backup_files.h"

/* Row 7-11: a photo's file (photo_file.h): the 3DS's sideways BGR picture
 * turned into PNG rows the right way up and round, the PNG reading back
 * as the picture, the file names and numbers (the next past the highest,
 * gaps once that runs out, a full folder), and saving. The files go in a
 * folder of their own under build-host (wiped first). */

#define ROOT "build-host/photo"

static uint8_t s_fb[PHOTO_W * PHOTO_H * 3];
static uint32_t s_back[PHOTO_W * PHOTO_H];
static uint8_t s_file[300000];

/* A picture whose every pixel differs: red from x, green from y, blue
 * from both. */
static void paint(uint8_t *fb, int w, int h)
{
    int x, y;

    for (x = 0; x < w; x++)
        for (y = 0; y < h; y++)
            fb_put_bgr8(fb, w, h, x, y, (unsigned char)x, (unsigned char)(y * 3),
                        (unsigned char)(x + 7 * y));
}

static uint32_t painted(int x, int y)
{
    return ((uint32_t)(x & 255) << 24) | ((uint32_t)((y * 3) & 255) << 16) |
           ((uint32_t)((x + 7 * y) & 255) << 8) | 0xFFu;
}

static void test_rows(void)
{
    /* 3 x 2, written by hand the way the 3DS keeps it: column by column
     * from the left, each from the bottom row up, blue green red. */
    static const uint8_t FB[3 * 2 * 3] = {
        /* x 0: y 1, y 0 */ 1, 2, 3, 4, 5, 6,
        /* x 1 */ 7, 8, 9, 10, 11, 12,
        /* x 2 */ 13, 14, 15, 16, 17, 18,
    };
    static const uint8_t ROWS[2 * (1 + 9)] = {
        0, 6, 5, 4, 12, 11, 10, 18, 17, 16, /* top row: y 0 */
        0, 3, 2, 1, 9, 8, 7, 15, 14, 13,
    };
    uint8_t raw[sizeof ROWS + 4];

    memset(raw, 0xEE, sizeof raw);
    photo_rows(FB, 3, 2, raw);
    CHECK_EQ_INT(memcmp(raw, ROWS, sizeof ROWS), 0);
    CHECK_EQ_INT(raw[sizeof ROWS], 0xEE); /* nothing past the rows */
}

/* fb as a PNG, read back: is it the painted picture? */
static int png_matches(const uint8_t *png, size_t n, int w, int h)
{
    static uint8_t copy[sizeof s_file];
    int rw = 0, rh = 0, x, y, wrong = 0;

    memcpy(copy, png, n);
    if (png_decode(copy, n, s_back, PHOTO_W, PHOTO_H, &rw, &rh) != PNG_OK || rw != w || rh != h)
        return 0;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            wrong += s_back[y * w + x] != painted(x, y);
    return wrong == 0;
}

static void test_png_out(void)
{
    uint8_t *raw = malloc(PHOTO_H * (1 + 3 * PHOTO_W));
    size_t n;

    paint(s_fb, 5, 4);
    n = photo_png(s_fb, 5, 4, raw, s_file, sizeof s_file);
    CHECK_EQ_INT((int)n, (int)photo_png_size(5, 4));
    CHECK_EQ_INT(png_matches(s_file, n, 5, 4), 1);
    CHECK_EQ_INT(s_file[25], 2); /* IHDR colour type: RGB */
    CHECK_EQ_INT((int)photo_png(s_fb, 5, 4, raw, s_file, n - 1), 0); /* too small */
    paint(s_fb, PHOTO_W, PHOTO_H);
    n = photo_png(s_fb, PHOTO_W, PHOTO_H, raw, s_file, sizeof s_file);
    CHECK_EQ_INT((int)n, (int)photo_png_size(PHOTO_W, PHOTO_H));
    CHECK_EQ_INT(n > 0 && png_matches(s_file, n, PHOTO_W, PHOTO_H), 1);
    free(raw);
}

static void test_names(void)
{
    char path[SAVE_PATH_MAX];

    CHECK_EQ_INT(photo_name_number("photo_0001.png"), 1);
    CHECK_EQ_INT(photo_name_number("photo_0420.png"), 420);
    CHECK_EQ_INT(photo_name_number("PHOTO_9999.PNG"), 9999);
    CHECK_EQ_INT(photo_name_number("photo_0000.png"), 0);
    CHECK_EQ_INT(photo_name_number("photo_001.png"), 0);
    CHECK_EQ_INT(photo_name_number("photo_00012.png"), 0);
    CHECK_EQ_INT(photo_name_number("photo_00a1.png"), 0);
    CHECK_EQ_INT(photo_name_number("photo_0001.bmp"), 0);
    CHECK_EQ_INT(photo_name_number("photo_0001.png.txt"), 0);
    CHECK_EQ_INT(photo_name_number("shot_0001.png"), 0);
    CHECK_EQ_INT(photo_name_number(""), 0);
    CHECK_EQ_INT(photo_path(path, "a/b", 7), 1);
    CHECK_EQ_INT(strcmp(path, "a/b/photo_0007.png"), 0);
    CHECK_EQ_INT(photo_path(path, "a", 9999), 1);
    CHECK_EQ_INT(strcmp(path, "a/photo_9999.png"), 0);
}

static void touch_file(const char *name)
{
    char path[SAVE_PATH_MAX];
    static const uint8_t ONE[1] = { 1 };

    CHECK_EQ_INT(save_join(path, ROOT, name), 1);
    CHECK_EQ_INT(file_write(path, ONE, 1), 1);
}

static void test_numbers(void)
{
    wipe(ROOT);
    CHECK_EQ_INT(photo_free(ROOT, PHOTO_MAX), 1); /* no folder yet */
    CHECK_EQ_INT(save_make_dirs(ROOT), 1);
    CHECK_EQ_INT(photo_free(ROOT, PHOTO_MAX), 1);
    touch_file("photo_0001.png");
    touch_file("photo_0002.png");
    touch_file("photo_0005.png");
    touch_file("photo_0090.txt"); /* not photos: left out */
    touch_file("photo_77.png");
    touch_file("notes.png");
    CHECK_EQ_INT(photo_free(ROOT, PHOTO_MAX), 6);
    /* Past max: the lowest free; all taken: none. */
    CHECK_EQ_INT(photo_free(ROOT, 5), 3);
    touch_file("photo_0003.png");
    touch_file("photo_0004.png");
    CHECK_EQ_INT(photo_free(ROOT, 5), -1);
    CHECK_EQ_INT(photo_free(ROOT, 6), 6);
    touch_file("PHOTO_0006.PNG");
    CHECK_EQ_INT(photo_free(ROOT, 6), -1);
    CHECK_EQ_INT(photo_free(ROOT, PHOTO_MAX), 7);
}

static void test_saving(void)
{
    char path[SAVE_PATH_MAX];
    int number = 0;
    long n;

    wipe(ROOT);
    paint(s_fb, PHOTO_W, PHOTO_H);
    /* The folder is made; the first photo is 1, then 2. */
    CHECK_EQ_INT(photo_save(ROOT "/photos", 3, s_fb, PHOTO_W, PHOTO_H, &number), PHOTO_MSG_SAVED);
    CHECK_EQ_INT(number, 1);
    CHECK_EQ_INT(photo_path(path, ROOT "/photos", 1), 1);
    n = file_read(path, s_file, sizeof s_file);
    CHECK_EQ_INT((int)n, (int)photo_png_size(PHOTO_W, PHOTO_H));
    CHECK_EQ_INT(n > 0 && png_matches(s_file, (size_t)n, PHOTO_W, PHOTO_H), 1);
    CHECK_EQ_INT(photo_save(ROOT "/photos", 3, s_fb, PHOTO_W, PHOTO_H, &number), PHOTO_MSG_SAVED);
    CHECK_EQ_INT(number, 2);
    CHECK_EQ_INT(photo_save(ROOT "/photos", 3, s_fb, PHOTO_W, PHOTO_H, &number), PHOTO_MSG_SAVED);
    CHECK_EQ_INT(number, 3);
    /* Full: nothing written. */
    number = 0;
    CHECK_EQ_INT(photo_save(ROOT "/photos", 3, s_fb, PHOTO_W, PHOTO_H, &number), PHOTO_MSG_FULL);
    CHECK_EQ_INT(number, 0);
    CHECK_EQ_INT(names_in(ROOT "/photos"), 3);
    /* No folder can be made (a file is in the way): failed, nothing left. */
    touch_file("blocked");
    CHECK_EQ_INT(photo_save(ROOT "/blocked/photos", 3, s_fb, PHOTO_W, PHOTO_H, &number),
                 PHOTO_MSG_FAILED);
    wipe(ROOT);
}

void test_photo_file(void)
{
    test_rows();
    test_png_out();
    test_names();
    test_numbers();
    test_saving();
}
