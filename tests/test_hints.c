#include <stdlib.h>
#include <string.h>

#include "font.h"
#include "hints.h"
#include "save_io.h"
#include "save_job.h"
#include "save_prefs.h"
#include "settings.h"
#include "test.h"
#include "test_backup_files.h"

/* FEAT-1 (v0.4.0): first-time hints (hints.h), kept in prefs.dat
 * (save_prefs.h). */

static HintsFrame frame(bool bag, bool craft, bool bed, bool night)
{
    HintsFrame f;

    f.survival = true;
    f.bag = bag;
    f.craft = craft;
    f.bed = bed;
    f.night = night;
    return f;
}

static void test_bag_shows_once(void)
{
    Hints h;
    uint8_t seen = 0;
    HintsFrame f = frame(false, false, false, false);
    int i;

    hints_init(&h);
    CHECK_EQ_INT(hints_step(&h, &seen, &f, 0.03f), 0); /* nothing open: nothing */
    CHECK_EQ_INT(h.showing, HINTS_NONE);
    f.bag = true;
    CHECK_EQ_INT(hints_step(&h, &seen, &f, 0.03f), 1); /* the bag opens: its hint, kept */
    CHECK_EQ_INT(h.showing, HINT_BAG);
    CHECK_EQ_INT(seen, 1 << HINT_BAG);
    for (i = 0; i < (int)(HINTS_SHOW_S / 0.1f) - 2; i++)
        hints_step(&h, &seen, &f, 0.1f);
    CHECK_EQ_INT(h.showing, HINT_BAG); /* still up just before its time */
    for (i = 0; i < 4; i++)
        hints_step(&h, &seen, &f, 0.1f);
    CHECK_EQ_INT(h.showing, HINTS_NONE); /* then gone, and not again with the bag still open */
    for (i = 0; i < 200; i++) {
        f.bag = (i & 1) != 0; /* open and shut, over and over */
        CHECK_EQ_INT(hints_step(&h, &seen, &f, 0.1f), 0);
    }
    CHECK_EQ_INT(h.showing, HINTS_NONE);
}

static void test_one_at_a_time(void)
{
    Hints h;
    uint8_t seen = 0;
    HintsFrame f = frame(true, false, false, true); /* the bag open at night */
    int i;

    hints_init(&h);
    hints_step(&h, &seen, &f, 0.03f);
    CHECK_EQ_INT(h.showing, HINT_BAG);
    CHECK_EQ_INT(seen, 1 << HINT_BAG); /* night waits */
    hints_step(&h, &seen, &f, 0.1f);
    CHECK_EQ_INT(h.showing, HINT_BAG); /* still the bag's turn */
    CHECK_EQ_INT(seen, 1 << HINT_BAG);
    for (i = 0; i < (int)(HINTS_SHOW_S / 0.1f) + 2; i++)
        hints_step(&h, &seen, &f, 0.1f);
    CHECK_EQ_INT(h.showing, HINT_NIGHT); /* then night's turn */
    CHECK_EQ_INT(seen, (1 << HINT_BAG) | (1 << HINT_NIGHT));
}

static void test_bed_only_when_got(void)
{
    Hints h;
    uint8_t seen = 0;
    HintsFrame f = frame(false, false, true, false); /* a loaded world that has a bed */
    int i;

    hints_init(&h);
    for (i = 0; i < 10; i++)
        hints_step(&h, &seen, &f, 0.1f);
    CHECK_EQ_INT(h.showing, HINTS_NONE);
    CHECK_EQ_INT(seen, 0);
    f.bed = false; /* died, bed gone */
    hints_step(&h, &seen, &f, 0.1f);
    f.bed = true; /* a new bed */
    hints_step(&h, &seen, &f, 0.1f);
    CHECK_EQ_INT(h.showing, HINT_BED);
    CHECK_EQ_INT(seen, 1 << HINT_BED);
}

