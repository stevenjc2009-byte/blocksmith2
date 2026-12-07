#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "bed.h"
#include "block.h"
#include "camera.h"
#include "hotbar.h"
#include "player.h"
#include "playsave.h"
#include "save.h"
#include "save_internal.h"
#include "sky.h"
#include "survival.h"
#include "test.h"
#include "under.h"
#include "weather.h"
#include "world.h"

/* Row 5-10: sleeping in a bed. L on either half makes it the player's bed
 * and, at night, the time jumps to sunrise (bed.h); dying brings the
 * player back beside it while it stands (bed_spawn()); world.dat version 9
 * keeps it (save.h). The bed itself: test_bed.c and test_bed_use.c. */

#define L 64 /* the height the scenes stand at */
#define BED_AT (SAVE_INFO_SIZE_V8 - 4) /* the bed's bytes: after version 8's, before the CRC */

static World s_w;

static void sleep_night(void)
{
    SkyLook look;
    float dark;

    CHECK_EQ_INT(bed_night(BED_NIGHT_FROM), 1);
    CHECK_EQ_INT(bed_night(BED_NIGHT_FROM - 0.001f), 0);
    CHECK_EQ_INT(bed_night(BED_NIGHT_TO - 0.001f), 1);
    CHECK_EQ_INT(bed_night(BED_NIGHT_TO), 0);
    CHECK_EQ_INT(bed_night(0.75f), 1);  /* midnight */
    CHECK_EQ_INT(bed_night(0.5f), 0);   /* sunset itself */
    CHECK_EQ_INT(bed_night(0.25f), 0);  /* noon */
    CHECK_EQ_INT(bed_night(BED_MORNING), 0); /* waking up, no second sleep at once */
    /* Night for a bed is when the light has mostly gone (sky.h). */
    dark = SKY_NIGHT_LIGHT + 0.15f * (1.0f - SKY_NIGHT_LIGHT);
    sky_look(BED_NIGHT_FROM, &look);
    CHECK_EQ_INT(look.light < dark, 1);
    sky_look(BED_NIGHT_TO - 0.001f, &look);
    CHECK_EQ_INT(look.light < dark, 1);
    sky_look(BED_NIGHT_FROM - 0.03f, &look);
    CHECK_EQ_INT(look.light > dark, 1);
    /* Waking is at sunrise: the sun on the horizon, coming up. */
    sky_look(BED_MORNING, &look);
    CHECK_NEAR(look.sun[1], 0.0f, 1e-3f);
    sky_look(BED_MORNING + 0.01f, &look);
    CHECK_EQ_INT(look.sun[1] > 0.0f, 1);
}

static void sleep_use(void)
{
    Survival s;
    float t;

    survival_init(&s, (float)L);
    CHECK_EQ_INT(s.bed, 0);
    s.health = 5;
    s.food = 7;
    t = 0.75f; /* at night: sleeps till sunrise, the next day (overnight 11-30) */
    CHECK_EQ_INT(bed_use(&s, &t, 3, L, -2), 1);
    CHECK_NEAR(t, 1.0f + BED_MORNING, 1e-6f);
    CHECK_EQ_INT(s.bed, 1);
    CHECK_EQ_INT(s.bed_x, 3);
    CHECK_EQ_INT(s.bed_y, L);
    CHECK_EQ_INT(s.bed_z, -2);
    CHECK_EQ_INT(s.health, 5); /* nothing else changes */
    CHECK_EQ_INT(s.food, 7);
    t = 0.3f; /* in the day: only the bed, and the newest one */
    CHECK_EQ_INT(bed_use(&s, &t, 7, L + 1, 9), 0);
    CHECK_NEAR(t, 0.3f, 0.0f);
    CHECK_EQ_INT(s.bed, 1);
    CHECK_EQ_INT(s.bed_x, 7);
    CHECK_EQ_INT(s.bed_y, L + 1);
    CHECK_EQ_INT(s.bed_z, 9);
    t = BED_NIGHT_FROM - 0.001f;
    CHECK_EQ_INT(bed_use(&s, &t, 7, L + 1, 9), 0);
    CHECK_NEAR(t, BED_NIGHT_FROM - 0.001f, 0.0f);
    t = BED_NIGHT_TO - 0.001f;
    CHECK_EQ_INT(bed_use(&s, &t, 7, L + 1, 9), 1);
    CHECK_NEAR(t, 1.0f + BED_MORNING, 1e-6f);
    t = 5.75f; /* a later night of the moon's cycle: the day after */
    CHECK_EQ_INT(bed_use(&s, &t, 7, L + 1, 9), 1);
    CHECK_NEAR(t, 6.0f + BED_MORNING, 1e-5f);
    t = 7.75f; /* the cycle's last night: round to its first day */
    CHECK_EQ_INT(bed_use(&s, &t, 7, L + 1, 9), 1);
    CHECK_NEAR(t, BED_MORNING, 1e-5f);
    t = 3.3f; /* a later day: no sleep */
    CHECK_EQ_INT(bed_use(&s, &t, 7, L + 1, 9), 0);
    /* A bed below does nothing, by day or night; one above works. */
    t = 0.75f;
    CHECK_EQ_INT(bed_use_in(UNDER_BELOW, &s, &t, 1, L, 1), 0);
    CHECK_NEAR(t, 0.75f, 0.0f);
    CHECK_EQ_INT(s.bed == 1 && s.bed_x == 7 && s.bed_y == L + 1 && s.bed_z == 9, 1);
    CHECK_EQ_INT(bed_use_in(UNDER_OVER, &s, &t, 7, L + 1, 9), 1);
    /* Respawning keeps the bed; a new world has none. */
    survival_respawn(&s, 70.0f);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
    CHECK_EQ_INT(s.food, SURVIVAL_MAX);
    CHECK_EQ_INT(s.bed, 1);
    CHECK_EQ_INT(s.bed_x, 7);
    CHECK_EQ_INT(s.bed_y, L + 1);
    CHECK_EQ_INT(s.bed_z, 9);
    survival_init(&s, 70.0f);
    CHECK_EQ_INT(s.bed, 0);
    CHECK_EQ_INT(s.bed_x | s.bed_y | s.bed_z, 0);
}

