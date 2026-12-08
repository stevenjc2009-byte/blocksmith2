#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#define RM_DIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MAKE_DIR(p) mkdir((p), 0777)
#define RM_DIR(p) rmdir(p)
#endif

#include "save.h"
#include "save_io.h"
#include "test.h"
#include "worldthumb.h"
#include "framebuffer.h"

/* FEAT-6: the worlds' pictures. Files go in a folder of their own under
 * build-host, made and emptied here. */

#define TROOT "build-host/thumbtest"

static uint8_t s_fb[400 * 240 * 3];
static uint32_t s_px[WORLDTHUMB_PX], s_back[WORLDTHUMB_PX];
static unsigned char s_shot[400 * 240 * 3];
static WorldThumbs s_t;

/* A pixel of a w x h picture kept as fb_put_bgr8() describes. */
static uint8_t *at(uint8_t *fb, int h, int x, int y)
{
    return fb + ((size_t)x * (size_t)h + (size_t)(h - 1 - y)) * 3;
}

static void set_rgb(int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t *p = at(s_fb, 240, x, y);

    p[0] = b;
    p[1] = g;
    p[2] = r;
}

static void test_make(void)
{
    int x, y;

    memset(s_fb, 0, sizeof s_fb);
    /* the middle 240 square starts at x 80: paint the left strip (not in
     * it) white, then the square's top-left 240/64 area half red */
    for (x = 0; x < 80; x++)
        for (y = 0; y < 240; y++)
            set_rgb(x, y, 255, 255, 255);
    for (x = 80; x < 83; x++) /* the first area is x 80..82, y 0..2: 9 pixels */
        for (y = 0; y < 3; y++)
            set_rgb(x, y, (x + y) % 2 ? 0 : 180, 0, 90);
    set_rgb(80 + 239, 239, 160, 20, 30); /* the last area (4 x 4) has one red pixel */
    worldthumb_make(s_fb, 400, 240, s_px);
    /* 5 of the 9 are red 180: mean 100; blue 90 everywhere */
    CHECK_EQ_INT((int)(s_px[0] >> 24), 180 * 5 / 9);
    CHECK_EQ_INT((int)(s_px[0] >> 8 & 0xFF), 90);
    CHECK_EQ_INT((int)(s_px[0] & 0xFF), 0xFF);
    CHECK_EQ_INT((int)(s_px[1] >> 24), 0);                   /* the next area: black */
    CHECK_EQ_INT((int)(s_px[WORLDTHUMB_PX - 1] >> 24), 160 / 16);
    CHECK_EQ_INT((int)(s_px[WORLDTHUMB_SIZE] >> 24), 0);    /* the second row's first area: black */
}

/* The crosshair on the last frame is not part of the picture. */
static void test_no_crosshair(void)
{
    int x, y, i, off = 0;

    for (x = 0; x < 400; x++)
        for (y = 0; y < 240; y++)
            set_rgb(x, y, 40, 90, 160);
    fb_crosshair_bgr8(s_fb, 400, 240);
    worldthumb_make(s_fb, 400, 240, s_px);
    for (i = 0; i < WORLDTHUMB_PX; i++)
        off += s_px[i] != ((uint32_t)40 << 24 | (uint32_t)90 << 16 | (uint32_t)160 << 8 | 0xFFu);
    CHECK_EQ_INT(off, 0);
}

static void dir_of(char out[SAVE_PATH_MAX], int id)
{
    snprintf(out, SAVE_PATH_MAX, TROOT "/worlds/%d", id);
}

static void clean(void)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    int id;

    for (id = 1; id <= 6; id++) {
        dir_of(dir, id);
        save_join(path, dir, WORLDTHUMB_FILE);
        remove(path);
        RM_DIR(dir);
    }
    RM_DIR(TROOT "/worlds");
    RM_DIR(TROOT);
}

static void make_dirs(void)
{
    char dir[SAVE_PATH_MAX];
    int id;

    clean();
    MAKE_DIR("build-host");
    MAKE_DIR(TROOT);
    MAKE_DIR(TROOT "/worlds");
    for (id = 1; id <= 6; id++) {
        dir_of(dir, id);
        MAKE_DIR(dir);
    }
}

