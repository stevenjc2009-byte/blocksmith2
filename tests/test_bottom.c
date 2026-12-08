#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "deathui.h"
#include "fps.h"
#include "framebuffer.h"
#include "hud.h"
#include "test.h"
#include "buildui.h"

/* Row 5-04: the bottom screen while playing, moved out of main.c: what a
 * tap does and what it shows, alive and dead, survival and creative. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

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

static void parts_new(Parts *p, GameMode mode, DeathRule death)
{
    settings_init(&p->settings);
    p->rules.mode = mode;
    p->rules.death = death;
    hotbar_init(&p->hotbar);
    bag_init(&p->bag);
    picker_init(&p->picker);
    survival_init(&p->survival, 64.0f);
    p->bp.settings = &p->settings;
    p->bp.rules = &p->rules;
    p->bp.hotbar = &p->hotbar;
    p->bp.bag = &p->bag;
    p->bp.picker = &p->picker;
    p->bp.survival = &p->survival;
    p->bp.atlas = s_atlas;
    craft_init(&p->craft);
    p->bp.craft = &p->craft;
    chest_init(&p->chest);
    box_init(&p->boxes);
    p->bp.chest = &p->chest;
    p->bp.boxes = &p->boxes;
    p->bp.map = NULL; /* row 7-04: no map here */
    p->bp.online = false;
    p->bp.fps_stats = NULL;
}

static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
static int hy(void) { return HOTBAR_Y0 + P / 2; }
#define TAB_X (BAG_TAB_X + BAG_TAB_W / 2)
#define TAB_Y (BAG_TAB_Y + BAG_TAB_H / 2)
#define SAVE_X (SAVEUI_X + SAVEUI_WIDTH / 2)
#define SAVE_Y (SAVEUI_Y + SAVEUI_HEIGHT / 2)
#define RESPAWN_X (DEATHUI_BUTTON_X + DEATHUI_BUTTON_W / 2)
#define RESPAWN_Y (DEATHUI_BUTTON_Y + DEATHUI_BUTTON_H / 2)
#define CRAFT_TX (CRAFT_TAB_X + CRAFT_TAB_W / 2)
#define CRAFT_TY (CRAFT_TAB_Y + CRAFT_TAB_H / 2)

static void test_dead(void)
{
    Parts p;

    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    CHECK_EQ_INT(bottom_dead(&p.bp), 0);
    p.survival.health = 1;
    CHECK_EQ_INT(bottom_dead(&p.bp), 0);
    p.survival.health = 0;
    CHECK_EQ_INT(bottom_dead(&p.bp), 1);
    /* Creative is never dead, whatever the number says. */
    parts_new(&p, GAMEMODE_CREATIVE, DEATH_NORMAL);
    p.survival.health = 0;
    CHECK_EQ_INT(bottom_dead(&p.bp), 0);
}

static void test_touch(void)
{
    Parts p;

    /* Alive, survival: SAVE, the bag's tab, a hotbar slot. */
    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_SAVE);
    CHECK_EQ_INT(bottom_touch(&p.bp, hx(3), hy()), BOTTOM_NONE);
    CHECK_EQ_INT(p.hotbar.chosen, 3);
    CHECK_EQ_INT(bottom_touch(&p.bp, TAB_X, TAB_Y), BOTTOM_NONE);
    CHECK_EQ_INT(p.bag.open, 1);
    CHECK_EQ_INT(p.picker.open, 0);
    /* The RESPAWN button's place does nothing while alive. */
    CHECK_EQ_INT(bottom_touch(&p.bp, RESPAWN_X, RESPAWN_Y) == BOTTOM_RESPAWN, 0);
    /* Creative: the tab is the picker's. */
    parts_new(&p, GAMEMODE_CREATIVE, DEATH_NORMAL);
    CHECK_EQ_INT(bottom_touch(&p.bp, TAB_X, TAB_Y), BOTTOM_NONE);
    CHECK_EQ_INT(p.picker.open, 1);
    CHECK_EQ_INT(p.bag.open, 0);
    CHECK_EQ_INT(bottom_touch(&p.bp, TAB_X, TAB_Y), BOTTOM_NONE); /* shut again */
    CHECK_EQ_INT(bottom_touch(&p.bp, hx(2), hy()), BOTTOM_NONE);
    CHECK_EQ_INT(p.hotbar.chosen, 2);
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_SAVE);
    /* Dead under NORMAL: RESPAWN; SAVE, the tab and the hotbar do nothing. */
    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    p.survival.health = 0;
    CHECK_EQ_INT(bottom_touch(&p.bp, RESPAWN_X, RESPAWN_Y), BOTTOM_RESPAWN);
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_NONE);
    CHECK_EQ_INT(bottom_touch(&p.bp, TAB_X, TAB_Y), BOTTOM_NONE);
    CHECK_EQ_INT(p.bag.open, 0);
    CHECK_EQ_INT(bottom_touch(&p.bp, hx(6), hy()), BOTTOM_NONE);
    CHECK_EQ_INT(p.hotbar.chosen, 0);
    /* KEEP ITEMS: RESPAWN too. ONE CHANCE: nothing at all. */
    p.rules.death = DEATH_KEEP_ITEMS;
    CHECK_EQ_INT(bottom_touch(&p.bp, RESPAWN_X, RESPAWN_Y), BOTTOM_RESPAWN);
    p.rules.death = DEATH_ONE_CHANCE;
    CHECK_EQ_INT(bottom_touch(&p.bp, RESPAWN_X, RESPAWN_Y), BOTTOM_NONE);
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_NONE);
}

