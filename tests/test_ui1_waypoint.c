#include <stdio.h>
#include <string.h>

#include "maptouch.h"
#include "save.h"
#include "save_internal.h"
#include "save_waypoints.h"
#include "test.h"
#include "test_backup_files.h"
#include "test_mp.h"
#include "waypoint.h"
#include "weather.h"

/* UI-1: waypoints on the map: set, named, shared or not, removed; what a
 * server tells us; waypoints.dat (an old world has none, a bad one reads as
 * none, it goes in a backup); the MARK button and a tap in waypoint mode;
 * the drawing. */

#define ROOT "build-host/wptest"
#define BW 320
#define BH 240

static Waypoints s_wp;
static MapTab s_m;
static SaveWorld s_sw;
static SaveJob s_job;
static uint8_t s_buf[SAVE_WP_SIZE], s_got[SAVE_WP_SIZE + 8];
static unsigned char s_pic[BW * BH * 3];

static void answers(void)
{
    NetMark out;
    int i;

    waypoints_clear(&s_wp);
    CHECK_EQ_INT(waypoints_free(&s_wp), 0);
    /* Alone: EVERYONE is only ours (no one to share with). */
    CHECK_EQ_INT(waypoints_answer(&s_wp, -1, WP_ANSWER_EVERYONE, "home  base", false, 0, 10, -5, &out), 1);
    CHECK_EQ_INT(s_wp.own[0].live, 1);
    CHECK_EQ_INT(s_wp.own[0].shared, 0);
    CHECK_EQ_INT(strcmp(s_wp.own[0].name, "HOME BASE"), 0);
    CHECK_EQ_INT(s_wp.own[0].x == 10 && s_wp.own[0].z == -5 && s_wp.own[0].dim == 0, 1);
    CHECK_EQ_INT(s_wp.own[0].color, 0);
    CHECK_EQ_INT(out.index == 0 && out.flags == NET_MARK_LIVE && out.x == 10 && out.z == -5, 1);
    CHECK_EQ_INT(strcmp(out.name, "HOME BASE"), 0);
    /* Blank: "MARK n"; long: cut, no space left at the end. */
    CHECK_EQ_INT(waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "  ", false, 1, 20, 0, &out), 1);
    CHECK_EQ_INT(strcmp(s_wp.own[1].name, "MARK 2"), 0);
    CHECK_EQ_INT(s_wp.own[1].dim == 1 && s_wp.own[1].color == 1, 1);
    CHECK_EQ_INT(waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "abcdefghijk xyz", false, 0, 40, 0, &out), 1);
    CHECK_EQ_INT(strcmp(s_wp.own[2].name, "ABCDEFGHIJK"), 0);
    /* Cancel on a new one: nothing. */
    CHECK_EQ_INT(waypoints_answer(&s_wp, -1, WP_ANSWER_LEFT, "X", true, 0, 60, 0, &out), 0);
    CHECK_EQ_INT(waypoints_free(&s_wp), 3);
    /* Near: one of ours within WP_NEAR, in its world only. */
    CHECK_EQ_INT(waypoints_near(&s_wp, 0, 11, -4), 0);
    CHECK_EQ_INT(waypoints_near(&s_wp, 0, 10 + WP_NEAR, -5 - WP_NEAR), 0);
    CHECK_EQ_INT(waypoints_near(&s_wp, 0, 10 + WP_NEAR + 1, -5), -1);
    CHECK_EQ_INT(waypoints_near(&s_wp, 1, 10, -5), -1);
    CHECK_EQ_INT(waypoints_near(&s_wp, 0, 20, 0), -1); /* own[1] is below */
    CHECK_EQ_INT(waypoints_near(&s_wp, 1, 21, 1), 1);
    CHECK_EQ_INT(waypoints_near(&s_wp, 0, 39, 0), 2); /* the nearer of two */
    CHECK_EQ_INT(waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "N", false, 0, 41, 0, &out), 1);
    CHECK_EQ_INT(waypoints_near(&s_wp, 0, 41, 0), 3); /* the nearer, in a later slot */
    CHECK_EQ_INT(waypoints_answer(&s_wp, 3, WP_ANSWER_LEFT, "", false, 0, 41, 0, &out), 1);
    /* On a server: one of ours shared, where it was (not where tapped). */
    CHECK_EQ_INT(waypoints_answer(&s_wp, 0, WP_ANSWER_EVERYONE, "home", true, 0, 12, -3, &out), 1);
    CHECK_EQ_INT(s_wp.own[0].shared, 1);
    CHECK_EQ_INT(strcmp(s_wp.own[0].name, "HOME"), 0);
    CHECK_EQ_INT(s_wp.own[0].x == 10 && s_wp.own[0].z == -5, 1);
    CHECK_EQ_INT(out.index == 0 && out.flags == (NET_MARK_LIVE | NET_MARK_SHARED) && out.x == 10, 1);
    CHECK_EQ_INT(waypoints_answer(&s_wp, 0, WP_ANSWER_ONLY_ME, "home", true, 0, 12, -3, &out), 1);
    CHECK_EQ_INT(s_wp.own[0].shared == 0 && out.flags == NET_MARK_LIVE, 1);
    /* Removed: LEFT on one of ours; told with flags 0. */
    CHECK_EQ_INT(waypoints_answer(&s_wp, 2, WP_ANSWER_LEFT, "", true, 0, 40, 0, &out), 1);
    CHECK_EQ_INT(s_wp.own[2].live, 0);
    CHECK_EQ_INT(out.index == 2 && out.flags == 0, 1);
    CHECK_EQ_INT(waypoints_free(&s_wp), 2);
    /* Full: no new one. */
    for (i = 0; i < WP_OWN; i++)
        waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "F", false, 0, 100 + 10 * i, 0, &out);
    CHECK_EQ_INT(waypoints_free(&s_wp), -1);
    CHECK_EQ_INT(waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "G", false, 0, 900, 0, &out), 0);
    CHECK_EQ_INT(waypoints_answer(&s_wp, WP_OWN, WP_ANSWER_LEFT, "", false, 0, 0, 0, &out), 0); /* no such */
    /* Eight colours, each its own, none white. */
    for (i = 0; i < NET_MARK_COLORS; i++) {
        int j;

        CHECK_EQ_INT(waypoint_rgb(i) != 0xFFFFFF && waypoint_rgb(i) != 0, 1);
        for (j = 0; j < i; j++)
            CHECK_EQ_INT(waypoint_rgb(i) != waypoint_rgb(j), 1);
    }
}

