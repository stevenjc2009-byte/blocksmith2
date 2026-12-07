#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "build.h"
#include "buildui.h"
#include "font.h"
#include "test.h"

/* Row 9-12: the creative build tools' TOOLS panel and its bottom-screen
 * wiring (split from test_buildtools.c to keep both under 400 lines). */

#define BW 320
#define BH 240

static Build s_b;
static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static void bt_panel(void)
{
    static const BuildReq want[8] = { BREQ_MARK_A, BREQ_MARK_B, BREQ_LINE, BREQ_CLEAR,
                                      BREQ_FILL,   BREQ_WALL,   BREQ_COPY, BREQ_PASTE };
    int i;

    build_init(&s_b);
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, 5, 200), 0); /* shut: no buttons */
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, true, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2), 0);
    CHECK_EQ_INT(s_b.open, 0); /* the picker's page buttons own the place */
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2), 1);
    CHECK_EQ_INT(s_b.open, 1);
    for (i = 0; i < 8; i++) {
        int x = BUILDUI_X0 + (i % 4) * (BUILDUI_BTN_W + BUILDUI_GAP) + BUILDUI_BTN_W / 2;
        int y = BUILDUI_Y0 + (i / 4) * (BUILDUI_BTN_H + BUILDUI_GAP) + BUILDUI_BTN_H / 2;

        s_b.req = BREQ_NONE;
        CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, x, y), 1);
        CHECK_EQ_INT(s_b.req, want[i]);
    }
    CHECK_EQ_INT(buildui_button_at(0, BUILDUI_X0 + BUILDUI_BTN_W + 2, BUILDUI_Y0 + 2), BREQ_NONE); /* the gap */
    /* BUILD-1: MORE turns to page 1, whose first button is UNDO; BACK turns back. */
    s_b.req = BREQ_NONE;
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, BUILDUI_MORE_X + 3, BUILDUI_MORE_Y + 3), 1);
    CHECK_EQ_INT(s_b.page == 1 && s_b.req == BREQ_NONE, 1);
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, BUILDUI_X0 + 2, BUILDUI_Y0 + 2), 1);
    CHECK_EQ_INT(s_b.req, BREQ_UNDO);
    CHECK_EQ_INT(buildui_button_at(1, BUILDUI_X0 + 2, BUILDUI_Y0 + 2), BREQ_UNDO);
    CHECK_EQ_INT(buildui_button_at(0, BUILDUI_X0 + 2, BUILDUI_Y0 + 2), BREQ_MARK_A);
    { /* BUILD-3: the shapes on page 1 */
        static const BuildReq p1[6] = { BREQ_UNDO, BREQ_SPHERE, BREQ_HOLLOW, BREQ_CIRCLE, BREQ_REPLACE, BREQ_MIRROR };

        for (i = 0; i < 6; i++)
            CHECK_EQ_INT(buildui_button_at(1, BUILDUI_X0 + (i % 4) * (BUILDUI_BTN_W + BUILDUI_GAP) + 3,
                                           BUILDUI_Y0 + (i / 4) * (BUILDUI_BTN_H + BUILDUI_GAP) + 3), p1[i]);
    }
    /* BUILD-2: MORE again turns to page 2, SAVE, LOAD and SLOT; BACK to page 0. */
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, BUILDUI_MORE_X + 3, BUILDUI_MORE_Y + 3), 1);
    CHECK_EQ_INT(s_b.page, 2);
    CHECK_EQ_INT(buildui_button_at(2, BUILDUI_X0 + 3, BUILDUI_Y0 + 3), BREQ_SAVE);
    CHECK_EQ_INT(buildui_button_at(2, BUILDUI_X0 + (BUILDUI_BTN_W + BUILDUI_GAP) + 3, BUILDUI_Y0 + 3), BREQ_LOAD);
    CHECK_EQ_INT(buildui_button_at(2, BUILDUI_X0 + 2 * (BUILDUI_BTN_W + BUILDUI_GAP) + 3, BUILDUI_Y0 + 3), BREQ_SLOT);
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, BUILDUI_MORE_X + 3, BUILDUI_MORE_Y + 3), 1);
    CHECK_EQ_INT(s_b.page, 0);
    /* The MORE button clears the marks line (two marks of at most 15
     * letters, buildui.c) and the note's widest text (31 letters). */
    CHECK_EQ_INT(BUILDUI_X0 + font_text_width("A -300000 127 -  B -300000 127 -", 1) < BUILDUI_MORE_X, 1);
    CHECK_EQ_INT(BUILDUI_MORE_X + BUILDUI_MORE_W <= 317 && BUILDUI_MORE_Y + BUILDUI_MORE_H <= BUILDUI_PANEL_Y + BUILDUI_PANEL_H, 1);
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_CREATIVE, false, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2), 1);
    CHECK_EQ_INT(s_b.open, 0);
    /* Drawn: the tab shows shut, the panel open, neither under the picker. */
    memset(s_ref, 0, sizeof s_ref);
    memset(s_pic, 0, sizeof s_pic);
    buildui_draw_bgr8(s_pic, BW, BH, &s_b, GAMEMODE_CREATIVE, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic) != 0, 1);
    memcpy(s_ref, s_pic, sizeof s_pic);
    s_b.open = true;
    buildui_draw_bgr8(s_pic, BW, BH, &s_b, GAMEMODE_CREATIVE, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic) != 0, 1);
    memset(s_pic, 0, sizeof s_pic);
    buildui_draw_bgr8(s_pic, BW, BH, &s_b, GAMEMODE_CREATIVE, true);
    memset(s_ref, 0, sizeof s_ref);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
}

