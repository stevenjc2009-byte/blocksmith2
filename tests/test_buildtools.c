#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "build.h"
#include "buildui.h"
#include "test.h"

/* Row 9-12: the creative build tools: each tool's exact block set, the
 * size cap, survival's refusal, and the TOOLS panel. */

#define BW 320
#define BH 240
#define X0 (-32) /* the small world's blocks */
#define X1 31
#define YMAX 40

static World s_w;
static Build s_b;
static int s_edit[BUILD_BATCH][3];
static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static void fresh(void)
{
    test_world_cleared(&s_w);
    build_init(&s_b);
}

static void mark(const int a[3], const int b[3])
{
    BuildAim aim = { true, a[0], a[1], a[2] };

    s_b.req = BREQ_MARK_A;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, aim, BLOCK_STONE);
    aim.x = b[0];
    aim.y = b[1];
    aim.z = b[2];
    s_b.req = BREQ_MARK_B;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, aim, BLOCK_STONE);
}

/* Press req with the crosshair on (ax, ay, az) and `held`; run the edit to
 * its end. Returns the blocks it changed, summed over batches; steps in
 * *steps if given. */
static int press(BuildReq req, int held, const int aim_at[3], int *steps)
{
    BuildAim aim = { aim_at != NULL, 0, 0, 0 };
    int total = 0, n = 0;

    if (aim_at) {
        aim.x = aim_at[0];
        aim.y = aim_at[1];
        aim.z = aim_at[2];
    }
    s_b.req = req;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, aim, held);
    while (build_busy(&s_b)) {
        int c = build_step(&s_b, &s_w, s_edit);

        CHECK_EQ_INT(c <= BUILD_BATCH, 1);
        total += c;
        n++;
    }
    if (steps)
        *steps = n;
    return total;
}

static int count_of(int block)
{
    int x, y, z, n = 0;

    for (z = X0; z <= X1; z++)
        for (x = X0; x <= X1; x++)
            for (y = 0; y <= YMAX; y++)
                n += world_get(&s_w, x, y, z) == block;
    return n;
}

/* Of the cells of block `block`, how many lie outside lo..hi. */
static int outside(int block, const int lo[3], const int hi[3])
{
    int x, y, z, n = 0;

    for (z = X0; z <= X1; z++)
        for (x = X0; x <= X1; x++)
            for (y = 0; y <= YMAX; y++)
                if (world_get(&s_w, x, y, z) == block &&
                    (x < lo[0] || x > hi[0] || y < lo[1] || y > hi[1] || z < lo[2] || z > hi[2]))
                    n++;
    return n;
}

static void bt_fill(void)
{
    const int a[3] = { 2, 10, 3 }, b[3] = { 6, 12, 7 }; /* 5 by 3 by 5 = 75 */
    const int lo[3] = { 2, 10, 3 }, hi[3] = { 6, 12, 7 };
    int steps = 0;

    fresh();
    mark(a, b);
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_STONE, NULL, &steps), 75);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 75); /* every block, and no other */
    CHECK_EQ_INT(outside(BLOCK_STONE, lo, hi), 0);
    CHECK_EQ_INT(world_get(&s_w, 2, 10, 3) == BLOCK_STONE && world_get(&s_w, 6, 12, 7) == BLOCK_STONE &&
                 world_get(&s_w, 4, 11, 5) == BLOCK_STONE, 1);
    CHECK_EQ_INT(steps, 1);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    /* B first, A second: the same box. */
    fresh();
    mark(b, a);
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_DIRT, NULL, NULL), 75);
    CHECK_EQ_INT(count_of(BLOCK_DIRT), 75);
    /* Filling what is already the block changes nothing more. */
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_DIRT, NULL, NULL), 0);
    /* Air erases, but the floor (y 0) stays. */
    fresh();
    world_set(&s_w, 3, 0, 3, BLOCK_STONE);
    world_set(&s_w, 3, 1, 3, BLOCK_STONE);
    { const int c[3] = { 3, 0, 3 }, d[3] = { 3, 1, 3 };
      mark(c, d); }
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_AIR, NULL, NULL), 1);
    CHECK_EQ_INT(world_get(&s_w, 3, 0, 3) == BLOCK_STONE && world_get(&s_w, 3, 1, 3) == BLOCK_AIR, 1);
}