static NetMark mk(const char *owner, int index, int flags, const char *name)
{
    NetMark m;

    memset(&m, 0, sizeof m);
    snprintf(m.owner, sizeof m.owner, "%s", owner);
    snprintf(m.name, sizeof m.name, "%s", name);
    m.index = (uint8_t)index;
    m.flags = (uint8_t)flags;
    m.color = (uint8_t)index;
    m.x = 7 * index;
    m.z = -3;
    return m;
}

static int others(void)
{
    int i, n = 0;

    for (i = 0; i < WP_OTHER; i++)
        n += s_wp.other[i].live;
    return n;
}

static const Waypoint *other(const char *owner, int index)
{
    int i;

    for (i = 0; i < WP_OTHER; i++)
        if (s_wp.other[i].live && s_wp.other[i].index == index && !strcmp(s_wp.other[i].owner, owner))
            return &s_wp.other[i];
    return NULL;
}

static void heard(void)
{
    const int sh = NET_MARK_LIVE | NET_MARK_SHARED;
    NetMark m;
    int i;

    waypoints_clear(&s_wp);
    m = mk("", 3, sh, "OURS");
    waypoints_heard(&s_wp, &m); /* told back on joining: ours */
    CHECK_EQ_INT(s_wp.own[3].live && s_wp.own[3].shared && !strcmp(s_wp.own[3].name, "OURS"), 1);
    CHECK_EQ_INT(s_wp.own[3].x, 21);
    CHECK_EQ_INT(others(), 0);
    m = mk("BOB", 3, sh, "BOBS");
    waypoints_heard(&s_wp, &m);
    m = mk("CAROL", 3, sh, "CAROLS");
    waypoints_heard(&s_wp, &m);
    CHECK_EQ_INT(others(), 2);
    CHECK_EQ_INT(other("BOB", 3) && !strcmp(other("BOB", 3)->name, "BOBS"), 1);
    m = mk("BOB", 3, sh, "MOVED");
    waypoints_heard(&s_wp, &m); /* the same one again: changed, not a second */
    CHECK_EQ_INT(others(), 2);
    CHECK_EQ_INT(other("BOB", 3) && !strcmp(other("BOB", 3)->name, "MOVED"), 1);
    m = mk("BOB", 3, 0, "");
    waypoints_heard(&s_wp, &m); /* gone */
    CHECK_EQ_INT(other("BOB", 3) == NULL && other("CAROL", 3) != NULL, 1);
    m = mk("", 3, 0, "");
    waypoints_heard(&s_wp, &m);
    CHECK_EQ_INT(s_wp.own[3].live, 0);
    for (i = 0; i < WP_OTHER + 5; i++) { /* more than room: the rest passed over */
        char who[8];

        snprintf(who, sizeof who, "P%d", i);
        m = mk(who, i % WP_OWN, sh, "X");
        waypoints_heard(&s_wp, &m);
    }
    CHECK_EQ_INT(others(), WP_OTHER);
    CHECK_EQ_INT(other("P0", 0) != NULL, 1); /* none written over */
    m = mk("", 5, sh, "MINE");
    waypoints_heard(&s_wp, &m);
    waypoints_others_clear(&s_wp);
    CHECK_EQ_INT(others(), 0);
    CHECK_EQ_INT(s_wp.own[5].live, 1); /* ours kept */
}

