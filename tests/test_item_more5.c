#include <string.h>

#include "blocktex.h"
#include "bottom.h"
#include "bottom_dirty.h"
#include "buildui.h"
#include "item.h"
#include "item_clock.h"
#include "item_more.h"
#include "netchat.h"
#include "test.h"
#include "test_item_more.h"

/* The v0.4.0 item picks, the clock: ITM-3. The compass item (ITM-4) is not
 * built: the bottom screen's compass is always there already (compass.h), and
 * the game has no world spawn for a needle to point at. */

#define BW 320
#define BH 240
#define DAY(h, m) (((float)((h) * 60 + (m)) - 360.0f + 0.5f) / 1440.0f) /* the daytime of h:m (centre of its minute) */

static unsigned char s_buf[BW * BH * 3], s_buf2[BW * BH * 3];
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

static BottomParts parts(int held)
{
    settings_init(&s_settings);
    s_rules.mode = GAMEMODE_SURVIVAL;
    s_rules.death = DEATH_NORMAL;
    hotbar_init(&s_hotbar);
    s_hotbar.chosen = 0;
    s_hotbar.block[0] = (uint16_t)held;
    s_hotbar.count[0] = 1;
    bag_init(&s_bag);
    picker_init(&s_picker);
    survival_init(&s_survival, 64.0f);
    craft_init(&s_craft);
    chest_init(&s_chest);
    box_init(&s_boxes);
    maptab_init(&s_map);
    maptab_follow(&s_map, 10.5f, -20.5f, 0.3f);
    maptab_height(&s_map, 70.0f);
    return (BottomParts){ &s_settings, &s_rules, &s_hotbar, &s_bag, &s_picker, &s_survival,
                          s_atlas, &s_craft, &s_chest, &s_boxes, &s_map, false, NULL, NULL, NULL, &s_day };
}

/* The colour of the pixel at (x, y) of a BGR8 picture, as r, g, b. */
static void px(const unsigned char *buf, int x, int y, int c[3])
{
    const unsigned char *p = buf + (x * BH + (BH - 1 - y)) * 3;

    c[0] = p[2];
    c[1] = p[1];
    c[2] = p[0];
}

static int is(const unsigned char *buf, int x, int y, int r, int g, int b)
{
    int c[3];

    px(buf, x, y, c);
    return c[0] == r && c[1] == g && c[2] == b;
}

static void the_time(void)
{
    char t[CLOCK_TEXT_LEN];
    int hx, hy, mx, my;

    CHECK_EQ_INT(clock_minute(0.0f), 360); /* sunrise: six o'clock */
    CHECK_EQ_INT(clock_minute(0.25f), 720);
    CHECK_EQ_INT(clock_minute(0.5f), 1080);
    CHECK_EQ_INT(clock_minute(0.75f), 0);
    CHECK_EQ_INT(clock_minute(3.25f), 720); /* the moon's day count is not read */
    clock_text(DAY(6, 5), t);
    CHECK_EQ_INT(strcmp(t, "06:05"), 0);
    clock_text(DAY(12, 30), t);
    CHECK_EQ_INT(strcmp(t, "12:30"), 0);
    clock_text(DAY(23, 59), t);
    CHECK_EQ_INT(strcmp(t, "23:59"), 0);
    clock_text(0.75f + 0.001f, t);
    CHECK_EQ_INT(strcmp(t, "00:01"), 0);
    clock_hands(3 * 60, &hx, &hy, &mx, &my); /* 03:00: the hour hand right, the minute up */
    CHECK_EQ_INT(hx, CLOCK_HOUR);
    CHECK_EQ_INT(hy, 0);
    CHECK_EQ_INT(mx, 0);
    CHECK_EQ_INT(my, -CLOCK_MIN);
    clock_hands(6 * 60, &hx, &hy, &mx, &my); /* 06:00: the hour hand down */
    CHECK_EQ_INT(hx, 0);
    CHECK_EQ_INT(hy, CLOCK_HOUR);
    clock_hands(18 * 60 + 30, &hx, &hy, &mx, &my); /* 18:30: the hour hand a little past down, the minute down */
    CHECK_EQ_INT(hx < 0 && hy > 0, 1);
    CHECK_EQ_INT(mx, 0);
    CHECK_EQ_INT(my, CLOCK_MIN);
}