static void bt_wall(void)
{
    const int a[3] = { -5, 20, -4 }, b[3] = { 3, 23, 1 }; /* 9 by 4 by 6 = 216 */
    const int lo[3] = { -5, 20, -4 }, hi[3] = { 3, 23, 1 };
    int x, y, z, bad = 0;

    fresh();
    mark(a, b);
    /* Walls: 216 less the inside 7 by 4 by 4 = 112. */
    CHECK_EQ_INT(press(BREQ_WALL, BLOCK_STONE, NULL, NULL), 104);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 104);
    CHECK_EQ_INT(outside(BLOCK_STONE, lo, hi), 0);
    for (z = lo[2]; z <= hi[2]; z++)
        for (x = lo[0]; x <= hi[0]; x++)
            for (y = lo[1]; y <= hi[1]; y++) {
                int edge = x == lo[0] || x == hi[0] || z == lo[2] || z == hi[2];

                bad += (world_get(&s_w, x, y, z) == BLOCK_STONE) != edge;
            }
    CHECK_EQ_INT(bad, 0); /* the inside empty, every side block there, full height */
    /* A box one block wide is all wall. */
    fresh();
    { const int c[3] = { 0, 10, 0 }, d[3] = { 0, 12, 4 };
      mark(c, d); }
    CHECK_EQ_INT(press(BREQ_WALL, BLOCK_STONE, NULL, NULL), 15);
}

static void bt_line(void)
{
    const int a[3] = { 0, 10, 0 }, b[3] = { 20, 14, 7 };
    int p[3], q[3], i, n, gaps = 0, same = 0;

    fresh();
    mark(a, b);
    n = build_line_len(a, b);
    CHECK_EQ_INT(n, 21);
    CHECK_EQ_INT(press(BREQ_LINE, BLOCK_STONE, NULL, NULL), 21);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 21); /* no block is missing, none doubled */
    build_line_point(a, b, 0, p);
    CHECK_EQ_INT(p[0] == 0 && p[1] == 10 && p[2] == 0, 1);
    build_line_point(a, b, n - 1, p);
    CHECK_EQ_INT(p[0] == 20 && p[1] == 14 && p[2] == 7, 1);
    for (i = 1; i < n; i++) { /* a face, edge or corner neighbour each step */
        build_line_point(a, b, i - 1, q);
        build_line_point(a, b, i, p);
        gaps += abs(p[0] - q[0]) > 1 || abs(p[1] - q[1]) > 1 || abs(p[2] - q[2]) > 1;
        same += p[0] == q[0] && p[1] == q[1] && p[2] == q[2];
        gaps += world_get(&s_w, p[0], p[1], p[2]) != BLOCK_STONE;
    }
    CHECK_EQ_INT(gaps, 0);
    CHECK_EQ_INT(same, 0);
    /* Exact points of a short one: (0,0,0) to (4,2,0), y 0 1 1 2 2. */
    {
        const int c[3] = { 0, 0, 0 }, d[3] = { 4, 2, 0 };
        const int want[5] = { 0, 1, 1, 2, 2 };

        for (i = 0; i < 5; i++) {
            build_line_point(c, d, i, p);
            CHECK_EQ_INT(p[0] == i && p[1] == want[i] && p[2] == 0, 1);
        }
    }
    /* Downhill and back along the negative axes, and a single block. */
    fresh();
    { const int c[3] = { -3, 30, 5 }, d[3] = { -20, 22, -9 };
      mark(c, d); }
    CHECK_EQ_INT(press(BREQ_LINE, BLOCK_DIRT, NULL, NULL), 18);
    CHECK_EQ_INT(count_of(BLOCK_DIRT), 18);
    fresh();
    { const int c[3] = { 7, 8, 9 };
      mark(c, c); }
    CHECK_EQ_INT(press(BREQ_LINE, BLOCK_DIRT, NULL, NULL), 1);
}