static void write_raw(const uint8_t *p, size_t n)
{
    char path[SAVE_PATH_MAX + 16];

    snprintf(path, sizeof path, "%s/waypoints.dat", s_sw.dir);
    CHECK_EQ_INT(file_write(path, p, n), 1);
}

static void saved(void)
{
    Waypoints b;
    NetMark out;
    SaveInfo info;
    long got;

    waypoints_clear(&s_wp);
    waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "home", false, 0, -123456, 98765, &out);
    waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "below", false, 1, 5, 6, &out);
    waypoints_answer(&s_wp, -1, WP_ANSWER_ONLY_ME, "gone", false, 0, 1, 1, &out);
    waypoints_answer(&s_wp, 2, WP_ANSWER_LEFT, "", false, 0, 1, 1, &out);
    s_wp.own[1].shared = true; /* kept as it was */
    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    /* An old world (from before UI-1): no file, no waypoints. */
    waypoints_clear(&b);
    b.own[5].live = true;
    CHECK_EQ_INT(save_waypoints_read(&s_sw, &b), 0);
    CHECK_EQ_INT(waypoints_free(&b), 0);
    CHECK_EQ_INT(b.own[5].live, 0);
    /* A job writes it, the read brings it back. */
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_waypoints_job_add(&s_job, &s_wp, &s_sw), 1);
    CHECK_EQ_INT((int)s_job.file[0].n, SAVE_WP_SIZE);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    waypoints_clear(&b);
    CHECK_EQ_INT(save_waypoints_read(&s_sw, &b), 1);
    CHECK_EQ_INT(b.own[0].live && b.own[0].x == -123456 && b.own[0].z == 98765 && !strcmp(b.own[0].name, "HOME"), 1);
    CHECK_EQ_INT(b.own[1].live && b.own[1].dim == 1 && b.own[1].shared && b.own[1].color == 1, 1);
    CHECK_EQ_INT(b.own[1].index, 1);
    CHECK_EQ_INT(b.own[2].live, 0);
    /* Damaged, short, long, another version, a bad entry: none. */
    save_waypoints_pack(&s_wp, s_buf);
    CHECK_EQ_INT(save_waypoints_ok(s_buf, SAVE_WP_SIZE), 1);
    s_buf[20] ^= 0x10;
    write_raw(s_buf, SAVE_WP_SIZE);
    CHECK_EQ_INT(save_waypoints_read(&s_sw, &b), 0);
    CHECK_EQ_INT(waypoints_free(&b), 0);
    save_waypoints_pack(&s_wp, s_buf);
    write_raw(s_buf, SAVE_WP_SIZE - 1);
    CHECK_EQ_INT(save_waypoints_read(&s_sw, &b), 0);
    memcpy(s_got, s_buf, SAVE_WP_SIZE);
    s_got[SAVE_WP_SIZE] = 0;
    write_raw(s_got, SAVE_WP_SIZE + 1);
    CHECK_EQ_INT(save_waypoints_read(&s_sw, &b), 0);
    CHECK_EQ_INT(save_waypoints_ok(s_buf, SAVE_WP_SIZE - 1), 0);
    s_wp.own[1].dim = 7; /* no such world: sealed whole, still not taken, nor the good one before it */
    save_waypoints_pack(&s_wp, s_buf);
    CHECK_EQ_INT(save_waypoints_unpack(s_buf, SAVE_WP_SIZE, &b), 0);
    CHECK_EQ_INT(waypoints_free(&b), 0);
    s_wp.own[1].dim = 1;
    save_waypoints_pack(&s_wp, s_buf); /* flags the game never writes, sealed whole: not taken */
    s_buf[12] = 5;
    seal_as(s_buf, SAVE_WP_SIZE, "BS2Y", 1u);
    CHECK_EQ_INT(save_waypoints_ok(s_buf, SAVE_WP_SIZE), 1);
    CHECK_EQ_INT(save_waypoints_unpack(s_buf, SAVE_WP_SIZE, &b), 0);
    /* In a backup: copied, put back, a damaged one left out. */
    save_waypoints_pack(&s_wp, s_buf);
    write_raw(s_buf, SAVE_WP_SIZE);
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(ROOT "/backups/1/waypoints.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == SAVE_WP_SIZE && memcmp(s_got, s_buf, SAVE_WP_SIZE) == 0, 1);
    remove(ROOT "/worlds/1/waypoints.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(ROOT "/worlds/1/waypoints.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == SAVE_WP_SIZE && memcmp(s_got, s_buf, SAVE_WP_SIZE) == 0, 1);
    s_buf[30] ^= 1;
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/waypoints.dat", s_buf, SAVE_WP_SIZE), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(ROOT "/backups/1/waypoints.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}