/* Row 5-06: CRAFT and the bag, and a drag through bottom_input(). */
static void test_craft_routes(void)
{
    Parts p;
    int cx = CRAFT_X0 + P + P / 2, cy = CRAFT_Y0 + P + P / 2; /* the middle slot */

    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    p.hotbar.block[5] = BLOCK_LOG;
    p.hotbar.count[5] = 2;
    /* The bag open, then CRAFT: the grid opens, the bag shuts. */
    bottom_touch(&p.bp, TAB_X, TAB_Y);
    p.bag.held = 3;
    CHECK_EQ_INT(bottom_touch(&p.bp, CRAFT_TX, CRAFT_TY), BOTTOM_NONE);
    CHECK_EQ_INT(p.craft.open && !p.bag.open && p.bag.held == BAG_NONE, 1);
    /* A drag from hotbar slot 5 to the middle slot puts one log there. */
    CHECK_EQ_INT(bottom_input(&p.bp, true, true, hx(5), hy()), BOTTOM_NONE);
    bottom_input(&p.bp, false, true, cx, cy);
    bottom_input(&p.bp, false, false, 0, 0); /* let go: the 3DS reads (0, 0) */
    CHECK_EQ_INT(p.craft.cell[4] == BLOCK_LOG && p.craft.count[4] == 1, 1);
    CHECK_EQ_INT(p.hotbar.count[5], 1);
    CHECK_EQ_INT(p.hotbar.chosen, 0); /* the drag chose nothing */
    /* While open, a tap on a hotbar slot is the grid's: chosen on let go. */
    bottom_input(&p.bp, true, true, hx(2), hy());
    CHECK_EQ_INT(p.hotbar.chosen, 0);
    bottom_input(&p.bp, false, false, 0, 0);
    CHECK_EQ_INT(p.hotbar.chosen, 2);
    /* BAG shuts the grid, giving the log back, and opens the bag. */
    CHECK_EQ_INT(bottom_touch(&p.bp, TAB_X, TAB_Y), BOTTOM_NONE);
    CHECK_EQ_INT(!p.craft.open && p.bag.open, 1);
    CHECK_EQ_INT(p.craft.cell[4] == BLOCK_AIR && p.hotbar.count[5] == 2, 1);
    /* SAVE still saves with the grid open. */
    bottom_touch(&p.bp, CRAFT_TX, CRAFT_TY);
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_SAVE);
    CHECK_EQ_INT(p.craft.open, 1);
    /* Dead mid-drag: the drag is dropped, nothing put. */
    bottom_input(&p.bp, true, true, hx(5), hy());
    bottom_input(&p.bp, false, true, cx, cy);
    p.survival.health = 0;
    CHECK_EQ_INT(bottom_input(&p.bp, false, false, 0, 0), BOTTOM_NONE);
    CHECK_EQ_INT(p.craft.drag, CRAFT_NONE);
    CHECK_EQ_INT(p.craft.cell[4], BLOCK_AIR);
    CHECK_EQ_INT(bottom_input(&p.bp, true, true, RESPAWN_X, RESPAWN_Y), BOTTOM_RESPAWN);
    /* Creative: no CRAFT; its place is plain grass. */
    parts_new(&p, GAMEMODE_CREATIVE, DEATH_NORMAL);
    bottom_input(&p.bp, true, true, CRAFT_TX, CRAFT_TY);
    CHECK_EQ_INT(p.craft.open, 0);
}

