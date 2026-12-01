#include <stdint.h>
#include <string.h>

#include "blocktex.h"
#include "bottom.h"
#include "compass.h"
#include "hud.h"
#include "test.h"

/* Row 7-05: the coordinates line, the facing letters, the dial and its
 * needle, and the "N" on the map tab. */

#define PI 3.14159265f
#define EIGHTH (PI / 4.0f)

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static unsigned char s_pic[320 * 240 * 3];
static MapTab s_map;
static Settings s_settings;
static GameRules s_rules;
static Hotbar s_hotbar;
static Bag s_bag;
static Picker s_picker;
static Survival s_survival;
static Craft s_craft;
static Chest s_chest;
static Boxes s_boxes;
static BottomParts s_bp;

static void parts_new(GameMode mode)
{
    settings_init(&s_settings);
    s_rules.mode = mode;
    s_rules.death = DEATH_NORMAL;
    hotbar_init(&s_hotbar);
    bag_init(&s_bag);
    picker_init(&s_picker);
    survival_init(&s_survival, 64.0f);
    craft_init(&s_craft);
    chest_init(&s_chest);
    box_init(&s_boxes);
    maptab_init(&s_map);
    s_bp.settings = &s_settings;
    s_bp.rules = &s_rules;
    s_bp.hotbar = &s_hotbar;
    s_bp.bag = &s_bag;
    s_bp.picker = &s_picker;
    s_bp.survival = &s_survival;
    s_bp.atlas = s_atlas;
    s_bp.craft = &s_craft;
    s_bp.chest = &s_chest;
    s_bp.boxes = &s_boxes;
    s_bp.map = &s_map;
}

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *q = s_pic + (x * 240 + (239 - y)) * 3;

    return q[0] == b && q[1] == g && q[2] == r;
}

static int is_red(int x, int y)
{
    return is_rgb(x, y, 220, 30, 30);
}

