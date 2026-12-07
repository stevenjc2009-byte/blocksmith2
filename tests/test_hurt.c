#include <string.h>

#include "hurtflash.h"
#include "test.h"

/* LIGHT-19 (opt/looks): the red flash when the player is hurt. */

#define W 400
#define H 240

static unsigned char s_pic[W * H * 3];

static unsigned char *px(int x, int y)
{
    return s_pic + (x * H + (H - 1 - y)) * 3; /* framebuffer.h's layout */
}

static void grey(void)
{
    memset(s_pic, 100, sizeof s_pic);
}

static void stepping(void)
{
    HurtFlash f;

    memset(&f, 0, sizeof f);
    hurtflash_step(&f, 20, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6); /* the first sight of health is not a hurt */
    hurtflash_step(&f, 20, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6);
    hurtflash_step(&f, 18, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 1.0f, 1e-6); /* hurt: full */
    hurtflash_step(&f, 18, 0.15f);
    CHECK_NEAR(hurtflash_level(&f), 0.5f, 1e-4); /* half way through */
    hurtflash_step(&f, 17, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 1.0f, 1e-6); /* hurt again: starts over */
    hurtflash_step(&f, 17, 0.2f);
    hurtflash_step(&f, 19, 0.2f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6); /* a heal is no flash, and it has run out */
    hurtflash_step(&f, 19, 0.3f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6);
    hurtflash_step(&f, 20, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6); /* healing never flashes */
}

/* The steady edge at two hearts or less, alive; gone when healed or dead. */
static void low(void)
{
    HurtFlash f;

    memset(&f, 0, sizeof f);
    hurtflash_step(&f, HURTFLASH_LOW_HALVES + 1, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6); /* above it: none */
    hurtflash_step(&f, HURTFLASH_LOW_HALVES, 0.03f);
    CHECK_NEAR(hurtflash_level(&f), 1.0f, 1e-6); /* the hit still flashes full */
    hurtflash_step(&f, HURTFLASH_LOW_HALVES, 1.0f);
    CHECK_NEAR(hurtflash_level(&f), HURTFLASH_LOW_LEVEL, 1e-6); /* then stays, dim */
    hurtflash_step(&f, HURTFLASH_LOW_HALVES, 60.0f);
    CHECK_NEAR(hurtflash_level(&f), HURTFLASH_LOW_LEVEL, 1e-6);
    CHECK_EQ_INT(HURTFLASH_LOW_LEVEL > 0.0f && HURTFLASH_LOW_LEVEL < 0.5f, 1);
    hurtflash_step(&f, 1, 0.03f);
    hurtflash_step(&f, 1, 1.0f);
    CHECK_NEAR(hurtflash_level(&f), HURTFLASH_LOW_LEVEL, 1e-6); /* half a heart: still */
    hurtflash_step(&f, 0, 0.03f);
    hurtflash_step(&f, 0, 1.0f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6); /* dead: none */
    hurtflash_step(&f, HURTFLASH_LOW_HALVES + 1, 1.0f);
    CHECK_NEAR(hurtflash_level(&f), 0.0f, 1e-6); /* healed: gone */
    CHECK_EQ_INT(HURTFLASH_LOW_HALVES, 4); /* two hearts */
}

static void drawing(void)
{
    unsigned char mid_r, edge_r, edge_g, half_edge_r;

    grey();
    hurtflash_draw_bgr8(s_pic, W, H, 0.0f);
    CHECK_EQ_INT(px(0, 0)[2] == 100 && px(200, 120)[1] == 100, 1); /* no flash, no change */
    hurtflash_draw_bgr8(s_pic, W, H, 1.0f);
    mid_r = px(200, 120)[2];
    edge_r = px(0, 0)[2];
    edge_g = px(0, 0)[1];
    CHECK_EQ_INT(mid_r == 100 && px(30, 30)[2] == 100, 1); /* inside the band nothing changes */
    CHECK_EQ_INT(edge_r > 170 && edge_g < 50, 1); /* the corner is quite red */
    CHECK_EQ_INT(px(399, 239)[2] > 170 && px(0, 239)[2] > 170 && px(399, 0)[2] > 170, 1); /* all four */
    CHECK_EQ_INT(px(200, 0)[2] > mid_r && px(0, 120)[2] > mid_r, 1);                  /* edges over the middle */
    CHECK_EQ_INT(px(15, 60)[2] > mid_r && px(15, 60)[2] < px(2, 60)[2], 1);           /* rising outwards */
    CHECK_EQ_INT(px(15, 60)[2] == px(384, 60)[2] && px(100, 15)[2] == px(100, 224)[2] && px(100, 15)[2] == px(15, 60)[2], 1); /* the same on all four sides */
    grey();
    hurtflash_draw_bgr8(s_pic, W, H, 0.5f);
    half_edge_r = px(0, 0)[2];
    CHECK_EQ_INT(half_edge_r > 100 && half_edge_r < edge_r, 1); /* it fades out */
}

void test_hurtflash(void)
{
    stepping();
    low();
    drawing();
}
