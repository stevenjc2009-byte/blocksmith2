#include <string.h>

#include "armor.h"
#include "save.h"
#include "save_armor.h"
#include "save_internal.h"
#include "test.h"
#include "test_backup_files.h"
#include "weather.h"

/* PLAY-1: armor.dat in a backup (copied, put back, a damaged one left out),
 * as test_save_achieve.c does for achievements.dat. */

#define ROOT "build-host/armorbk"

static SaveWorld s_sw;
static uint8_t s_buf[SAVE_ARMOR_SIZE], s_got[SAVE_ARMOR_SIZE + 8];

void test_armor_bk(void)
{
    SaveInfo info;
    Armor a;
    long got;
    int p;

    armor_init(&a);
    for (p = 0; p < ARMOR_PLACES; p++)
        a.worn[p] = armor_item(ARMOR_IRON, p);
    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    save_armor_pack(&a, s_buf);
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/armor.dat", s_buf, SAVE_ARMOR_SIZE), 1);
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&s_sw, &info), 1);
    save_world_close(&s_sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(ROOT "/backups/1/armor.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == SAVE_ARMOR_SIZE && memcmp(s_got, s_buf, SAVE_ARMOR_SIZE) == 0, 1);
    remove(ROOT "/worlds/1/armor.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(ROOT "/worlds/1/armor.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == SAVE_ARMOR_SIZE && memcmp(s_got, s_buf, SAVE_ARMOR_SIZE) == 0, 1);
    s_buf[14] ^= 1; /* damaged */
    CHECK_EQ_INT(file_write(ROOT "/worlds/1/armor.dat", s_buf, SAVE_ARMOR_SIZE), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(ROOT "/backups/1/armor.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}