static void draw(void)
{
    bottom_draw_bgr8(s_pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
}

static void text_of(float x, float y, float z, const char *want)
{
    char out[COMPASS_TEXT_LEN];

    compass_text(x, y, z, out);
    CHECK_EQ_INT(strcmp(out, want), 0);
}

static void test_text(void)
{
    text_of(12.7f, 64.2f, -29.5f, "X 12  Y 64  Z -30");
    text_of(-0.5f, -0.5f, -0.5f, "X -1  Y -1  Z -1"); /* the floor, not a cut towards 0 */
    text_of(0.0f, 0.0f, 0.0f, "X 0  Y 0  Z 0");
    text_of(-1.0f, 5.99f, 0.01f, "X -1  Y 5  Z 0");
    text_of(-123.0f, 100.0f, 456.0f, "X -123  Y 100  Z 456");
    CHECK_EQ_INT(compass_floor(-0.0001f), -1);
    CHECK_EQ_INT(compass_floor(2.9999f), 2);
}

static void test_facing(void)
{
    int k;

    /* The 8 ways: north is yaw 0, more turns right (east, south, west). */
    for (k = 0; k < 8; k++)
        CHECK_EQ_INT(compass_facing((float)k * EIGHTH), k);
    CHECK_EQ_INT(strcmp(compass_facing_name(0), "N"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(1), "NE"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(2), "E"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(3), "SE"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(4), "S"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(5), "SW"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(6), "W"), 0);
    CHECK_EQ_INT(strcmp(compass_facing_name(7), "NW"), 0);
    /* Each boundary, a hair either side: the 22.5 degrees between two ways. */
    for (k = 0; k < 8; k++) {
        float edge = ((float)k + 0.5f) * EIGHTH;

        CHECK_EQ_INT(compass_facing(edge - 0.01f), k);
        CHECK_EQ_INT(compass_facing(edge + 0.01f), (k + 1) % 8);
    }
    /* Negative and big yaws wrap. */
    CHECK_EQ_INT(compass_facing(-0.01f), 0);
    CHECK_EQ_INT(compass_facing(-EIGHTH), 7);
    CHECK_EQ_INT(compass_facing(-2.0f * EIGHTH), 6);
    CHECK_EQ_INT(compass_facing(-0.5f * EIGHTH - 0.01f), 7);
    CHECK_EQ_INT(compass_facing(-0.5f * EIGHTH + 0.01f), 0);
    CHECK_EQ_INT(compass_facing(2.0f * PI), 0);
    CHECK_EQ_INT(compass_facing(2.0f * PI + 2.0f * EIGHTH), 2);
    CHECK_EQ_INT(compass_facing(-2.0f * PI - 2.0f * EIGHTH), 6);
    CHECK_EQ_INT(compass_facing(10.0f * PI), 0);
}

/* The needle's north end: up facing north; facing east (+X) north is on the
 * left; facing south it points down; facing west, right. */
static void test_needle(void)
{
    int dx, dy;

    compass_needle(0.0f, 40, &dx, &dy);
    CHECK_EQ_INT(dx, 0);
    CHECK_EQ_INT(dy, -40);
    compass_needle(PI / 2.0f, 40, &dx, &dy);
    CHECK_EQ_INT(dx, -40);
    CHECK_EQ_INT(dy, 0);
    compass_needle(PI, 40, &dx, &dy);
    CHECK_EQ_INT(dx, 0);
    CHECK_EQ_INT(dy, 40);
    compass_needle(1.5f * PI, 40, &dx, &dy);
    CHECK_EQ_INT(dx, 40);
    CHECK_EQ_INT(dy, 0);
    compass_needle(EIGHTH, 40, &dx, &dy); /* facing north-east: north is up-left */
    CHECK_EQ_INT(dx, -28);
    CHECK_EQ_INT(dy, -28);
    compass_needle(-EIGHTH, 40, &dx, &dy); /* facing north-west: north is up-right */
    CHECK_EQ_INT(dx, 28);
    CHECK_EQ_INT(dy, -28);
    compass_needle(0.0f, 20, &dx, &dy); /* the length is the length asked */
    CHECK_EQ_INT(dy, -20);
}

/* Is there any pixel in rows y0 .. y1 - 1 that is not the grass green? */
static int has_ink(int y0, int y1)
{
    int x, y;

    for (y = y0; y < y1; y++)
        for (x = 0; x < 320; x++)
            if (!is_rgb(x, y, 80, 150, 60))
                return 1;
    return 0;
}

/* Is there any white pixel in rows y0 .. y1 - 1? */
static int has_white(int y0, int y1)
{
    int x, y;

    for (y = y0; y < y1; y++)
        for (x = 0; x < 320; x++)
            if (is_rgb(x, y, 255, 255, 255))
                return 1;
    return 0;
}

static void test_draw(void)
{
    int tip_x = COMPASS_CX, tip_y = COMPASS_CY - COMPASS_NEEDLE;

    parts_new(GAMEMODE_SURVIVAL);
    maptab_follow(&s_map, 12.5f, -29.5f, 0.0f);
    maptab_height(&s_map, 64.0f);
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 1); /* facing north: the red end is up... */
    CHECK_EQ_INT(is_red(tip_x, COMPASS_CY + COMPASS_NEEDLE - 12), 0); /* ...not down */
    CHECK_EQ_INT(is_rgb(tip_x, COMPASS_CY + 15, 235, 235, 235), 1);   /* the white tail */
    CHECK_EQ_INT(is_rgb(COMPASS_CX, COMPASS_CY - COMPASS_R, 20, 50, 20), 1); /* the ring */
    CHECK_EQ_INT(is_rgb(COMPASS_CX - COMPASS_R, COMPASS_CY, 20, 50, 20), 1);
    CHECK_EQ_INT(has_white(COMPASS_COORD_Y, COMPASS_COORD_Y + 14), 1); /* the text */
    /* Nothing over the hearts and food (y 46 .. 60), the experience under them (sto-) or the hotbar (its frame from 199). */
    CHECK_EQ_INT(has_ink(HUD_XP_TEXT_Y + 7, COMPASS_COORD_Y), 0);
    CHECK_EQ_INT(has_ink(COMPASS_CY + COMPASS_R + 2, HOTBAR_Y0 - 3), 0);
    /* Facing east: north is on the left. */
    maptab_follow(&s_map, 12.5f, -29.5f, PI / 2.0f);
    draw();
    CHECK_EQ_INT(is_red(COMPASS_CX - COMPASS_NEEDLE, COMPASS_CY), 1);
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    CHECK_EQ_INT(is_rgb(COMPASS_CX + 15, COMPASS_CY, 235, 235, 235), 1);
    /* Creative has no hearts: the same dial. */
    parts_new(GAMEMODE_CREATIVE);
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 1);
}