static bool tap(int x, int y)
{
    bool r = maptouch_input(&s_m, true, true, x, y);

    maptouch_input(&s_m, false, false, x, y); /* lifted */
    return r;
}

static void touches(void)
{
    maptab_init(&s_m);
    s_m.open = true;
    maptab_follow(&s_m, 0.5f, 0.5f, 0.0f);
    CHECK_EQ_INT(tap(MAP_WP_X + 3, MAP_BTN_Y + 3), 1);
    CHECK_EQ_INT(s_m.wp, 1);
    CHECK_EQ_INT(s_m.build, 0);
    /* A column tapped in waypoint mode: asked about, nothing built. */
    CHECK_EQ_INT(tap(MAP_ARROW_X + 10 * MAP_PX, MAP_ARROW_Y - 4 * MAP_PX), 1);
    CHECK_EQ_INT(s_m.wp_ask, 1);
    CHECK_EQ_INT(s_m.wp_x == 10 && s_m.wp_z == -4, 1);
    CHECK_EQ_INT(s_m.qn, 0);
    s_m.wp_ask = false;
    /* BUILD turns waypoint mode off, MARK turns BUILD off. */
    CHECK_EQ_INT(tap(MAP_BUILD_X + 3, MAP_BTN_Y + 3), 1);
    CHECK_EQ_INT(s_m.build == 1 && s_m.wp == 0, 1);
    CHECK_EQ_INT(tap(MAP_ARROW_X + 2, MAP_ARROW_Y + 2), 1);
    CHECK_EQ_INT(s_m.wp_ask, 0); /* a build tap */
    CHECK_EQ_INT(tap(MAP_WP_X + 3, MAP_BTN_Y + 3), 1);
    CHECK_EQ_INT(s_m.build == 0 && s_m.wp == 1, 1);
    CHECK_EQ_INT(tap(MAP_WP_X + 3, MAP_BTN_Y + 3), 1); /* again: off */
    CHECK_EQ_INT(s_m.wp, 0);
    CHECK_EQ_INT(tap(MAP_ARROW_X + 2, MAP_ARROW_Y + 2), 0); /* neither mode: nothing */
    CHECK_EQ_INT(s_m.wp_ask, 0);
    s_m.wp = true;
    s_m.open = false;
    CHECK_EQ_INT(tap(MAP_ARROW_X + 2, MAP_ARROW_Y + 2), 0); /* shut: nothing */
    CHECK_EQ_INT(s_m.wp_ask, 0);
}