/* A floor, and a bed facing k 0 (its head one step -x from its foot) with
 * its foot at (0, L, 0). */
static void bed_room(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -6; z <= 6; z++)
        for (x = -6; x <= 6; x++)
            world_set(&s_w, x, L - 1, z, BLOCK_STONE);
    world_set(&s_w, 0, L, 0, BLOCK_BED);
    world_set(&s_w, -1, L, 0, BLOCK_BED + 4);
}

/* bed_spawn() for a bed at (x, y, z): 1 with the feet put in p, 0 with p
 * left at (99, 99, 99). */
static int spawn_at(Survival *s, int x, int y, int z, Player *p)
{
    Player far = { 99.0f, 99.0f, 99.0f, -2.0f, true };

    s->bed = true;
    s->bed_x = x;
    s->bed_y = y;
    s->bed_z = z;
    *p = far;
    return bed_spawn(s, &s_w, p);
}

static void wall(int x, int z)
{
    world_set(&s_w, x, L, z, BLOCK_STONE);
}

static void spawn_beside(void)
{
    Survival s;
    Player p;

    survival_init(&s, (float)L);
    bed_room();
    CHECK_EQ_INT(block_bed_face(BLOCK_BED), FACE_NEG_X); /* the scene is as above */
    /* Beside the half L was pressed on: the foot's +x side, then the head's -x. */
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.x, 1.5f, 0.0f);
    CHECK_NEAR(p.y, (float)L, 0.0f);
    CHECK_NEAR(p.z, 0.5f, 0.0f);
    CHECK_NEAR(p.vy, 0.0f, 0.0f);
    CHECK_EQ_INT(p.on_ground, 0);
    CHECK_EQ_INT(player_fits(&s_w, p.x, p.y, p.z), 1);
    CHECK_EQ_INT(s.bed, 1);
    CHECK_EQ_INT(spawn_at(&s, -1, L, 0, &p), 1);
    CHECK_NEAR(p.x, -1.5f, 0.0f);
    CHECK_NEAR(p.z, 0.5f, 0.0f);
    /* No spot where the feet have no ground or are in water, or the head
     * is in water or has no room: the foot's free sides each one of those,
     * so the head half's sides are next. */
    world_set(&s_w, 1, L - 1, 0, BLOCK_AIR);
    world_set(&s_w, 0, L, 1, BLOCK_WATER);
    world_set(&s_w, 0, L + 1, -1, BLOCK_WATER);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.x, -1.5f, 0.0f);
    CHECK_NEAR(p.z, 0.5f, 0.0f);
    wall(-2, 0);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.x, -0.5f, 0.0f);
    CHECK_NEAR(p.z, 1.5f, 0.0f);
    world_set(&s_w, -1, L + 1, 1, BLOCK_STONE); /* no head room */
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.z, -0.5f, 0.0f);
    CHECK_NEAR(p.y, (float)L, 0.0f);
    wall(-1, -1);
    /* Every side shut: up on the bed, the half L was pressed on first. */
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.x, 0.5f, 0.0f);
    CHECK_NEAR(p.y, (float)(L + 1), 0.0f);
    CHECK_NEAR(p.z, 0.5f, 0.0f);
    CHECK_EQ_INT(player_fits(&s_w, p.x, p.y, p.z), 1);
    world_set(&s_w, 0, L + 2, 0, BLOCK_STONE);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.x, -0.5f, 0.0f);
    CHECK_NEAR(p.y, (float)(L + 1), 0.0f);
    world_set(&s_w, -1, L + 2, 0, BLOCK_STONE);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 0);
    CHECK_EQ_INT(s.bed, 0);
    CHECK_NEAR(p.y, 99.0f, 0.0f);
}