static void bt_copy_paste(void)
{
    const int a[3] = { 1, 10, 1 }, b[3] = { 3, 11, 4 }; /* 3 by 2 by 4 */
    const int at[3] = { 20, 10, 20 };
    int x, y, z, bad = 0, k = 0;

    fresh();
    for (z = 1; z <= 4; z++)
        for (x = 1; x <= 3; x++)
            for (y = 10; y <= 11; y++)
                if ((x + y + z) % 3 != 0) /* a pattern with air holes */
                    world_set(&s_w, x, y, z, (x + z) % 2 ? BLOCK_STONE : BLOCK_DIRT);
    mark(a, b);
    CHECK_EQ_INT(press(BREQ_PASTE, BLOCK_STONE, at, NULL), 0); /* nothing copied yet */
    CHECK_EQ_INT(s_b.note, BNOTE_EMPTY_CLIP);
    CHECK_EQ_INT(press(BREQ_COPY, BLOCK_STONE, NULL, NULL), 0);
    CHECK_EQ_INT(s_b.has_clip && s_b.clip_dim[0] == 3 && s_b.clip_dim[1] == 2 && s_b.clip_dim[2] == 4, 1);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    press(BREQ_PASTE, BLOCK_STONE, at, NULL);
    /* The low corner lands at the block above the target: (20, 11, 20). */
    for (z = 0; z < 4; z++)
        for (x = 0; x < 3; x++)
            for (y = 0; y < 2; y++) {
                bad += world_get(&s_w, 20 + x, 11 + y, 20 + z) != world_get(&s_w, 1 + x, 10 + y, 1 + z);
                k += world_get(&s_w, 20 + x, 11 + y, 20 + z) != BLOCK_AIR;
            }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(k > 0 && k < 24, 1); /* some air, some blocks */
    CHECK_EQ_INT(world_get(&s_w, 20, 10, 20), BLOCK_AIR); /* nothing under the corner */
    CHECK_EQ_INT(world_get(&s_w, 23, 11, 20), BLOCK_AIR); /* nor beyond the far side */
    /* Air in the clipboard clears what is there. */
    for (z = 0; z < 4; z++)
        for (x = 0; x < 3; x++)
            for (y = 0; y < 2; y++)
                world_set(&s_w, 8 + x, 11 + y, 8 + z, BLOCK_GLASS);
    { const int t[3] = { 8, 10, 8 };
      press(BREQ_PASTE, BLOCK_STONE, t, NULL); }
    bad = 0;
    for (z = 0; z < 4; z++)
        for (x = 0; x < 3; x++)
            for (y = 0; y < 2; y++)
                bad += world_get(&s_w, 8 + x, 11 + y, 8 + z) != world_get(&s_w, 1 + x, 10 + y, 1 + z);
    CHECK_EQ_INT(bad, 0);
}