static int px_rgb(int x, int y)
{
    const unsigned char *q = s_pic + (x * BH + (BH - 1 - y)) * 3;

    return (q[2] << 16) | (q[1] << 8) | q[0];
}

static void drawn(void)
{
    NetMark out, m;
    int sx = MAP_ARROW_X + 10 * MAP_PX, sy = MAP_ARROW_Y - 4 * MAP_PX;

    maptab_init(&s_m);
    s_m.open = true;
    maptab_follow(&s_m, 0.0f, 0.0f, 0.0f);
    waypoints_clear(waypoints_live());
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_rgb(sx, sy) == waypoint_rgb(0), 0);
    waypoints_answer(waypoints_live(), -1, WP_ANSWER_ONLY_ME, "A", false, 0, 10, -4, &out);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_rgb(sx, sy), waypoint_rgb(0)); /* a filled square on its column */
    CHECK_EQ_INT(px_rgb(sx + 2, sy - 2), waypoint_rgb(0));
    waypoints_live()->dim = 1; /* below: the world above's do not show */
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_rgb(sx, sy) == waypoint_rgb(0), 0);
    waypoints_live()->dim = 0;
    waypoints_answer(waypoints_live(), -1, WP_ANSWER_ONLY_ME, "FAR", false, 0, 5000, 0, &out);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m); /* far east: on the right edge */
    CHECK_EQ_INT(px_rgb(MAP_VIEW_X + MAP_COLS * MAP_PX - 3, MAP_ARROW_Y), waypoint_rgb(1));
    m = mk("BOB", 2, NET_MARK_LIVE | NET_MARK_SHARED, "B");
    m.x = -20;
    m.z = 10;
    waypoints_heard(waypoints_live(), &m);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m); /* another's: an open square */
    CHECK_EQ_INT(px_rgb(MAP_ARROW_X - 20 * MAP_PX + 2, MAP_ARROW_Y + 10 * MAP_PX), waypoint_rgb(2));
    CHECK_EQ_INT(px_rgb(MAP_ARROW_X - 20 * MAP_PX, MAP_ARROW_Y + 10 * MAP_PX) == waypoint_rgb(2), 0);
    s_m.wp = true; /* the MARK button lit */
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_rgb(MAP_WP_X + 1, MAP_BTN_Y + 1), (BAG_OPEN_R << 16) | (BAG_OPEN_G << 8) | BAG_OPEN_B);
    s_m.wp = false;
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px_rgb(MAP_WP_X + 1, MAP_BTN_Y + 1), (SAVEUI_R << 16) | (SAVEUI_G << 8) | SAVEUI_B);
    waypoints_clear(waypoints_live());
}

void test_ui1_waypoint(void)
{
    answers();
    heard();
    saved();
    touches();
    drawn();
}
