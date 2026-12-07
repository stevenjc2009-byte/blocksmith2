#include <string.h>

#include "blocktex.h"
#include "bottom_dirty.h"
#include "buildui.h"
#include "netchat.h"
#include "test.h"

/* OPT-7 (12-02): the bottom screen drawn only when it changed
 * (bottom_dirty.h). The key is checked against the real picture
 * (bottom_draw_bgr8()): after each of many small changes, a picture that
 * changed always has a new key, and changes nothing shows (the hunger
 * clock, a step within a block) keep the key. Then the stepper: which
 * frames draw. */

#define BW 320
#define BH 240

static unsigned char s_was[BW * BH * 3], s_now[BW * BH * 3];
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
static ChatLog s_chat;
static NetClient s_nc;
static uint32_t s_rng = 99u;

static int rnd(int n)
{
    s_rng = s_rng * 1664525u + 1013904223u;
    return (int)((s_rng >> 8) % (uint32_t)n);
}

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
    maptab_follow(&s_map, 10.5f, -20.5f, 0.3f);
    maptab_height(&s_map, 70.0f);
    memset(&s_nc, 0, sizeof s_nc);
    netchat_init(&s_chat);
    return (BottomParts){ &s_settings, &s_rules, &s_hotbar, &s_bag, &s_picker, &s_survival,
                          s_atlas, &s_craft, &s_chest, &s_boxes, &s_map, false, NULL, &s_chat, NULL, NULL };
}

/* One small change, picked by k: visible or not. */
static void change(BottomParts *bp, int k, SaveUiMessage *msg, int *fps)
{
    switch (k) {
    case 0: s_survival.health = rnd(SURVIVAL_MAX) + 1; break;
    case 1: s_survival.food = rnd(SURVIVAL_MAX + 1); break;
    case 2: s_survival.xp_points = rnd(5); break;
    case 3: s_survival.xp_level = rnd(4); break;
    case 4: s_hotbar.chosen = rnd(HOTBAR_SLOTS); break;
    case 5: s_hotbar.count[rnd(HOTBAR_SLOTS)] = rnd(70); break;
    case 6: s_hotbar.block[rnd(HOTBAR_SLOTS)] = rnd(8); break;
    case 7: s_map.x += 0.1f * (float)(rnd(21) - 10); break;
    case 8: s_map.z += 0.1f * (float)(rnd(21) - 10); break;
    case 9: s_map.y += 0.25f * (float)(rnd(9) - 4); break;
    case 10: s_map.yaw += 0.01f * (float)(rnd(41) - 20); break;
    case 11: netchat_add(&s_chat, &s_nc, NET_FROM_SERVER, rnd(2) ? "HI" : "HELLO THERE"); break;
    case 12: netchat_step(&s_chat, 3.0f); break;
    case 13: *msg = (SaveUiMessage)rnd(3); break;
    case 14: s_settings.fps = !s_settings.fps; break;
    case 15: *fps = rnd(61); break;
    case 16: bp->online = !bp->online; break;
    case 17: s_rules.mode = rnd(2) ? GAMEMODE_CREATIVE : GAMEMODE_SURVIVAL; break;
    case 18: s_survival.hunger += 0.37f; s_survival.tick += 0.11f; break; /* not shown */
    default: s_survival.top += 1.0f; break;                             /* not shown */
    }
}

/* Many changes: whenever the picture changed, so did the key. */
static void key_follows_picture(void)
{
    BottomParts bp = parts();
    SaveUiMessage msg = SAVEUI_NONE;
    int t, k, fps = 30, missed = 0, kept = 0, plain = 0;
    bool always;
    uint32_t was, now;

    was = bottom_key(&bp, msg, fps, &always);
    bottom_draw_bgr8(s_was, BW, BH, &bp, msg, fps);
    for (t = 0; t < 600; t++) {
        change(&bp, k = rnd(20), &msg, &fps);
        now = bottom_key(&bp, msg, fps, &always);
        bottom_draw_bgr8(s_now, BW, BH, &bp, msg, fps);
        plain += !always;
        if (memcmp(s_now, s_was, sizeof s_now) != 0 && now == was)
            missed++;
        if (k >= 18) /* a change that does not show */
            kept += now == was;
        memcpy(s_was, s_now, sizeof s_now);
        was = now;
    }
    CHECK_EQ_INT(missed, 0);
    CHECK_EQ_INT(plain, 600); /* nothing open: never "always" */
    CHECK_EQ_INT(kept > 30, 1); /* hidden changes keep the key */
}