static void spawn_gone(void)
{
    Survival s;
    Player p;

    survival_init(&s, (float)L);
    bed_room();
    s.bed = false; /* no bed: nothing */
    p.x = 99.0f;
    CHECK_EQ_INT(bed_spawn(&s, &s_w, &p), 0);
    CHECK_NEAR(p.x, 99.0f, 0.0f);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    world_set(&s_w, 0, L, 0, BLOCK_STONE); /* the bed broken, something else there */
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 0);
    CHECK_EQ_INT(s.bed, 0);
    CHECK_NEAR(p.x, 99.0f, 0.0f);
    world_set(&s_w, 0, L, 0, BLOCK_AIR);
    world_set(&s_w, -1, L, 0, BLOCK_AIR);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 0);
    CHECK_EQ_INT(spawn_at(&s, 0, WORLD_HEIGHT, 0, &p), 0); /* out of the world */
    CHECK_EQ_INT(spawn_at(&s, 0, -1, 0, &p), 0);
    CHECK_EQ_INT(s.bed, 0);
    CHECK_EQ_INT(spawn_at(&s, 100000, L, 0, &p), 0); /* a chunk not loaded */
    CHECK_EQ_INT(s.bed, 0);
    /* Another bed put in its cell since counts, whichever way it faces. */
    world_set(&s_w, 0, L, 0, BLOCK_BED + 4);
    world_set(&s_w, 1, L, 0, BLOCK_BED);
    CHECK_EQ_INT(block_bed_face(BLOCK_BED + 4), FACE_POS_X);
    CHECK_EQ_INT(spawn_at(&s, 0, L, 0, &p), 1);
    CHECK_NEAR(p.x, -0.5f, 0.0f); /* the head's +x side is the foot */
    CHECK_NEAR(p.z, 0.5f, 0.0f);
}

/* A world.dat's worth of game: the player, nothing held, a bed. */
static void sample(SaveInfo *info)
{
    memset(info, 0, sizeof *info);
    info->seed = 5u;
    info->y = 70.0f;
    info->daytime = 0.25f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_NORMAL;
    memset(info->hotbar, BLOCK_AIR, sizeof info->hotbar);
    memset(info->bag, BLOCK_AIR, sizeof info->bag);
    info->health = SURVIVAL_MAX;
    info->food = SURVIVAL_MAX;
    info->bed = 1;
    info->bed_x = -123456;
    info->bed_y = 70;
    info->bed_z = 98765;
    info->xp_level = info->xp_points = 0; /* sto- */
}

/* buf with byte at set to v, resealed, read back: 1 if it reads. */
static int reads_with(const uint8_t *buf, int at, uint8_t v, SaveInfo *out)
{
    uint8_t bad[SAVE_INFO_SIZE];

    memcpy(bad, buf, SAVE_INFO_SIZE);
    bad[at] = v;
    seal_as(bad, SAVE_INFO_SIZE, "BS2W", 12u); /* MECH-1/27: version 12 */
    return save_info_unpack(bad, SAVE_INFO_SIZE, out);
}