static void bt_cap_and_refusals(void)
{
    const int a[3] = { -16, 9, -16 }, b[3] = { 15, 40, 15 }; /* 32 by 32 by 32 = 32768 */
    const int b2[3] = { 16, 40, 15 };                        /* 33 by 32 by 32 */
    int steps = 0, before;

    fresh();
    mark(a, b);
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_STONE, NULL, &steps), 32768); /* exactly the cap is allowed */
    CHECK_EQ_INT(steps, 32);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 32768);
    fresh();
    mark(a, b2);
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_STONE, NULL, NULL), 0); /* over the cap: refused */
    CHECK_EQ_INT(s_b.note, BNOTE_TOO_BIG);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 0);
    CHECK_EQ_INT(press(BREQ_WALL, BLOCK_STONE, NULL, NULL) + press(BREQ_LINE, BLOCK_STONE, NULL, NULL) +
                 press(BREQ_COPY, BLOCK_STONE, NULL, NULL), 0);
    CHECK_EQ_INT(s_b.has_clip, 0);
    { char t[32]; build_note_text(&s_b, t); CHECK_EQ_INT(strcmp(t, "TOO BIG MAX 32768"), 0); }
    /* The huge box does not overflow. */
    { const int h1[3] = { -2000000000, 0, 0 }, h2[3] = { 2000000000, 127, 127 };
      CHECK_EQ_INT(build_volume(h1, h2) > BUILD_MAX_BLOCKS, 1); }
    /* No marks, an item or water in hand, nothing under the crosshair. */
    fresh();
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_STONE, NULL, NULL), 0);
    CHECK_EQ_INT(s_b.note, BNOTE_NEED_MARKS);
    mark(a, a);
    before = count_of(BLOCK_STONE);
    CHECK_EQ_INT(press(BREQ_FILL, ITEM_FIRST, NULL, NULL), 0);
    CHECK_EQ_INT(s_b.note, BNOTE_NEED_BLOCK);
    CHECK_EQ_INT(press(BREQ_FILL, BLOCK_WATER, NULL, NULL), 0);
    CHECK_EQ_INT(s_b.note, BNOTE_NEED_BLOCK);
    CHECK_EQ_INT(count_of(BLOCK_STONE), before);
    build_init(&s_b);
    CHECK_EQ_INT(press(BREQ_MARK_A, BLOCK_STONE, NULL, NULL), 0);
    CHECK_EQ_INT(s_b.note == BNOTE_NO_AIM && !s_b.has_a, 1);
    /* BUSY while a job runs, and the note fades. */
    mark(a, b);
    s_b.req = BREQ_FILL;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, (BuildAim){ false, 0, 0, 0 }, BLOCK_STONE);
    CHECK_EQ_INT(build_busy(&s_b), 1);
    s_b.req = BREQ_WALL;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, (BuildAim){ false, 0, 0, 0 }, BLOCK_STONE);
    CHECK_EQ_INT(s_b.note, BNOTE_BUSY);
    build_tick(&s_b, BUILD_NOTE_SECS + 0.1f);
    CHECK_EQ_INT(s_b.note, BNOTE_NONE);
    /* CLEAR drops the marks. */
    s_b.req = BREQ_CLEAR;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, (BuildAim){ false, 0, 0, 0 }, BLOCK_STONE);
    CHECK_EQ_INT(s_b.has_a || s_b.has_b, 0);
}

static void bt_survival(void)
{
    const int a[3] = { 2, 10, 3 }, b[3] = { 6, 12, 7 };
    BuildReq r;
    int busy = 0;

    fresh();
    mark(a, b); /* marked in a creative world, then the rules say survival */
    for (r = BREQ_MARK_A; r <= BREQ_CLEAR; r++) {
        s_b.req = r;
        build_act(&s_b, &s_w, GAMEMODE_SURVIVAL, (BuildAim){ true, 9, 9, 9 }, BLOCK_STONE);
        busy += build_busy(&s_b);
        CHECK_EQ_INT(s_b.req, BREQ_NONE);
    }
    CHECK_EQ_INT(busy, 0);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 0);
    CHECK_EQ_INT(s_b.has_a && s_b.has_b && s_b.a[0] == 2 && s_b.b[0] == 6, 1); /* not even CLEAR */
    CHECK_EQ_INT(s_b.has_clip, 0);
    CHECK_EQ_INT(buildui_touch(&s_b, GAMEMODE_SURVIVAL, false, BUILDUI_TAB_X + 2, BUILDUI_TAB_Y + 2), 0);
    CHECK_EQ_INT(s_b.open, 0);
    s_b.open = true;
    memset(s_pic, 7, sizeof s_pic);
    memset(s_ref, 7, sizeof s_ref);
    buildui_draw_bgr8(s_pic, BW, BH, &s_b, GAMEMODE_SURVIVAL, false);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0); /* the panel never shows */
}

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
    CHECK_EQ_INT(buildui_button_at(BUILDUI_X0 + BUILDUI_BTN_W + 2, BUILDUI_Y0 + 2), BREQ_NONE); /* the gap */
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
                          s_atlas, &p.craft, &p.chest, &p.boxes, NULL };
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

void test_buildtools(void)
{
    blocktex_build(s_atlas);
    bt_fill();
    bt_wall();
    bt_line();
    bt_copy_paste();
    bt_cap_and_refusals();
    bt_survival();
    bt_panel();
    bt_bottom_wiring();
}