static void test_seen_and_creative(void)
{
    Hints h;
    uint8_t seen = HINTS_ALL;
    HintsFrame f = frame(true, true, false, true);

    hints_init(&h);
    CHECK_EQ_INT(hints_step(&h, &seen, &f, 0.1f), 0); /* all seen before: none */
    CHECK_EQ_INT(h.showing, HINTS_NONE);
    seen = 0;
    f.survival = false;
    CHECK_EQ_INT(hints_step(&h, &seen, &f, 0.1f), 0); /* creative: none */
    CHECK_EQ_INT(seen, 0);
    f.survival = true;
    CHECK_EQ_INT(hints_step(&h, &seen, &f, 0.1f), 1);
    CHECK_EQ_INT(h.showing, HINT_BAG); /* the bag first, then the grid */
}

static void test_lines_fit(void)
{
    int i, l;

    for (i = 0; i < HINT_COUNT; i++)
        for (l = 0; l < 2; l++) {
            const char *t = hints_line(i, l);
            const char *c;
            int bad = 0;

            CHECK_EQ_INT(strlen(t) > 0 && strlen(t) < HINTS_LINE, 1);
            CHECK_EQ_INT(font_text_width(t, 2) + 2 * HINTS_PAD <= 400, 1);
            for (c = t; *c; c++)
                bad += *c != ' ' && font_glyph_index(*c) < 0;
            CHECK_EQ_INT(bad, 0); /* every letter in the font */
        }
    CHECK_EQ_INT(HINTS_Y + 2 * HINTS_PAD + 2 * 2 * FONT_H + HINTS_GAP <= 240, 1);
}

static void test_draw(void)
{
    static unsigned char buf[400 * 240 * 3];
    Hints h;
    int lit = 0, outside = 0, i;

    hints_init(&h);
    memset(buf, 0, sizeof buf);
    hints_draw_bgr8(buf, 400, 240, &h);
    for (i = 0; i < (int)sizeof buf; i++)
        outside += buf[i] != 0;
    CHECK_EQ_INT(outside, 0); /* none showing: the picture untouched */
    h.showing = HINT_NIGHT;
    hints_draw_bgr8(buf, 400, 240, &h);
    for (i = 0; i < (int)sizeof buf; i++)
        lit += buf[i] != 0;
    CHECK_EQ_INT(lit > 1000, 1);
}

static void test_prefs_file(void)
{
    SaveSettings s, back;
    uint8_t buf[SAVE_PREFS_SIZE];

    memset(&s, 0, sizeof s);
    s.hints = (1 << HINT_BAG) | (1 << HINT_NIGHT);
    save_prefs_pack(&s, buf);
    memset(&back, 0, sizeof back);
    back.hints = 0xFF;
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 1);
    CHECK_EQ_INT(back.hints, (1 << HINT_BAG) | (1 << HINT_NIGHT));
    buf[8] ^= 4; /* the CRC no longer fits */
    back.hints = 0x77;
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf, &back), 0);
    CHECK_EQ_INT(back.hints, 0x77); /* untouched */
    CHECK_EQ_INT(save_prefs_unpack(buf, sizeof buf - 1, &back), 0);
    save_prefs_default(&back);
    CHECK_EQ_INT(back.hints, 0);
}

/* A card from before prefs.dat: settings.dat reads as it did, every hint
 * still to come. */
static void test_prefs_missing(void)
{
    SaveSettings s;
    Settings set;

    memset(&s, 0x5A, sizeof s);
    save_prefs_read("build-host/feat1-no-such-root", &s);
    CHECK_EQ_INT(s.hints, 0);
    settings_init(&set);
    CHECK_EQ_INT(set.hints, 0);
    set.hints = 5;
    settings_keep(&set, &s);
    CHECK_EQ_INT(s.hints, 5);
    s.hints = 9;
    settings_take(&set, &s);
    CHECK_EQ_INT(set.hints, 9);
}

#define PREFS_ROOT "build-host/feat1prefs"

static bool on_card(const char *name)
{
    char path[SAVE_PATH_MAX];
    uint8_t b[64];

    return save_join(path, PREFS_ROOT, name) && file_read(path, b, sizeof b) > 0;
}

/* Through the card: settings.dat as it was (v7, 56 bytes), prefs.dat only
 * once a hint is seen, and a save with the prefs standing still costs the
 * card no more than before v0.4.0. */
