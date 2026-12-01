#include <string.h>

#include "outfit.h"
#include "save.h"
#include "save_internal.h"
#include "save_io.h"
#include "settings.h"
#include "test.h"
#include "test_backup_files.h"

/* Row 7-09: the look kept in settings.dat, version 7 (56 bytes: version
 * 6's 45 then the look's 7, then the CRC). Every older version still
 * reads, with the look out of the box; a look out of range is turned down
 * on reading and never written. */

#define ROOT "build-host/outfitsave"
#define OUTFIT_AT 45

static void kept_with_look(SaveSettings *k)
{
    Settings s;
    int p;

    settings_init(&s);
    memset(k, 0, sizeof *k);
    for (p = 0; p < OUTFIT_PARTS; p++) /* the last choice of each */
        s.outfit[p] = (uint8_t)(outfit_count(p) - 1);
    strcpy(s.pack, "Mine");
    s.view = STREAM_VIEW_MIN;
    settings_keep(&s, k);
    k->last = 3;
}

static int is_default(const uint8_t ch[OUTFIT_PARTS])
{
    uint8_t d[OUTFIT_PARTS];

    outfit_default(d);
    return memcmp(ch, d, sizeof d) == 0;
}

static void test_v7(void)
{
    uint8_t buf[SAVE_SETTINGS_SIZE];
    SaveSettings k, out;
    Settings s;
    int p;

    CHECK_EQ_INT(SAVE_SETTINGS_SIZE, 56);
    CHECK_EQ_INT(SAVE_SETTINGS_SIZE_V6, 49);
    kept_with_look(&k);
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(memcmp(buf, "BS2S", 4) == 0 && buf[4] == 7 && buf[5] == 0, 1);
    for (p = 0; p < OUTFIT_PARTS; p++)
        CHECK_EQ_INT(buf[OUTFIT_AT + p], outfit_count(p) - 1);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(memcmp(out.outfit, k.outfit, sizeof k.outfit), 0);
    CHECK_EQ_INT(strcmp(out.pack, "Mine") == 0 && out.view == STREAM_VIEW_MIN && out.last == 3, 1);
    /* Back into the settings, and through the SD card's file. */
    settings_init(&s);
    settings_take(&s, &out);
    CHECK_EQ_INT(memcmp(s.outfit, k.outfit, sizeof k.outfit), 0);
    wipe(ROOT);
    CHECK_EQ_INT(save_make_dirs(ROOT), 1);
    CHECK_EQ_INT(save_settings_write(ROOT, &k), 1);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_settings_read(ROOT, &out), 1);
    CHECK_EQ_INT(memcmp(out.outfit, k.outfit, sizeof k.outfit), 0);
    wipe(ROOT);
    /* A choice past its list's end: the file is turned down. */
    for (p = 0; p < OUTFIT_PARTS; p++) {
        save_settings_pack(&k, buf);
        buf[OUTFIT_AT + p] = (uint8_t)outfit_count(p);
        seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
        CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
        buf[OUTFIT_AT + p] = (uint8_t)(outfit_count(p) - 1);
        seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 7u);
        CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    }
    /* A look never set (out of range) is written as the default one. */
    memset(k.outfit, 0xEE, sizeof k.outfit);
    save_settings_pack(&k, buf);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 1);
    CHECK_EQ_INT(is_default(out.outfit), 1);
    /* ...and settings_take() turns it down, keeping its own. */
    settings_init(&s);
    s.outfit[OUTFIT_SHOES] = 1;
    settings_take(&s, &k);
    CHECK_EQ_INT(s.outfit[OUTFIT_SHOES], 1);
    /* Other versions at this size, and this version at another, are turned down. */
    kept_with_look(&k);
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 6u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE, "BS2S", 8u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE, &out), 0);
    seal_as(buf, SAVE_SETTINGS_SIZE_V6, "BS2S", 7u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V6, &out), 0);
}

/* Version 6 (row 7-12) and older read, with the look out of the box. */
static void test_old(void)
{
    static const struct { int size, version; } old[] = {
        { SAVE_SETTINGS_SIZE_V6, 6 }, { SAVE_SETTINGS_SIZE_V5, 5 }, { SAVE_SETTINGS_SIZE_V4, 4 },
        { SAVE_SETTINGS_SIZE_V3, 3 }, { SAVE_SETTINGS_SIZE_V2, 2 }, { SAVE_SETTINGS_SIZE_V1, 1 },
    };
    uint8_t buf[SAVE_SETTINGS_SIZE];
    SaveSettings k, out;
    Settings s;
    int i;

    kept_with_look(&k);
    for (i = 0; i < (int)(sizeof old / sizeof old[0]); i++) {
        save_settings_pack(&k, buf); /* the first bytes are laid out alike */
        if (old[i].size <= 21)
            buf[16] &= 3;
        seal_as(buf, (size_t)old[i].size, "BS2S", (uint32_t)old[i].version);
        memset(&out, 0xEE, sizeof out);
        CHECK_EQ_INT(save_settings_unpack(buf, (size_t)old[i].size, &out), 1);
        CHECK_EQ_INT(is_default(out.outfit), 1);
        CHECK_EQ_INT(out.view == STREAM_VIEW_MIN && out.last == 3, 1);
        settings_init(&s);
        s.outfit[OUTFIT_HAIR] = 2;
        settings_take(&s, &out);
        CHECK_EQ_INT(is_default(s.outfit), 1);
    }
    /* Version 6's pack name still reads from a version 6 file. */
    save_settings_pack(&k, buf);
    seal_as(buf, SAVE_SETTINGS_SIZE_V6, "BS2S", 6u);
    CHECK_EQ_INT(save_settings_unpack(buf, SAVE_SETTINGS_SIZE_V6, &out), 1);
    CHECK_EQ_INT(strcmp(out.pack, "Mine"), 0);
}

void test_outfit_save(void)
{
    test_v7();
    test_old();
}
