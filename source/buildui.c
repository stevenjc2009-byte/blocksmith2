#include "buildui.h"

#include <stdio.h>

#include "bag.h"
#include "font.h"
#include "saveui.h"
#include "settings.h"

/* The TOOLS tab and panel (buildui.h, row 9-12). */

static const BuildReq s_btn[BUILDUI_PAGES][2][BUILDUI_COLS] = {
    { { BREQ_MARK_A, BREQ_MARK_B, BREQ_LINE, BREQ_CLEAR },
      { BREQ_FILL, BREQ_WALL, BREQ_COPY, BREQ_PASTE } },
    { { BREQ_UNDO, BREQ_SPHERE, BREQ_HOLLOW, BREQ_CIRCLE },
      { BREQ_REPLACE, BREQ_MIRROR, BREQ_NONE, BREQ_NONE } },
    { { BREQ_SAVE, BREQ_LOAD, BREQ_SLOT, BREQ_NONE },
      { BREQ_NONE, BREQ_NONE, BREQ_NONE, BREQ_NONE } },
};
static const char *const s_name[BREQ_COUNT] = { "", "MARK A", "MARK B", "FILL", "WALL",
                                                "LINE", "COPY", "PASTE", "CLEAR", "UNDO",
                                                "SPHERE", "HOLLOW", "CIRCLE", "REPLACE", "MIRROR",
                                                "SAVE", "LOAD", "SLOT" };

bool buildui_tab_hit(int x, int y)
{
    return x >= BUILDUI_TAB_X && x < BUILDUI_TAB_X + BUILDUI_TAB_W && y >= BUILDUI_TAB_Y &&
           y < BUILDUI_TAB_Y + BUILDUI_TAB_H;
}

static int btn_x(int c)
{
    return BUILDUI_X0 + c * (BUILDUI_BTN_W + BUILDUI_GAP);
}

static int btn_y(int r)
{
    return BUILDUI_Y0 + r * (BUILDUI_BTN_H + BUILDUI_GAP);
}

BuildReq buildui_button_at(int page, int x, int y)
{
    int r, c;

    if (page < 0 || page >= BUILDUI_PAGES)
        return BREQ_NONE;
    for (r = 0; r < 2; r++)
        for (c = 0; c < BUILDUI_COLS; c++)
            if (x >= btn_x(c) && x < btn_x(c) + BUILDUI_BTN_W && y >= btn_y(r) &&
                y < btn_y(r) + BUILDUI_BTN_H)
                return s_btn[page][r][c];
    return BREQ_NONE;
}

bool buildui_more_hit(int x, int y)
{
    return x >= BUILDUI_MORE_X && x < BUILDUI_MORE_X + BUILDUI_MORE_W && y >= BUILDUI_MORE_Y &&
           y < BUILDUI_MORE_Y + BUILDUI_MORE_H;
}

bool buildui_touch(Build *bd, GameMode mode, bool picker_open, int x, int y)
{
    BuildReq b;

    if (mode != GAMEMODE_CREATIVE)
        return false;
    if (!picker_open && buildui_tab_hit(x, y)) {
        bd->open = !bd->open;
        return true;
    }
    if (!bd->open)
        return false;
    if (buildui_more_hit(x, y)) {
        bd->page = (bd->page + 1) % BUILDUI_PAGES;
        return true;
    }
    b = buildui_button_at(bd->page, x, y);
    if (b == BREQ_NONE)
        return false;
    bd->req = b;
    return true;
}

static void label(unsigned char *buf, int w, int h, int x, int y, int bw, int bh, const char *s,
                  int scale)
{
    if (scale > 1 && font_text_width(s, scale) > bw - 4)
        scale = 1; /* a long word in small letters */
    font_draw_bgr8(buf, w, h, x + (bw - font_text_width(s, scale)) / 2, y + (bh - FONT_H * scale) / 2,
                   s, scale, 255, 255, 255);
}

static void marks_line(const Build *bd, char out[40])
{
    char a[16] = "A NONE", b[16] = "B NONE";

    if (bd->has_a)
        snprintf(a, sizeof a, "A %d %d %d", bd->a[0], bd->a[1], bd->a[2]);
    if (bd->has_b)
        snprintf(b, sizeof b, "B %d %d %d", bd->b[0], bd->b[1], bd->b[2]);
    snprintf(out, 40, "%s  %s", a, b);
}

void buildui_draw_bgr8(unsigned char *buf, int w, int h, const Build *bd, GameMode mode,
                       bool picker_open)
{
    int r, c, shade;
    char line[40], slot[8];

    if (mode != GAMEMODE_CREATIVE || picker_open)
        return;
    bag_rect_bgr8(buf, w, h, BUILDUI_TAB_X, BUILDUI_TAB_Y, BUILDUI_TAB_W, BUILDUI_TAB_H,
                  bd->open ? BAG_OPEN_R : SAVEUI_R, bd->open ? BAG_OPEN_G : SAVEUI_G,
                  bd->open ? BAG_OPEN_B : SAVEUI_B);
    label(buf, w, h, BUILDUI_TAB_X, BUILDUI_TAB_Y, BUILDUI_TAB_W, BUILDUI_TAB_H, "TOOLS", 2);
    if (!bd->open)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BUILDUI_PANEL_Y, BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD,
                  BUILDUI_PANEL_H, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    for (r = 0; r < 2; r++)
        for (c = 0; c < BUILDUI_COLS; c++) {
            BuildReq q = s_btn[bd->page % BUILDUI_PAGES][r][c];

            if (q == BREQ_NONE)
                continue;
            shade = (q == BREQ_MARK_A && bd->has_a) || (q == BREQ_MARK_B && bd->has_b);
            bag_rect_bgr8(buf, w, h, btn_x(c), btn_y(r), BUILDUI_BTN_W, BUILDUI_BTN_H,
                          shade ? 150 : SAVEUI_R, shade ? 70 : SAVEUI_G, shade ? 70 : SAVEUI_B);
            snprintf(slot, sizeof slot, "SLOT %d", bd->slot % 10 + 1);
            label(buf, w, h, btn_x(c), btn_y(r), BUILDUI_BTN_W, BUILDUI_BTN_H, q == BREQ_SLOT ? slot : s_name[q], 2);
        }
    bag_rect_bgr8(buf, w, h, BUILDUI_MORE_X, BUILDUI_MORE_Y, BUILDUI_MORE_W, BUILDUI_MORE_H, SAVEUI_R,
                  SAVEUI_G, SAVEUI_B);
    label(buf, w, h, BUILDUI_MORE_X, BUILDUI_MORE_Y, BUILDUI_MORE_W, BUILDUI_MORE_H,
          bd->page == BUILDUI_PAGES - 1 ? "BACK" : "MORE", 2);
    marks_line(bd, line);
    font_draw_bgr8(buf, w, h, BUILDUI_X0, BUILDUI_INFO_Y, line, 1, 255, 255, 255);
    if (build_busy(bd))
        snprintf(line, sizeof line, "WORKING %d OF %d", bd->job.pos & 0xFFFF, bd->job.total & 0xFFFF);
    else
        build_note_text(bd, line);
    font_draw_bgr8(buf, w, h, BUILDUI_X0, BUILDUI_INFO_Y + 14, line, 1, 255, 220, 120);
}