static void test_prefs_card(void)
{
    SaveSettings s, back;
    static Settings set;
    long before;

    wipe(PREFS_ROOT);
    CHECK_EQ_INT(save_make_dirs(PREFS_ROOT), 1);
    memset(&s, 0, sizeof s);
    settings_init(&set);
    settings_keep(&set, &s); /* a card the game itself would write */
    s.view = 3;
    save_prefs_read(PREFS_ROOT, &s); /* a card with neither: out of the box */
    CHECK_EQ_INT(save_prefs_changed(&s), 0);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    CHECK_EQ_INT(save_settings_write(PREFS_ROOT, &s), 1);
    CHECK_EQ_INT(on_card("settings.dat"), 1);
    CHECK_EQ_INT(on_card("prefs.dat"), 0); /* nothing seen: no file */
    before = g_save_cost.opens;
    memset(&back, 0x33, sizeof back);
    CHECK_EQ_INT(save_settings_read(PREFS_ROOT, &back), 1); /* the old card loads */
    CHECK_EQ_INT(back.view == 3 && back.hints == 0, 1);
    s.hints = 1 << HINT_NIGHT;
    CHECK_EQ_INT(save_prefs_changed(&s), 1);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    CHECK_EQ_INT(save_settings_write(PREFS_ROOT, &s), 1);
    CHECK_EQ_INT(g_save_cost.opens > before, 1);
    CHECK_EQ_INT(on_card("prefs.dat"), 1);
    CHECK_EQ_INT(save_prefs_changed(&s), 0);
    memset(&g_save_cost, 0, sizeof g_save_cost);
    CHECK_EQ_INT(save_settings_write(PREFS_ROOT, &s), 1);
    CHECK_EQ_INT(g_save_cost.opens, before); /* standing still: settings.dat only */
    memset(&back, 0, sizeof back);
    CHECK_EQ_INT(save_settings_read(PREFS_ROOT, &back), 1);
    CHECK_EQ_INT(back.view == 3 && back.hints == (1 << HINT_NIGHT), 1);
    wipe(PREFS_ROOT);
    save_prefs_read(PREFS_ROOT, &back); /* the next tests start out of the box */
    CHECK_EQ_INT(back.hints, 0);
}

/* The background save (save_job.c) takes prefs.dat only when they moved. */
static int job_files(const SaveSettings *s, bool *prefs)
{
    static SaveJob j;
    SaveInfo info;
    int i, n;

    memset(&info, 0, sizeof info);
    save_job_take(&j, NULL, NULL, NULL, NULL, &info, PREFS_ROOT, s); /* no world: the root's files */
    *prefs = false;
    for (i = 0; i < j.n; i++) {
        size_t l = strlen(j.file[i].path);

        *prefs |= l >= 9 && strcmp(j.file[i].path + l - 9, "prefs.dat") == 0;
        free(j.file[i].data);
    }
    n = j.n;
    j.n = 0;
    return n;
}

static void test_prefs_job(void)
{
    SaveSettings s;
    bool prefs;

    memset(&s, 0, sizeof s);
    save_prefs_read(PREFS_ROOT, &s);
    CHECK_EQ_INT(job_files(&s, &prefs), 1); /* settings.dat, as before */
    CHECK_EQ_INT(prefs, 0);
    s.hints = 1 << HINT_BAG;
    CHECK_EQ_INT(job_files(&s, &prefs), 2);
    CHECK_EQ_INT(prefs, 1);
    CHECK_EQ_INT(job_files(&s, &prefs), 1); /* on its way already */
    CHECK_EQ_INT(prefs, 0);
    save_prefs_forget(); /* that save failed: tried again */
    CHECK_EQ_INT(job_files(&s, &prefs), 2);
    CHECK_EQ_INT(prefs, 1);
    s.hints = 0;
    save_prefs_mark(&s); /* the next tests start out of the box */
}

void test_hints(void)
{
    test_bag_shows_once();
    test_one_at_a_time();
    test_bed_only_when_got();
    test_seen_and_creative();
    test_lines_fit();
    test_draw();
    test_prefs_file();
    test_prefs_missing();
    test_prefs_card();
    test_prefs_job();
}
