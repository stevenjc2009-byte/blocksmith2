#include <math.h>
#include <string.h>

#include "block.h"
#include "camview.h"
#include "keymap.h"
#include "save.h"
#include "save_internal.h"
#include "settings.h"
#include "test.h"

/* Row 7-08: the three camera views. The button goes round them; behind
 * and in front sit CAMVIEW_BACK blocks out along the look line and are
 * pulled in by blocks; settings.dat keeps the view, and a settings.dat
 * from before the row still loads. */

#define L 64 /* the eye's block layer */
#define PI 3.14159265f
#define TOL 1e-4

static World s_w;

static void test_modes(void)
{
    CHECK_EQ_INT(camview_next(CAMVIEW_FIRST), CAMVIEW_BEHIND);
    CHECK_EQ_INT(camview_next(CAMVIEW_BEHIND), CAMVIEW_FRONT);
    CHECK_EQ_INT(camview_next(CAMVIEW_FRONT), CAMVIEW_FIRST);
    CHECK_EQ_INT(camview_next(-1), CAMVIEW_FIRST); /* a bad one starts again */
    CHECK_EQ_INT(camview_next(CAMVIEW_MODES), CAMVIEW_FIRST);
    CHECK_EQ_INT(camview_next(99), CAMVIEW_FIRST);
    CHECK_EQ_INT(CAMVIEW_MODES, 3);
    CHECK_EQ_INT(camview_third(CAMVIEW_FIRST), 0);
    CHECK_EQ_INT(camview_third(CAMVIEW_BEHIND), 1);
    CHECK_EQ_INT(camview_third(CAMVIEW_FRONT), 1);
    CHECK_EQ_INT(camview_third(-1) || camview_third(CAMVIEW_MODES), 0);
    CHECK_EQ_INT(camview_crosshair(CAMVIEW_FIRST), 1);
    CHECK_EQ_INT(camview_crosshair(CAMVIEW_BEHIND), 1);
    CHECK_EQ_INT(camview_crosshair(CAMVIEW_FRONT), 0);
    CHECK_EQ_INT(camview_figure(CAMVIEW_FIRST, CAMVIEW_BACK), 0);
    CHECK_EQ_INT(camview_figure(CAMVIEW_BEHIND, CAMVIEW_BACK), 1);
    CHECK_EQ_INT(camview_figure(CAMVIEW_FRONT, CAMVIEW_HIDE), 1);
    CHECK_EQ_INT(camview_figure(CAMVIEW_BEHIND, CAMVIEW_HIDE - 0.01f), 0); /* inside the head */
}

static void eye_at(Camera *c, float x, float y, float z, float yaw, float pitch)
{
    c->x = x;
    c->y = y;
    c->z = z;
    c->yaw = yaw;
    c->pitch = pitch;
}

static void test_open_air(void)
{
    Camera eye, out, back;
    float f[3], g[3], dist;
    int k;

    test_world_cleared(&s_w);
    eye_at(&eye, 0.5f, L + 0.6f, 0.5f, 0.7f, 0.3f);
    camera_forward(&eye, f);

    /* First person: the eye itself. */
    memset(&out, 0x55, sizeof out);
    CHECK_NEAR(camview_place(&s_w, &eye, CAMVIEW_FIRST, &out), 0.0, TOL);
    CHECK_EQ_INT(memcmp(&out, &eye, sizeof eye), 0);
    CHECK_NEAR(camview_place(&s_w, &eye, 7, &out), 0.0, TOL); /* a bad view is first person */
    CHECK_EQ_INT(memcmp(&out, &eye, sizeof eye), 0);

    /* Behind: back along the look line, looking the same way. */
    dist = camview_place(&s_w, &eye, CAMVIEW_BEHIND, &out);
    CHECK_NEAR(dist, CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.x, eye.x - f[0] * CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.y, eye.y - f[1] * CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.z, eye.z - f[2] * CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.yaw, eye.yaw, TOL);
    CHECK_NEAR(out.pitch, eye.pitch, TOL);

    /* In front: out along the look line, turned round to look at the eye. */
    dist = camview_place(&s_w, &eye, CAMVIEW_FRONT, &out);
    CHECK_NEAR(dist, CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.x, eye.x + f[0] * CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.y, eye.y + f[1] * CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.z, eye.z + f[2] * CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.yaw, eye.yaw + PI, TOL);
    CHECK_NEAR(out.pitch, -eye.pitch, TOL);
    camera_forward(&out, g);
    for (k = 0; k < 3; k++)
        CHECK_NEAR(g[k], -f[k], TOL);
    /* Facing the other way round the circle wraps the yaw. */
    eye.yaw = 4.0f;
    camview_place(&s_w, &eye, CAMVIEW_FRONT, &back);
    CHECK_NEAR(back.yaw, 4.0f + PI - 2.0f * PI, TOL);
    /* Nothing in the way: as far as asked. */
    f[0] = 0.0f, f[1] = 1.0f, f[2] = 0.0f;
    CHECK_NEAR(camview_reach(&s_w, 0.5f, L + 0.5f, 0.5f, f, 2.5f), 2.5, TOL);
}

