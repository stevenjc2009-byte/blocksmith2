#include "save_prefs.h"

#include <string.h>

#include "save_internal.h"
#include "save_io.h"
#include "settings.h" /* FEAT-11: SETTINGS_FOV_* */

/* prefs.dat (save_prefs.h). */

#define PREFS_HINTS_AT 8
#define PREFS_TEXT_AT 9 /* FEAT-2: 1 LARGE TEXT on; anything else off */
#define PREFS_FOV_AT 10 /* FEAT-11: degrees; out of range (0 too) is the default */
#define PREFS_DEAD_AT 11 /* FEAT-3: the same */

static uint8_t s_card[SAVE_PREFS_SIZE]; /* the prefs last read or written, packed */
static bool s_card_known;               /* s_card is set (not: out of the box) */

void save_prefs_default(SaveSettings *s)
{
    s->hints = 0; /* FEAT-1: none seen */
    s->big_text = 0;
    s->fov = SETTINGS_FOV_DEFAULT;
    s->dead = SETTINGS_DEAD_DEFAULT;
}

void save_prefs_pack(const SaveSettings *s, uint8_t out[SAVE_PREFS_SIZE])
{
    memset(out, 0, SAVE_PREFS_SIZE);
    out[PREFS_HINTS_AT] = s->hints;
    out[PREFS_TEXT_AT] = s->big_text == 1;
    out[PREFS_FOV_AT] = s->fov;
    out[PREFS_DEAD_AT] = s->dead;
    seal_as(out, SAVE_PREFS_SIZE, "BS2P", SAVE_PREFS_VERSION);
}

bool save_prefs_unpack(const uint8_t *in, size_t n, SaveSettings *s)
{
    if (n != SAVE_PREFS_SIZE || !sealed_as(in, n, "BS2P", SAVE_PREFS_VERSION))
        return false;
    s->hints = in[PREFS_HINTS_AT];
    s->big_text = in[PREFS_TEXT_AT] == 1;
    s->fov = in[PREFS_FOV_AT] >= SETTINGS_FOV_MIN && in[PREFS_FOV_AT] <= SETTINGS_FOV_MAX ? in[PREFS_FOV_AT]
                                                                                       : SETTINGS_FOV_DEFAULT;
    s->dead = in[PREFS_DEAD_AT] >= SETTINGS_DEAD_MIN && in[PREFS_DEAD_AT] <= SETTINGS_DEAD_MAX ? in[PREFS_DEAD_AT]
                                                                                          : SETTINGS_DEAD_DEFAULT;
    return true;
}

bool save_prefs_changed(const SaveSettings *s)
{
    SaveSettings d;
    uint8_t buf[SAVE_PREFS_SIZE];

    if (!s_card_known) {
        save_prefs_default(&d);
        save_prefs_mark(&d);
    }
    save_prefs_pack(s, buf);
    return memcmp(buf, s_card, sizeof buf) != 0;
}

void save_prefs_mark(const SaveSettings *s)
{
    save_prefs_pack(s, s_card);
    s_card_known = true;
}

void save_prefs_forget(void)
{
    s_card_known = false;
}

static bool prefs_ok(const uint8_t *buf, long n, void *arg)
{
    SaveSettings probe = *(SaveSettings *)arg;

    if (n < 0 || !save_prefs_unpack(buf, (size_t)n, &probe))
        return false;
    *(SaveSettings *)arg = probe;
    return true;
}

void save_prefs_read(const char *root, SaveSettings *s)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_PREFS_SIZE];

    save_prefs_default(s);
    if (save_join(path, root, "prefs.dat"))
        save_read_file(path, buf, sizeof buf, prefs_ok, s);
    save_prefs_mark(s);
}

bool save_prefs_write(const char *root, const SaveSettings *s)
{
    char path[SAVE_PATH_MAX];
    uint8_t buf[SAVE_PREFS_SIZE];

    save_prefs_pack(s, buf);
    if (!save_join(path, root, "prefs.dat") || !save_write_file(path, buf, sizeof buf))
        return false;
    save_prefs_mark(s);
    return true;
}