/* It redraws with the player: moving changes the digits, turning the needle. */
static void test_follows(void)
{
    static unsigned char first[320 * 240 * 3];

    parts_new(GAMEMODE_SURVIVAL);
    maptab_follow(&s_map, 1.5f, 1.5f, 0.0f);
    draw();
    memcpy(first, s_pic, sizeof first);
    maptab_follow(&s_map, 2.5f, 1.5f, 0.0f); /* one block east: X changes */
    draw();
    CHECK_EQ_INT(memcmp(first, s_pic, sizeof first) != 0, 1);
    maptab_follow(&s_map, 1.5f, 2.5f, 0.0f); /* one block south: Z changes */
    draw();
    CHECK_EQ_INT(memcmp(first, s_pic, sizeof first) != 0, 1);
    maptab_follow(&s_map, 1.5f, 1.5f, 0.0f);
    maptab_height(&s_map, 3.0f); /* a block up: Y changes */
    draw();
    CHECK_EQ_INT(memcmp(first, s_pic, sizeof first) != 0, 1);
    maptab_height(&s_map, 0.0f);
    draw();
    CHECK_EQ_INT(memcmp(first, s_pic, sizeof first), 0); /* back: as it was */
    maptab_follow(&s_map, 1.5f, 1.5f, EIGHTH * 3.0f); /* turned: the needle moves */
    draw();
    CHECK_EQ_INT(is_red(COMPASS_CX, COMPASS_CY - COMPASS_NEEDLE), 0);
}

/* Only with nothing open on the bottom screen. */
static void test_only_when_clear(void)
{
    int tip_x = COMPASS_CX, tip_y = COMPASS_CY - COMPASS_NEEDLE;

    parts_new(GAMEMODE_SURVIVAL);
    s_map.open = true;
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_SURVIVAL);
    s_bag.open = true;
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_SURVIVAL);
    s_craft.open = true;
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(chest_open(&s_chest, &s_boxes, 1, 2, 3), 1);
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_CREATIVE);
    s_picker.open = true;
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_SURVIVAL);
    s_settings.open = true;
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_SURVIVAL);
    s_survival.health = 0;
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
    parts_new(GAMEMODE_SURVIVAL);
    s_bp.map = NULL; /* no map given: no player to show */
    draw();
    CHECK_EQ_INT(is_red(tip_x, tip_y), 0);
}

/* The "N" at the top-centre of the open map: its first row's left stroke
 * white (scale 2: 2 by 2 pixels from (MAP_N_X, MAP_N_Y)), inside the panel. */
static void test_map_n(void)
{
    parts_new(GAMEMODE_SURVIVAL);
    draw();
    CHECK_EQ_INT(is_rgb(155, 68, 255, 255, 255), 0); /* closed: nothing */
    s_map.open = true;
    draw();
    CHECK_EQ_INT(is_rgb(155, 68, 255, 255, 255), 1);
    CHECK_EQ_INT(is_rgb(155, 81, 255, 255, 255), 1); /* the N's foot, 7 rows of 2 */
    CHECK_EQ_INT(is_rgb(164, 68, 255, 255, 255), 1); /* its right stroke */
    CHECK_EQ_INT(is_rgb(153, 68, 255, 255, 255), 0); /* nothing left of it */
    CHECK_EQ_INT(is_rgb(166, 68, 255, 255, 255), 0);
    CHECK_EQ_INT(MAP_N_X > MAP_PANEL_X && MAP_N_X + 10 < MAP_PANEL_X + MAP_PANEL_W, 1);
    CHECK_EQ_INT(MAP_N_X + 5, MAP_PANEL_X + MAP_PANEL_W / 2); /* centred: its middle at x 160 */
    CHECK_EQ_INT(MAP_N_Y >= MAP_PANEL_Y && MAP_N_Y + 14 <= MAP_PANEL_Y + MAP_PANEL_H, 1);
}

void test_compass(void)
{
    test_text();
    test_facing();
    test_needle();
    test_draw();
    test_follows();
    test_only_when_clear();
    test_map_n();
}