/* Stone at every cell from (x0, y0, z0) to (x1, y1, z1). */
static void fill(int x0, int y0, int z0, int x1, int y1, int z1)
{
    int x, y, z;

    for (x = x0; x <= x1; x++)
        for (y = y0; y <= y1; y++)
            for (z = z0; z <= z1; z++)
                world_set(&s_w, x, y, z, BLOCK_STONE);
}

static void test_pull_in(void)
{
    Camera eye, out;
    float dist, d[3] = { 0.0f, 0.0f, 1.0f };

    /* A wall 2.5 blocks behind the eye (cells z = 3): the box round the
     * camera stops at its face, CAMVIEW_GAP short of it. */
    test_world_cleared(&s_w);
    fill(-6, L - 6, 3, 6, L + 6, 3);
    eye_at(&eye, 0.5f, L + 0.5f, 0.5f, 0.0f, 0.0f); /* looking along -z, so behind is +z */
    dist = camview_place(&s_w, &eye, CAMVIEW_BEHIND, &out);
    CHECK_NEAR(dist, 3.0f - CAMVIEW_GAP - 0.5f, TOL);
    CHECK_NEAR(out.z, 3.0f - CAMVIEW_GAP, TOL);
    CHECK_EQ_INT(out.z <= 3.0f - 0.1f, 1);
    CHECK_NEAR(out.x, 0.5, TOL);
    CHECK_EQ_INT(camview_figure(CAMVIEW_BEHIND, dist), 1);
    /* Turned round, nothing in front: all the way out. */
    CHECK_NEAR(camview_place(&s_w, &eye, CAMVIEW_FRONT, &out), CAMVIEW_BACK, TOL);
    CHECK_NEAR(out.z, 0.5f - CAMVIEW_BACK, TOL);

    /* A wall in front (cells z = -3): in front is pulled in, behind still hits the first. */
    fill(-6, L - 6, -3, 6, L + 6, -3);
    dist = camview_place(&s_w, &eye, CAMVIEW_FRONT, &out);
    CHECK_NEAR(dist, 0.5f - CAMVIEW_GAP + 2.0f, TOL);
    CHECK_NEAR(out.z, -2.0f + CAMVIEW_GAP, TOL);

    /* Backed right up to the wall: too near, the figure is not drawn. */
    eye_at(&eye, 0.5f, L + 0.5f, 2.5f, 0.0f, 0.0f);
    dist = camview_place(&s_w, &eye, CAMVIEW_BEHIND, &out);
    CHECK_NEAR(dist, 3.0f - CAMVIEW_GAP - 2.5f, TOL);
    CHECK_EQ_INT(camview_figure(CAMVIEW_BEHIND, dist), 0);

    /* A block off the line but in the box's way: a corner ray finds it. */
    test_world_cleared(&s_w);
    fill(1, L - 1, 2, 1, L + 1, 2);
    CHECK_NEAR(camview_reach(&s_w, 0.9f, L + 0.5f, 0.5f, d, CAMVIEW_BACK), 2.0f - CAMVIEW_GAP - 0.5f,
               TOL);
    CHECK_NEAR(camview_reach(&s_w, 0.7f, L + 0.5f, 0.5f, d, CAMVIEW_BACK), CAMVIEW_BACK, TOL);

    /* A ceiling: looking down, behind goes up and is stopped under it. */
    test_world_cleared(&s_w);
    fill(-8, L + 2, -8, 8, L + 2, 8);
    eye_at(&eye, 0.5f, L + 0.5f, 0.5f, 0.0f, -1.2f);
    dist = camview_place(&s_w, &eye, CAMVIEW_BEHIND, &out);
    CHECK_EQ_INT(dist < CAMVIEW_BACK - 1.0f, 1);
    CHECK_NEAR(out.y, L + 2.0f - CAMVIEW_GAP, TOL);

    /* The eye's own cell is not looked at (a corner may poke into it). */
    test_world_cleared(&s_w);
    fill(0, L, 0, 0, L, 0);
    CHECK_NEAR(camview_reach(&s_w, 0.5f, L + 0.5f, 0.5f, d, CAMVIEW_BACK), CAMVIEW_BACK, TOL);

    /* An unloaded chunk counts as solid: the camera stays in the loaded
     * world (blocks up to z = 31). */
    test_world_cleared(&s_w);
    eye_at(&eye, 0.5f, L + 0.5f, 29.5f, 0.0f, 0.0f);
    dist = camview_place(&s_w, &eye, CAMVIEW_BEHIND, &out);
    CHECK_NEAR(dist, 32.0f - CAMVIEW_GAP - 29.5f, TOL);
}