static void save_bed(void)
{
    SaveInfo info, out;
    uint8_t buf[SAVE_INFO_SIZE], v8[SAVE_INFO_SIZE_V8];

    CHECK_EQ_INT(SAVE_INFO_SIZE_V9, SAVE_INFO_SIZE_V8 + 13);
    CHECK_EQ_INT(SAVE_INFO_SIZE_V10, SAVE_INFO_SIZE_V9 + HOTBAR_SLOTS + BAG_SLOTS); /* overnight 11-30: ids */
    sample(&info);
    save_info_pack(&info, buf);
    CHECK_EQ_INT(get32(buf + 4), 12); /* MECH-1/27 */
    CHECK_EQ_INT(buf[BED_AT], 1);
    CHECK_EQ_INT((int32_t)get32(buf + BED_AT + 1), -123456);
    CHECK_EQ_INT((int32_t)get32(buf + BED_AT + 5), 70);
    CHECK_EQ_INT((int32_t)get32(buf + BED_AT + 9), 98765);
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, SAVE_INFO_SIZE, &out), 1);
    CHECK_EQ_INT(out.version, 12);
    CHECK_EQ_INT(out.bed, 1);
    CHECK_EQ_INT(out.bed_x, -123456);
    CHECK_EQ_INT(out.bed_y, 70);
    CHECK_EQ_INT(out.bed_z, 98765);
    /* The flag is 0 or 1; the height inside the world. */
    CHECK_EQ_INT(reads_with(buf, BED_AT, 2, &out), 0);
    CHECK_EQ_INT(reads_with(buf, BED_AT + 5, 0xFF, &out), 0); /* y 0x000000FF: 255 */
    CHECK_EQ_INT(reads_with(buf, BED_AT + 8, 0xFF, &out), 0); /* y negative */
    CHECK_EQ_INT(reads_with(buf, BED_AT + 5, (uint8_t)(WORLD_HEIGHT - 1), &out), 1);
    CHECK_EQ_INT(out.bed_y, WORLD_HEIGHT - 1);
    CHECK_EQ_INT(reads_with(buf, BED_AT + 5, 0, &out), 1);
    CHECK_EQ_INT(out.bed_y, 0);
    if (WORLD_HEIGHT < 256)
        CHECK_EQ_INT(reads_with(buf, BED_AT + 5, (uint8_t)WORLD_HEIGHT, &out), 0);
    /* No bed: whatever follows the flag reads as 0. */
    CHECK_EQ_INT(reads_with(buf, BED_AT, 0, &out), 1);
    CHECK_EQ_INT(out.bed, 0);
    CHECK_EQ_INT(out.bed_x | out.bed_y | out.bed_z, 0);
    info.bed = 0;
    info.bed_x = info.bed_y = info.bed_z = 0;
    save_info_pack(&info, buf);
    CHECK_EQ_INT(buf[BED_AT] | buf[BED_AT + 1] | buf[BED_AT + 12], 0);
    /* A version 8 file (saved before row 5-10) reads with no bed. */
    sample(&info);
    save_info_pack(&info, buf);
    memcpy(v8, buf, BED_AT);
    seal_as(v8, SAVE_INFO_SIZE_V8, "BS2W", 8u);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(v8, SAVE_INFO_SIZE_V8, &out), 1);
    CHECK_EQ_INT(out.version, 8);
    CHECK_EQ_INT(out.bed, 0);
    CHECK_EQ_INT(out.bed_x | out.bed_y | out.bed_z, 0);
    CHECK_NEAR(out.y, 70.0f, 0.0f);
    CHECK_EQ_INT(out.health, SURVIVAL_MAX);
    /* Each size with its own version only. */
    seal_as(v8, SAVE_INFO_SIZE_V8, "BS2W", 9u);
    CHECK_EQ_INT(save_info_unpack(v8, SAVE_INFO_SIZE_V8, &out), 0);
    seal_as(buf, SAVE_INFO_SIZE, "BS2W", 8u);
    CHECK_EQ_INT(save_info_unpack(buf, SAVE_INFO_SIZE, &out), 0);
}

static void save_carried(void)
{
    Player player = { 1.5f, 70.0f, 2.5f, 0.0f, true };
    Camera cam;
    Hotbar hb;
    Bag bag;
    float daytime = 0.5f;
    Weather weather;
    GameRules rules = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
    Survival s, back;
    PlayParts pp = { &player, &cam, &hb, &bag, &daytime, &weather, &rules, &s, 0 };
    SaveInfo info;

    memset(&cam, 0, sizeof cam);
    memset(&hb, 0, sizeof hb);
    memset(&bag, 0, sizeof bag);
    weather_init(&weather, 1u);
    survival_init(&s, 70.0f);
    s.bed = true;
    s.bed_x = -40;
    s.bed_y = L;
    s.bed_z = 300;
    playsave_gather(&pp, 1u, &info);
    CHECK_EQ_INT(info.bed, 1);
    CHECK_EQ_INT(info.bed_x, -40);
    CHECK_EQ_INT(info.bed_y, L);
    CHECK_EQ_INT(info.bed_z, 300);
    survival_init(&s, 0.0f);
    playsave_restore(&pp, &info);
    CHECK_EQ_INT(s.bed, 1);
    CHECK_EQ_INT(s.bed_x, -40);
    CHECK_EQ_INT(s.bed_y, L);
    CHECK_EQ_INT(s.bed_z, 300);
    back = s; /* and none is none */
    back.bed = false;
    pp.survival = &back;
    playsave_gather(&pp, 1u, &info);
    CHECK_EQ_INT(info.bed, 0);
    CHECK_EQ_INT(info.bed_x | info.bed_y | info.bed_z, 0);
    s.bed = true;
    pp.survival = &s;
    playsave_restore(&pp, &info);
    CHECK_EQ_INT(s.bed, 0);
}

void test_bed_sleep(void)
{
    sleep_night();
    sleep_use();
    spawn_beside();
    spawn_gone();
    save_bed();
    save_carried();
}