/* PERF-1: the stats line under the counter changes the key when its numbers
 * change (once a second), and the picture with it; with SHOW FPS off, or no
 * stats, it does not. */
static void stats_line(void)
{
    BottomParts bp = parts();
    FpsStats st = { 40, 50, 9, 40, 0, 0 };
    bool always;
    uint32_t a, b;

    bp.fps_stats = &st;
    s_settings.fps = true;
    a = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    bottom_draw_bgr8(s_was, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(bottom_key(&bp, SAVEUI_NONE, 30, &always), a);
    st.chunks = 41;
    b = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    bottom_draw_bgr8(s_now, BW, BH, &bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(a != b, 1);
    CHECK_EQ_INT(memcmp(s_was, s_now, sizeof s_now) != 0, 1);
    a = b;
    st.worst_ms = 66;
    CHECK_EQ_INT(bottom_key(&bp, SAVEUI_NONE, 30, &always) != a, 1);
    s_settings.fps = false; /* not shown: not in the key */
    a = bottom_key(&bp, SAVEUI_NONE, 30, &always);
    st.free_mb = 3;
    CHECK_EQ_INT(bottom_key(&bp, SAVEUI_NONE, 30, &always), a);
}

/* What is open: drawn every frame. */
static void always_open(void)
{
    BottomParts bp = parts();
    bool always;

    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 0);
    s_bag.open = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_bag.open = false;
    s_craft.open = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_craft.open = false;
    s_map.open = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_map.open = false;
    s_settings.open = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_settings.open = false;
    s_settings.photo.on = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_settings.photo.on = false;
    s_survival.health = 0; /* dead */
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_survival.health = SURVIVAL_MAX;
    s_rules.mode = GAMEMODE_CREATIVE;
    s_picker.open = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    s_picker.open = false;
    build_get()->open = true;
    bottom_key(&bp, SAVEUI_NONE, 0, &always);
    CHECK_EQ_INT(always, 1);
    build_get()->open = false;
}

/* frames: n steps with (key, always); out[i] 1 where drawn. */
static void steps(BottomDirty *d, int n, uint32_t key, bool always, int out[])
{
    int i;

    for (i = 0; i < n; i++)
        out[i] = bottom_dirty_step(d, key, always);
}

static void stepper(void)
{
    BottomDirty d;
    int f[BOTTOM_DIRTY_REFRESH + 4], i, sum;

    bottom_dirty_init(&d);
    steps(&d, 3, 5u, false, f); /* nothing known: both pictures, then still */
    CHECK_EQ_INT(f[0] + 2 * f[1] + 4 * f[2], 3);
    steps(&d, 3, 5u, false, f);
    CHECK_EQ_INT(f[0] + f[1] + f[2], 0);
    steps(&d, 3, 6u, false, f); /* a change: both pictures */
    CHECK_EQ_INT(f[0] + 2 * f[1] + 4 * f[2], 3);
    steps(&d, 4, 6u, true, f); /* always: every frame */
    CHECK_EQ_INT(f[0] + f[1] + f[2] + f[3], 4);
    steps(&d, 3, 6u, false, f); /* and the plain screen after, same key: both */
    CHECK_EQ_INT(f[0] + 2 * f[1] + 4 * f[2], 3);
    bottom_dirty_force(&d); /* after a pause: both */
    steps(&d, 3, 6u, false, f);
    CHECK_EQ_INT(f[0] + 2 * f[1] + 4 * f[2], 3);
    /* Still: drawn again (twice) once every BOTTOM_DIRTY_REFRESH frames. */
    steps(&d, BOTTOM_DIRTY_REFRESH + 4, 6u, false, f);
    for (i = sum = 0; i < BOTTOM_DIRTY_REFRESH + 4; i++)
        sum += f[i];
    CHECK_EQ_INT(sum, 2);
    /* the 30th frame after the last drawn, and the one after */
    CHECK_EQ_INT(f[BOTTOM_DIRTY_REFRESH - 3], 0);
    CHECK_EQ_INT(f[BOTTOM_DIRTY_REFRESH - 2] + f[BOTTOM_DIRTY_REFRESH - 1], 2);
}

void test_bottom_dirty(void)
{
    key_follows_picture();
    stats_line();
    always_open();
    stepper();
}