static void test_files(void)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    int i, same = 1;
    FILE *f;

    make_dirs();
    for (i = 0; i < WORLDTHUMB_PX; i++)
        s_px[i] = (uint32_t)i * 2654435761u | 0xFFu;
    dir_of(dir, 1);
    CHECK_EQ_INT(worldthumb_load(dir, s_back), 0); /* a world saved before: no picture */
    CHECK_EQ_INT(worldthumb_save(dir, s_px), 1);
    memset(s_back, 0, sizeof s_back);
    CHECK_EQ_INT(worldthumb_load(dir, s_back), 1);
    for (i = 0; i < WORLDTHUMB_PX; i++)
        same &= s_back[i] == s_px[i];
    CHECK_EQ_INT(same, 1);
    /* a damaged file reads as none */
    dir_of(dir, 2);
    save_join(path, dir, WORLDTHUMB_FILE);
    f = fopen(path, "wb");
    if (f) {
        fputs("\x89PNG not really", f);
        fclose(f);
    }
    CHECK_EQ_INT(worldthumb_load(dir, s_back), 0);
}

static void test_draw(void)
{
    uint32_t px[WORLDTHUMB_PX];
    const int side = WORLDTHUMB_SIZE * WORLDTHUMB_SCALE;
    uint8_t *p;
    int i;

    for (i = 0; i < WORLDTHUMB_PX; i++)
        px[i] = 0x102030FFu;
    px[WORLDTHUMB_SIZE + 1] = 0xC08040FFu; /* the picture's (1, 1) */
    memset(s_shot, 0, sizeof s_shot);
    worldthumb_draw_bgr8(s_shot, 400, 240, px);
    p = at(s_shot, 240, WORLDTHUMB_X - 1, WORLDTHUMB_Y + 10); /* the frame, left */
    CHECK_EQ_INT(p[0] + p[1] + p[2], 3 * 255);
    p = at(s_shot, 240, WORLDTHUMB_X + side + 1, WORLDTHUMB_Y + side + 1); /* the frame's far corner */
    CHECK_EQ_INT(p[0] + p[1] + p[2], 3 * 255);
    p = at(s_shot, 240, WORLDTHUMB_X + side + WORLDTHUMB_FRAME, WORLDTHUMB_Y); /* past the frame */
    CHECK_EQ_INT(p[0] + p[1] + p[2], 0);
    p = at(s_shot, 240, WORLDTHUMB_X + 3, WORLDTHUMB_Y + 3); /* (1, 1) at twice the size */
    CHECK_EQ_INT(p[2], 0xC0);
    CHECK_EQ_INT(p[1], 0x80);
    CHECK_EQ_INT(p[0], 0x40);
    p = at(s_shot, 240, WORLDTHUMB_X + 4, WORLDTHUMB_Y + 3); /* (2, 1) */
    CHECK_EQ_INT(p[2], 0x10);
}

static void test_chosen(void)
{
    char dir[SAVE_PATH_MAX];
    int ids[6] = { 1, 2, 3, 4, 5, 6 };
    const uint32_t *got;

    /* world 1 has a picture (test_files), 2 a damaged one, the rest none */
    worldthumbs_forget(&s_t);
    got = worldthumbs_chosen(&s_t, TROOT, ids, 6, 0, 0);
    CHECK_EQ_INT(got != NULL, 1);
    CHECK_EQ_INT(got != NULL && got[5] == s_px[5], 1);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 6, 0, 1) == NULL, 1);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 6, 0, 3) == NULL, 1);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 6, 0, 7) == NULL, 1); /* off the rows */
    /* a picture made after the rows were read is not seen while they stay */
    dir_of(dir, 4);
    worldthumb_save(dir, s_px);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 6, 0, 3) == NULL, 1);
    /* scrolled: world 4 is read again in its new row */
    got = worldthumbs_chosen(&s_t, TROOT, ids, 6, 2, 3);
    CHECK_EQ_INT(got != NULL && got[9] == s_px[9], 1);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 6, 2, 2) == NULL, 1); /* world 3 */
    /* forgotten (a world was played): read again */
    dir_of(dir, 3);
    worldthumb_save(dir, s_px);
    worldthumbs_forget(&s_t);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 6, 2, 2) != NULL, 1);
    /* fewer worlds than rows */
    worldthumbs_forget(&s_t);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 1, 0, 0) != NULL, 1);
    CHECK_EQ_INT(worldthumbs_chosen(&s_t, TROOT, ids, 1, 0, 1) == NULL, 1);
    clean();
}

void test_worldthumb(void)
{
    test_make();
    test_no_crosshair();
    test_files();
    test_draw();
    test_chosen();
}
