#include <string.h>

#include "dim.h"
#include "dim_banner.h"
#include "font.h"
#include "test.h"
#include "test_dim1.h"

/* DIM-18: the dimension's name shows for DIM_BANNER_FRAMES when the
 * player arrives somewhere new, in capitals the font has, in a box filled
 * with that dimension's haze colour. */

#define W 400
#define H 240

static unsigned char s_buf[W * H * 3];

static void px(int x, int y, unsigned char rgb[3])
{
    int i = (x * H + (H - 1 - y)) * 3;

    rgb[0] = s_buf[i + 2], rgb[1] = s_buf[i + 1], rgb[2] = s_buf[i];
}

static void timing(void)
{
    DimBanner b;
    int i;

    dim_banner_init(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
    CHECK_EQ_INT(dim_banner_see(&b, DIM_HOME), 0); /* opened at home: no box */
    CHECK_EQ_INT(dim_banner_see(&b, DIM_UNDER), 1);
    CHECK_EQ_INT(dim_banner_see(&b, DIM_UNDER), 0); /* once per arrival */
    for (i = 0; i < DIM_BANNER_FRAMES - 1; i++)
        dim_banner_tick(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 1);
    dim_banner_tick(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
    CHECK_EQ_INT(dim_banner_see(&b, DIM_COUNT), 0); /* not a dimension */
    CHECK_EQ_INT(dim_banner_see(&b, DIM_HOME), 1); /* back home: its name */
    CHECK_EQ_INT(b.seen == DIM_HOME && b.left == DIM_BANNER_FRAMES, 1);
}

static void text(void)
{
    char t[DIM_BANNER_TEXT];
    int d, i;

    dim_banner_text(DIM_UNDER, t);
    CHECK_EQ_INT(strcmp(t, "UNDERWORLD"), 0);
    for (d = 0; d < DIM_COUNT; d++) {
        dim_banner_text(d, t);
        CHECK_EQ_INT(t[0] != '\0', 1);
        for (i = 0; t[i]; i++) /* every letter drawn */
            CHECK_EQ_INT(t[i] == ' ' || font_glyph_index(t[i]) >= 0, 1);
    }
}

static void drawing(void)
{
    DimBanner b;
    unsigned char c[3];
    char t[DIM_BANNER_TEXT];
    int x, y, white = 0, above = 0, x0;

    dim_banner_init(&b);
    memset(s_buf, 0, sizeof s_buf);
    dim_banner_draw_bgr8(s_buf, W, H, &b); /* off: untouched */
    for (x = 0; x < (int)sizeof s_buf; x++)
        above += s_buf[x] != 0;
    CHECK_EQ_INT(above, 0);
    dim_banner_see(&b, DIM_UNDER);
    dim_banner_draw_bgr8(s_buf, W, H, &b);
    dim_banner_text(DIM_UNDER, t);
    x0 = (W - font_text_width(t, 2) - 2 * DIM_BANNER_PAD) / 2;
    px(x0 + 2, DIM_BANNER_Y + 2, c); /* inside the edge: the haze's red */
    CHECK_EQ_INT(c[0] == 0x3C && c[1] == 0x10 && c[2] == 0x0C, 1);
    px(x0, DIM_BANNER_Y, c); /* the gold edge */
    CHECK_EQ_INT(c[0] > 200 && c[1] > 150, 1);
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            px(x, y, c);
            if (c[0] == 255 && c[1] == 255 && c[2] == 255)
                white++;
            if (y < DIM_BANNER_Y && (c[0] | c[1] | c[2]))
                above++;
        }
    CHECK_EQ_INT(white > 100, 1); /* the name's letters */
    CHECK_EQ_INT(above, 0);       /* clear of the achievement banner */
}

void test_dim_banner(void)
{
    timing();
    text();
    drawing();
}
