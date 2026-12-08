#include <stdint.h>
#include <string.h>

#include "blocktex.h"
#include "bottom.h"
#include "bottom_dirty.h"
#include "buildui.h"
#include "font.h"
#include "infopanel.h"
#include "sky.h"
#include "test.h"

/* FEAT-5: the bottom screen's info panel (infopanel.h). */

#define BW 320
#define BH 240

static unsigned char s_a[BW * BH * 3], s_b[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static Settings s_settings;
static GameRules s_rules;
static Hotbar s_hotbar;
static Bag s_bag;
static Picker s_picker;
static Survival s_survival;
static Craft s_craft;
static Chest s_chest;
static Boxes s_boxes;
static MapTab s_map;
static float s_day;

static BottomParts parts(void)
{
    settings_init(&s_settings);
    s_rules.mode = GAMEMODE_SURVIVAL;
    s_rules.death = DEATH_NORMAL;
    hotbar_init(&s_hotbar);
    bag_init(&s_bag);
    picker_init(&s_picker);
    survival_init(&s_survival, 64.0f);
    craft_init(&s_craft);
    chest_init(&s_chest);
    box_init(&s_boxes);
    maptab_init(&s_map);
    build_get()->open = false; /* another test's TOOLS left open */
    return (BottomParts){ &s_settings, &s_rules, &s_hotbar, &s_bag, &s_picker, &s_survival, s_atlas, &s_craft,
                          &s_chest, &s_boxes, &s_map, false, NULL, NULL, NULL, &s_day };
}

static void test_periods(void)
{
    static const struct { float day; int period; } T[] = {
        { 0.0f, INFO_DAWN },     /* 06:00, sunrise */
        { 0.0417f, INFO_MORNING }, /* 07:00 */
        { 0.25f, INFO_NOON },    /* 12:00 */
        { 0.3f, INFO_AFTERNOON }, /* 13:12 */
        { 0.5f, INFO_DUSK },     /* 18:00, sunset */
        { 0.5410f, INFO_DUSK },  /* 18:59 */
        { 0.5417f, INFO_NIGHT }, /* 19:00 */
        { 0.75f, INFO_NIGHT },   /* 00:00 */
        { 0.957f, INFO_NIGHT },  /* 04:58 */
        { 0.959f, INFO_DAWN },   /* 05:00 */
        { 3.25f, INFO_NOON },    /* the moon's day is not read */
    };
    int i;

    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++)
        CHECK_EQ_INT(infopanel_period(T[i].day), T[i].period);
    CHECK_EQ_INT(strcmp(infopanel_moon_name(sky_moon_phase(0.5f)), "FULL MOON"), 0);
    CHECK_EQ_INT(strcmp(infopanel_moon_name(sky_moon_phase(4.5f)), "NEW MOON"), 0);
    CHECK_EQ_INT(strcmp(infopanel_moon_name(SKY_MOON_DAYS), ""), 0);
    CHECK_EQ_INT(strcmp(infopanel_period_name(INFO_PERIODS), ""), 0);
    for (i = 0; i < SKY_MOON_DAYS; i++) /* each fits its box */
        CHECK_EQ_INT(font_text_width(infopanel_moon_name(i), 1) <= INFOPANEL_W, 1);
    for (i = 0; i < INFO_PERIODS; i++)
        CHECK_EQ_INT(font_text_width(infopanel_period_name(i), 1) <= INFOPANEL_W, 1);
}

/* Pixels that differ between s_a and s_b: inside the panel's box, outside it. */
static void diff(int *in, int *out)
{
    int x, y;

    *in = *out = 0;
    for (x = 0; x < BW; x++)
        for (y = 0; y < BH; y++) {
            int k = (x * BH + (BH - 1 - y)) * 3, d = memcmp(&s_a[k], &s_b[k], 3) != 0;
            bool box = x >= INFOPANEL_X1 - INFOPANEL_W && x < INFOPANEL_X1 && y >= INFOPANEL_Y &&
                       y < INFOPANEL_Y + INFOPANEL_HT;

            *in += d && box;
            *out += d && !box;
        }
}

/* On the plain bottom screen, only in its box; not with the map up or the bag open. */
static void test_shown(void)
{
    BottomParts bp = parts(), none;
    int in, out;

    s_day = 0.5f;
    none = bp;
    none.daytime = NULL;
    bottom_draw_bgr8(s_a, BW, BH, &none, SAVEUI_NONE, 30);
    bottom_draw_bgr8(s_b, BW, BH, &bp, SAVEUI_NONE, 30);
    diff(&in, &out);
    CHECK_EQ_INT(in > 40, 1);
    CHECK_EQ_INT(out, 0);
    s_map.open = true;
    bottom_draw_bgr8(s_a, BW, BH, &none, SAVEUI_NONE, 30);
    bottom_draw_bgr8(s_b, BW, BH, &bp, SAVEUI_NONE, 30);
    diff(&in, &out);
    CHECK_EQ_INT(in + out, 0);
    s_map.open = false;
    s_bag.open = true;
    bottom_draw_bgr8(s_a, BW, BH, &none, SAVEUI_NONE, 30);
    bottom_draw_bgr8(s_b, BW, BH, &bp, SAVEUI_NONE, 30);
    diff(&in, &out);
    CHECK_EQ_INT(in + out, 0);
}

/* OPT-7: the bottom screen is drawn again when the words change, not each minute. */
static void test_key(void)
{
    BottomParts bp = parts();
    bool always;
    uint32_t noon, later, dusk, dusk2;

    s_day = 0.25f;
    noon = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    s_day = 0.26f;
    later = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    s_day = 0.5f;
    dusk = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    s_day = 1.5f; /* the next day's moon */
    dusk2 = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    CHECK_EQ_INT(noon == later, 1);
    CHECK_EQ_INT(noon != dusk, 1);
    CHECK_EQ_INT(dusk != dusk2, 1);
}

void test_infopanel(void)
{
    test_periods();
    test_shown();
    test_key();
}