static void the_item(void)
{
    int g[9], n, x, y, gold = 0, rgb[3];

    CHECK_EQ_INT(ITEM_CLOCK, 630);
    CHECK_EQ_INT(item_tile(ITEM_CLOCK), TILE_CLOCK);
    CHECK_EQ_INT(im_tile_solid(TILE_CLOCK) > 120, 1);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(TILE_CLOCK, x, y, rgb);
            gold += rgb[0] > 200 && rgb[1] > 150 && rgb[2] < 60; /* the gold rim */
        }
    CHECK_EQ_INT(gold > 12, 1);
    CHECK_EQ_INT(im_listed(ITEM_CLOCK), 1);
    CHECK_EQ_INT(item_count_max(ITEM_CLOCK), STACK_MAX);
    memset(g, 0, sizeof g); /* four gold ingots round an iron one */
    g[1] = g[3] = g[5] = g[7] = ITEM_GOLD_INGOT;
    g[4] = ITEM_IRON_INGOT;
    CHECK_EQ_INT(im_makes(g, &n), ITEM_CLOCK);
    CHECK_EQ_INT(n, 1);
    g[4] = ITEM_GOLD_INGOT; /* not with gold in the middle */
    CHECK_EQ_INT(im_makes(g, &n) == ITEM_CLOCK, 0);
}

static void on_screen(void)
{
    BottomParts bp;
    bool always;
    uint32_t k1, k2;

    s_day = DAY(3, 0) + 0.0f; /* 03:00 */
    bp = parts(ITEM_CLOCK);
    bottom_draw_bgr8(s_buf, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(is(s_buf, CLOCK_CX + 12, CLOCK_CY, 40, 40, 40), 1);        /* the hour hand, pointing right */
    CHECK_EQ_INT(is(s_buf, CLOCK_CX, CLOCK_CY - 25, 200, 30, 30), 1);       /* the minute hand, up */
    CHECK_EQ_INT(is(s_buf, CLOCK_CX - 25, CLOCK_CY, 240, 232, 200), 1);     /* the face */
    CHECK_EQ_INT(is(s_buf, CLOCK_CX, CLOCK_CY + CLOCK_R - 1, 220, 160, 20), 1); /* the ring */
    s_day = DAY(6, 0); /* 06:00: the hour hand moves down, off the right */
    bp = parts(ITEM_CLOCK);
    bottom_draw_bgr8(s_buf2, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(is(s_buf2, CLOCK_CX + 12, CLOCK_CY, 40, 40, 40), 0);
    CHECK_EQ_INT(is(s_buf2, CLOCK_CX, CLOCK_CY + 12, 40, 40, 40), 1);
    /* Not held (a stone there), or no time given, or the bag open: no clock. */
    bp = parts(BLOCK_STONE);
    bottom_draw_bgr8(s_buf2, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(is(s_buf2, CLOCK_CX, CLOCK_CY + CLOCK_R - 1, 220, 160, 20), 0);
    s_hotbar.block[1] = ITEM_CLOCK; /* one in another slot is not in hand */
    s_hotbar.count[1] = 1;
    bottom_draw_bgr8(s_buf2, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(is(s_buf2, CLOCK_CX, CLOCK_CY + CLOCK_R - 1, 220, 160, 20), 0);
    bp = parts(ITEM_CLOCK);
    bp.daytime = NULL;
    bottom_draw_bgr8(s_buf2, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(is(s_buf2, CLOCK_CX, CLOCK_CY + CLOCK_R - 1, 220, 160, 20), 0);
    bp = parts(ITEM_CLOCK);
    s_bag.open = true;
    bottom_draw_bgr8(s_buf2, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(is(s_buf2, CLOCK_CX, CLOCK_CY + CLOCK_R - 1, 220, 160, 20), 0);
    /* The key (OPT-7): a held clock's minute is in it, nothing else's is. */
    s_day = DAY(3, 0);
    bp = parts(ITEM_CLOCK);
    k1 = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    s_day = DAY(3, 1);
    k2 = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    CHECK_EQ_INT(k1 != k2, 1);
    s_day = DAY(3, 0);
    k2 = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    CHECK_EQ_INT(k1, k2);
    bp = parts(BLOCK_STONE);
    k1 = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    s_day = DAY(3, 1);
    k2 = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    CHECK_EQ_INT(k1, k2);
}

void test_item_more5(void)
{
    the_time();
    the_item();
    on_screen();
}
