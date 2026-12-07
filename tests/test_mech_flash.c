#include <stdint.h>
#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "block.h"
#include "hotbar.h"
#include "item.h"
#include "tool.h"

/* MECH-3: the wear bar of a tool with 3 or fewer uses left blinks white. */

#define BW 320
#define BH 240
static unsigned char s_pic[BW * BH * 3];
static uint32_t s_atlas[16 * 16 * 16];

static int px(int x, int y)
{
    int i = (x * BH + (BH - 1 - y)) * 3;

    return s_pic[i + 2] << 16 | s_pic[i + 1] << 8 | s_pic[i];
}

/* The first bar pixel of a stone axe at this many uses left, at this beat. */
static int bar(int count, int tick)
{
    int x0 = HOTBAR_X0, y0 = HOTBAR_Y0;

    hotbar_flash_set(tick);
    memset(s_pic, 0x55, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_STONE_AXE, count);
    return px(x0 + 4, y0 + 27);
}

void test_mech_flash(void)
{
    Hotbar hb;
    int t;

    hotbar_flash_set(0);
    CHECK_EQ_INT(hotbar_flash_on(), 0);
    hotbar_flash_set(HOTBAR_FLASH_FRAMES - 1);
    CHECK_EQ_INT(hotbar_flash_on(), 0);
    hotbar_flash_set(HOTBAR_FLASH_FRAMES);
    CHECK_EQ_INT(hotbar_flash_on(), 1);
    hotbar_flash_set(2 * HOTBAR_FLASH_FRAMES);
    CHECK_EQ_INT(hotbar_flash_on(), 0);
    /* 3, 2 and 1 uses left: red, then white, then red again. */
    for (t = 1; t <= 3; t++) {
        CHECK_EQ_INT(bar(t, 0) != 0xFFFFFF, 1);
        CHECK_EQ_INT(bar(t, HOTBAR_FLASH_FRAMES - 1) != 0xFFFFFF, 1);
        CHECK_EQ_INT(bar(t, HOTBAR_FLASH_FRAMES), 0xFFFFFF);
        CHECK_EQ_INT(bar(t, 2 * HOTBAR_FLASH_FRAMES) != 0xFFFFFF, 1);
    }
    CHECK_EQ_INT(bar(1, 0), 0xFF0300);
    /* 4 uses left and more: never white, whatever the beat. */
    for (t = 4; t <= 6; t++)
        CHECK_EQ_INT(bar(t, HOTBAR_FLASH_FRAMES) != 0xFFFFFF, 1);
    /* A new tool has no bar to blink. */
    hotbar_flash_set(HOTBAR_FLASH_FRAMES);
    memset(s_pic, 0x55, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, HOTBAR_X0, HOTBAR_Y0, ITEM_STONE_AXE, TOOL_STONE_USES);
    CHECK_EQ_INT(px(HOTBAR_X0 + 4, HOTBAR_Y0 + 27), 0x555555);
    /* The beat is the number of hotbar draws. */
    hotbar_init(&hb);
    hb.block[0] = ITEM_STONE_AXE;
    hb.count[0] = 2;
    hotbar_flash_set(HOTBAR_FLASH_FRAMES - 1);
    hotbar_draw_bgr8(s_pic, BW, BH, &hb, s_atlas);
    CHECK_EQ_INT(hotbar_flash_on(), 1);
    CHECK_EQ_INT(px(HOTBAR_X0 + 4, HOTBAR_Y0 + 27) != 0xFFFFFF, 1); /* drawn before the beat moved */
    hotbar_draw_bgr8(s_pic, BW, BH, &hb, s_atlas);
    CHECK_EQ_INT(px(HOTBAR_X0 + 4, HOTBAR_Y0 + 27), 0xFFFFFF);
    hotbar_flash_set(0);
}