static int unlike(void)
{
    int i, n = 0;

    for (i = 0; i < BW * BH; i++)
        n += memcmp(s_pic + 3 * i, s_ref + 3 * i, 3) != 0;
    return n;
}

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

static void draw(const Parts *p, SaveUiMessage msg, int fps)
{
    memset(s_pic, 7, sizeof s_pic);
    bottom_draw_bgr8(s_pic, BW, BH, &p->bp, msg, fps);
}

static void test_draw(void)
{
    Parts p;

    blocktex_build(s_atlas);
    /* Survival, alive: green, hotbar, hearts and food, bag, SAVE, frames. */
    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    p.survival.health = 13;
    p.survival.food = 6;
    p.bag.open = true;
    draw(&p, SAVEUI_SAVED, 29);
    fb_fill_bgr8(s_ref, BW * BH, 80, 150, 60);
    hotbar_draw_bgr8(s_ref, BW, BH, &p.hotbar, s_atlas);
    hud_draw_bgr8(s_ref, BW, BH, &p.survival);
    hud_xp_draw_bgr8(s_ref, BW, BH, &p.survival); /* sto-: no chest open */
    bag_draw_bgr8(s_ref, BW, BH, &p.bag, s_atlas);
    craft_draw_bgr8(s_ref, BW, BH, &p.craft, &p.hotbar, &p.bag, s_atlas);
    saveui_draw_bgr8(s_ref, BW, BH, SAVEUI_SAVED);
    fps_draw_bgr8(s_ref, BW, BH, 29);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(hud_heart_x(0) + 2, HUD_Y + 4, 220, 30, 40), 1); /* a heart is there */
    CHECK_EQ_INT(is_rgb(HUD_HEART_X0 + 1, HUD_XP_Y + 1, 30, 60, 24), 1); /* sto-: an empty experience bar */
    /* A chest open (row 5-09): its screen drawn after the crafting's. */
    p.bag.open = false;
    CHECK_EQ_INT(chest_open(&p.chest, &p.boxes, 1, 2, 3), 1);
    draw(&p, SAVEUI_NONE, 29);
    fb_fill_bgr8(s_ref, BW * BH, 80, 150, 60);
    hotbar_draw_bgr8(s_ref, BW, BH, &p.hotbar, s_atlas);
    hud_draw_bgr8(s_ref, BW, BH, &p.survival);
    bag_draw_bgr8(s_ref, BW, BH, &p.bag, s_atlas);
    craft_draw_bgr8(s_ref, BW, BH, &p.craft, &p.hotbar, &p.bag, s_atlas);
    chest_draw_bgr8(s_ref, BW, BH, &p.chest, &p.boxes, &p.bag, s_atlas);
    saveui_draw_bgr8(s_ref, BW, BH, SAVEUI_NONE);
    fps_draw_bgr8(s_ref, BW, BH, 29);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD + 1, BAG_Y0 - BAG_PAD + 1, CHEST_WOOD_R, CHEST_WOOD_G, CHEST_WOOD_B), 1);
    /* Creative: the picker in the bag's place, and no hearts or food. */
    parts_new(&p, GAMEMODE_CREATIVE, DEATH_NORMAL);
    p.picker.open = true;
    draw(&p, SAVEUI_NONE, 30);
    fb_fill_bgr8(s_ref, BW * BH, 80, 150, 60);
    hotbar_draw_bgr8(s_ref, BW, BH, &p.hotbar, s_atlas);
    picker_draw_bgr8(s_ref, BW, BH, &p.picker, &p.hotbar, s_atlas);
    saveui_draw_bgr8(s_ref, BW, BH, SAVEUI_NONE);
    fps_draw_bgr8(s_ref, BW, BH, 30);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(hud_heart_x(0) + 2, HUD_Y + 4, 220, 30, 40), 0);
    /* Row 7-11, photo mode: its how-to and boxes instead, and the frames. */
    p.settings.photo.on = true;
    p.settings.photo.frozen = true;
    draw(&p, SAVEUI_SAVED, 30);
    photo_draw_bgr8(s_ref, BW, BH, &p.settings.photo, &p.settings.keys);
    fps_draw_bgr8(s_ref, BW, BH, 30);
    CHECK_EQ_INT(unlike(), 0);
    /* Dead: the death screen and the frames, nothing else. */
    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_KEEP_ITEMS);
    p.survival.health = 0;
    draw(&p, SAVEUI_SAVED, 12);
    deathui_draw_bgr8(s_ref, BW, BH, DEATH_KEEP_ITEMS);
    fps_draw_bgr8(s_ref, BW, BH, 12);
    CHECK_EQ_INT(unlike(), 0);
    /* The settings screen beats everything, dead or not. */
    p.settings.open = true;
    draw(&p, SAVEUI_NONE, 12);
    settings_draw_bgr8(s_ref, BW, BH, &p.settings);
    fps_draw_bgr8(s_ref, BW, BH, 12);
    CHECK_EQ_INT(unlike(), 0);
}