static void test_kept(void)
{
    Settings s, t;
    SaveSettings kept, back;
    uint8_t buf[SAVE_SETTINGS_SIZE], old[SAVE_SETTINGS_SIZE_V3];

    /* settings_keep() leaves kept.last alone: a stack's leftovers there
     * (over SAVE_WORLDS_MAX) made the file unreadable (fxp- 12-01). */
    memset(&kept, 0, sizeof kept);
    settings_init(&s);
    CHECK_EQ_INT(s.camera, CAMVIEW_FIRST);
    CHECK_EQ_INT(s.keys.button[KEYMAP_CAMERA], KEYMAP_DUP); /* out of the box */
    s.camera = CAMVIEW_FRONT;
    settings_keep(&s, &kept);
    CHECK_EQ_INT(kept.camera, CAMVIEW_FRONT);
    settings_init(&t);
    settings_take(&t, &kept);
    CHECK_EQ_INT(t.camera, CAMVIEW_FRONT);
    kept.camera = CAMVIEW_MODES; /* no such view: the one there stays */
    t.camera = CAMVIEW_BEHIND;
    settings_take(&t, &kept);
    CHECK_EQ_INT(t.camera, CAMVIEW_BEHIND);
    kept.camera = -1;
    settings_take(&t, &kept);
    CHECK_EQ_INT(t.camera, CAMVIEW_BEHIND);

    /* settings.dat: the view at byte 25, three of them. */
    s.camera = CAMVIEW_BEHIND;
    settings_keep(&s, &kept);
    save_settings_pack(&kept, buf);
    CHECK_EQ_INT(buf[17 + SAVE_KEY_ACTIONS_V4], CAMVIEW_BEHIND);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &back), 1);
    CHECK_EQ_INT(back.camera, CAMVIEW_BEHIND);
    CHECK_EQ_INT(back.keys[KEYMAP_CAMERA], KEYMAP_DUP);
    buf[17 + SAVE_KEY_ACTIONS_V4] = CAMVIEW_FRONT;
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &back) && back.camera == 2, 1);
    buf[17 + SAVE_KEY_ACTIONS_V4] = CAMVIEW_MODES;
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &back), 0);

    /* A version 3 file (before row 7-08): seven buttons, no view. It
     * loads in first person, the camera on D-pad Up. */
    settings_init(&s);
    s.look = 7;
    settings_keep(&s, &kept);
    save_settings_pack(&kept, buf);
    memcpy(old, buf, 17 + SAVE_KEY_ACTIONS_V3);
    seal_as(old, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    memset(&back, 0x55, sizeof back);
    CHECK_EQ_INT(save_settings_unpack(old, SAVE_SETTINGS_SIZE_V3, &back), 1);
    CHECK_EQ_INT(back.camera, CAMVIEW_FIRST);
    CHECK_EQ_INT(back.look, 7);
    CHECK_EQ_INT(back.keys[KEYMAP_SNEAK], KEYMAP_DDOWN);
    CHECK_EQ_INT(back.keys[KEYMAP_CAMERA], KEYMAP_DUP);
    settings_init(&t);
    t.camera = CAMVIEW_FRONT;
    settings_take(&t, &back);
    CHECK_EQ_INT(t.camera, CAMVIEW_FIRST);
    /* One whose sneak was on D-pad Up: the camera takes the first free
     * button (A, B, X, Y, L, R taken; then D-pad Down). */
    kept.keys[KEYMAP_SNEAK] = KEYMAP_DUP;
    save_settings_pack(&kept, buf);
    memcpy(old, buf, 17 + SAVE_KEY_ACTIONS_V3);
    seal_as(old, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    CHECK_EQ_INT(save_settings_unpack(old, SAVE_SETTINGS_SIZE_V3, &back), 1);
    CHECK_EQ_INT(back.keys[KEYMAP_SNEAK], KEYMAP_DUP);
    CHECK_EQ_INT(back.keys[KEYMAP_CAMERA], KEYMAP_DDOWN);
    /* Version 4 at the old size, or 3 with a spoilt button, is not loaded. */
    seal_as(old, SAVE_SETTINGS_SIZE_V3, "BS2S", 4u);
    CHECK_EQ_INT(save_settings_unpack(old, SAVE_SETTINGS_SIZE_V3, &back), 0);
    old[17] = KEYMAP_BUTTONS;
    seal_as(old, SAVE_SETTINGS_SIZE_V3, "BS2S", 3u);
    CHECK_EQ_INT(save_settings_unpack(old, SAVE_SETTINGS_SIZE_V3, &back), 0);
}

void test_camview(void)
{
    test_modes();
    test_open_air();
    test_pull_in();
    test_kept();
}