typedef struct {
    Settings settings;
    GameRules rules;
    Hotbar hotbar;
    Bag bag;
    Picker picker;
    Survival survival;
    Craft craft;
    Chest chest;
    Boxes boxes;
    BottomParts bp;
} Parts;

static void bt_bottom_wiring(void)
{
    static Parts p;

    settings_init(&p.settings);
    p.rules.mode = GAMEMODE_CREATIVE;
    p.rules.death = DEATH_KEEP_ITEMS;
    hotbar_init(&p.hotbar);
    bag_init(&p.bag);
    picker_init(&p.picker);
    survival_init(&p.survival, 64.0f);
    craft_init(&p.craft);
    chest_init(&p.chest);
    box_init(&p.boxes);
    p.bp = (BottomParts){ &p.settings, &p.rules, &p.hotbar, &p.bag, &p.picker, &p.survival,
                          s_atlas, &p.craft, &p.chest, &p.boxes, NULL, false, NULL, NULL, NULL, NULL };
    build_init(build_get());
    /* TOOLS opens; BLOCKS opens the picker and shuts TOOLS; TOOLS shuts the picker. */
    bottom_touch(&p.bp, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2);
    CHECK_EQ_INT(build_get()->open && !p.picker.open, 1);
    bottom_touch(&p.bp, BAG_TAB_X + 2, BAG_TAB_Y + 2);
    CHECK_EQ_INT(!build_get()->open && p.picker.open, 1);
    bottom_touch(&p.bp, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2); /* under the picker's page button */
    CHECK_EQ_INT(p.picker.open && !build_get()->open, 1);
    bottom_touch(&p.bp, BAG_TAB_X + 2, BAG_TAB_Y + 2);
    bottom_touch(&p.bp, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2);
    CHECK_EQ_INT(build_get()->open, 1);
    bottom_touch(&p.bp, BUILDUI_X0 + 2, BUILDUI_Y0 + 2); /* MARK A */
    CHECK_EQ_INT(build_get()->req, BREQ_MARK_A);
    /* A survival world: the tab does nothing. */
    build_init(build_get());
    p.rules.mode = GAMEMODE_SURVIVAL;
    bottom_touch(&p.bp, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2);
    CHECK_EQ_INT(build_get()->open, 0);
    build_init(build_get());
}

void test_buildtools_ui(void)
{
    blocktex_build(s_atlas);
    bt_panel();
    bt_bottom_wiring();
}