/* A server game (row 9-15): nothing is saved here, so no SAVE button,
 * drawn or tapped. */
static void test_online(void)
{
    Parts p;

    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    p.bp.online = true;
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_CHAT); /* mp-: the spot is CHAT */
    draw(&p, SAVEUI_NONE, 29);
    fb_fill_bgr8(s_ref, BW * BH, 80, 150, 60);
    hotbar_draw_bgr8(s_ref, BW, BH, &p.hotbar, s_atlas);
    hud_draw_bgr8(s_ref, BW, BH, &p.survival);
    hud_xp_draw_bgr8(s_ref, BW, BH, &p.survival);
    bag_draw_bgr8(s_ref, BW, BH, &p.bag, s_atlas);
    craft_draw_bgr8(s_ref, BW, BH, &p.craft, &p.hotbar, &p.bag, s_atlas);
    saveui_draw_chat_bgr8(s_ref, BW, BH);
    fps_draw_bgr8(s_ref, BW, BH, 29);
    CHECK_EQ_INT(unlike(), 0);
    p.bp.online = false; /* offline the same tap saves */
    CHECK_EQ_INT(bottom_touch(&p.bp, SAVE_X, SAVE_Y), BOTTOM_SAVE);
}

/* FEAT-4: put down on the hotbar and slid along it, the slot under the
 * finger is chosen; not from off the bar, not with the bag open (its
 * stacks move by tap there), not too far above it, not after letting go. */
static void test_slide(void)
{
    Parts p;

    build_get()->open = false; /* another test's TOOLS left open */
    parts_new(&p, GAMEMODE_SURVIVAL, DEATH_NORMAL);
    bottom_input(&p.bp, true, true, hx(1), hy());
    CHECK_EQ_INT(p.hotbar.chosen, 1);
    bottom_input(&p.bp, false, true, hx(4), hy());
    CHECK_EQ_INT(p.hotbar.chosen, 4);
    bottom_input(&p.bp, false, true, hx(7), HOTBAR_Y0 - HOTBAR_SLIDE_UP); /* drifted up */
    CHECK_EQ_INT(p.hotbar.chosen, 7);
    bottom_input(&p.bp, false, true, hx(2), HOTBAR_Y0 - HOTBAR_SLIDE_UP - 1); /* too far up */
    CHECK_EQ_INT(p.hotbar.chosen, 7);
    bottom_input(&p.bp, false, false, 0, 0);
    bottom_input(&p.bp, false, true, hx(3), hy()); /* not put down again */
    CHECK_EQ_INT(p.hotbar.chosen, 7);
    bottom_input(&p.bp, false, false, 0, 0);
    bottom_input(&p.bp, true, true, 160, 100); /* off the bar */
    bottom_input(&p.bp, false, true, hx(0), hy());
    CHECK_EQ_INT(p.hotbar.chosen, 7);
    bottom_input(&p.bp, false, false, 0, 0);
    p.bag.open = true;
    bottom_input(&p.bp, true, true, hx(2), hy());
    p.hotbar.chosen = 2;
    bottom_input(&p.bp, false, true, hx(6), hy());
    CHECK_EQ_INT(p.hotbar.chosen, 2);
    bottom_input(&p.bp, false, false, 0, 0);
    parts_new(&p, GAMEMODE_CREATIVE, DEATH_NORMAL); /* creative, the picker shut: the same */
    bottom_input(&p.bp, true, true, hx(8), hy());
    bottom_input(&p.bp, false, true, hx(5), hy());
    CHECK_EQ_INT(p.hotbar.chosen, 5);
    bottom_input(&p.bp, false, false, 0, 0);
}

void test_bottom(void)
{
    test_dead();
    test_touch();
    test_craft_routes();
    test_draw();
    test_online();
    test_slide(); /* FEAT-4 */
}
