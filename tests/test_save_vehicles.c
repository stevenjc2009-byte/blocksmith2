#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "save.h"
#include "save_internal.h"
#include "save_vehicles.h"
#include "test.h"
#include "test_backup_files.h"
#include "weather.h"

/* Row 6-06c: boats and minecarts saved with the world (save_vehicles.h):
 * packing and reading vehicles.dat back as it was (the one ridden and a
 * cart on a track too), a vehicle it could not have left out, every file
 * the game must refuse, and backups copying the file. The file tests work
 * in a folder of their own under build-host (wiped first). */

#define ROOT "build-host/savevehicles"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"
#define AT(i) (12 + (i) * SAVE_VEHICLE_BYTES) /* vehicle i's bytes */

static Rides s_a, s_b;
static uint8_t s_buf[SAVE_VEHICLES_MAX + 64], s_got[SAVE_VEHICLES_MAX + 64];

static void reseal(uint8_t *buf, size_t n)
{
    put32(buf + n - 4, save_crc32(buf, n - 4));
}

/* s_a: a boat in place 0, a cart on a track in place 5 (ridden), a boat
 * in the last place; all hit and lit, as in a game. */
static void three(void)
{
    Vehicle *v;

    rides_init(&s_a);
    v = &s_a.vs.v[0];
    v->kind = VEHICLE_BOAT;
    v->x = -1234.25f;
    v->y = 62.75f;
    v->z = 98765.5f;
    v->yaw = -3.0f;
    v->vx = 1.5f;
    v->vz = -2.25f;
    v->hits = 2; /* not kept */
    v->light = 0.5f;
    v = &s_a.vs.v[5];
    v->kind = VEHICLE_CART;
    v->x = 3.5f;
    v->y = 64.0f;
    v->z = -1.75f;
    v->yaw = 1.5f;
    v->on_rail = true;
    v->rx = 3;
    v->ry = 64;
    v->rz = -2;
    v->from = FACE_NEG_Z;
    v->to = FACE_POS_Z;
    v->t = 0.25f;
    v->speed = 3.5f;
    v = &s_a.vs.v[VEHICLE_MAX - 1];
    v->kind = VEHICLE_BOAT;
    v->x = 0.5f;
    v->y = 0.0f;
    v->z = 0.5f;
    v->yaw = 3.14159f;
    s_a.riding = 5;
}

static int same(const Vehicle *a, const Vehicle *b)
{
    return a->kind == b->kind && a->x == b->x && a->y == b->y && a->z == b->z && a->yaw == b->yaw &&
           a->vx == b->vx && a->vy == b->vy && a->vz == b->vz && a->on_rail == b->on_rail && a->rx == b->rx &&
           a->ry == b->ry && a->rz == b->rz && a->from == b->from && a->to == b->to && a->t == b->t &&
           a->speed == b->speed;
}

static void test_pack(void)
{
    size_t n;

    /* None at all. */
    rides_init(&s_a);
    CHECK_EQ_INT((int)save_vehicles_size(&s_a), (int)SAVE_VEHICLES_SIZE(0));
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_vehicles_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(vehicles_live(&s_b.vs) == 0 && s_b.riding == -1, 1);

    /* Three, back in places 0 to 2, the ridden one with them. */
    three();
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, (int)SAVE_VEHICLES_SIZE(3));
    CHECK_EQ_INT(save_vehicles_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(vehicles_live(&s_b.vs), 3);
    CHECK_EQ_INT(same(&s_b.vs.v[0], &s_a.vs.v[0]), 1);
    CHECK_EQ_INT(same(&s_b.vs.v[1], &s_a.vs.v[5]), 1);
    CHECK_EQ_INT(same(&s_b.vs.v[2], &s_a.vs.v[VEHICLE_MAX - 1]), 1);
    CHECK_EQ_INT(s_b.riding, 1);
    CHECK_EQ_INT(s_b.vs.v[0].hits, 0); /* fresh: unhit, light to work out */
    CHECK_NEAR(s_b.vs.v[0].since_hit, 2.0f, 1e-6);
    CHECK_NEAR(s_b.vs.v[0].light, -1.0f, 1e-6);

    /* None ridden. */
    three();
    s_a.riding = -1;
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_vehicles_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(s_b.riding, -1);

    /* Off a track, its old track values are not kept. */
    three();
    s_a.vs.v[5].on_rail = false;
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_vehicles_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(s_b.vs.v[1].on_rail == false && s_b.vs.v[1].t == 0.0f && s_b.vs.v[1].from == 0, 1);

    /* One it could not read back (NaN, or under the world): left out. */
    three();
    s_a.vs.v[0].x = NAN;
    s_a.vs.v[VEHICLE_MAX - 1].y = -3.0f;
    CHECK_EQ_INT((int)save_vehicles_size(&s_a), (int)SAVE_VEHICLES_SIZE(1));
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_vehicles_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(vehicles_live(&s_b.vs) == 1 && s_b.riding == 0, 1);
}

/* Change byte `at` of the packed three to `to` (resealed): refused? */
static int refused_with(int at, uint8_t to)
{
    size_t n;

    three();
    n = save_vehicles_pack(&s_a, s_buf);
    s_buf[at] = to;
    reseal(s_buf, n);
    return !save_vehicles_ok(s_buf, (long)n) && !save_vehicles_unpack(s_buf, (long)n, &s_b);
}

static int refused_float(int at, float f)
{
    size_t n;

    three();
    n = save_vehicles_pack(&s_a, s_buf);
    put_float(s_buf + at, f);
    reseal(s_buf, n);
    return !save_vehicles_ok(s_buf, (long)n);
}

static void test_refuse(void)
{
    size_t n;

    three();
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_vehicles_ok(s_buf, (long)n), 1); /* as packed: fine */
    CHECK_EQ_INT(save_vehicles_ok(s_buf, (long)n - 1), 0); /* cut short */
    CHECK_EQ_INT(save_vehicles_ok(s_buf, 10), 0);
    s_buf[20] ^= 1; /* damaged */
    CHECK_EQ_INT(save_vehicles_ok(s_buf, (long)n), 0);
    s_buf[20] ^= 1;
    s_buf[0] = 'X'; /* not a vehicles file */
    reseal(s_buf, n);
    CHECK_EQ_INT(save_vehicles_ok(s_buf, (long)n), 0);

    /* Its count more than VEHICLE_MAX, the size to match. */
    memset(s_buf, 0, sizeof s_buf);
    put32(s_buf + 8, VEHICLE_MAX + 1);
    seal_as(s_buf, SAVE_VEHICLES_SIZE(VEHICLE_MAX + 1), "BS2V", 1u);
    CHECK_EQ_INT(save_vehicles_ok(s_buf, (long)SAVE_VEHICLES_SIZE(VEHICLE_MAX + 1)), 0);

    CHECK_EQ_INT(refused_with(8, 2), 1);              /* count says 2, size says 3 */
    CHECK_EQ_INT(refused_with(AT(0), 0), 1);          /* a free slot */
    CHECK_EQ_INT(refused_with(AT(0), 9), 1);          /* not a kind */
    CHECK_EQ_INT(refused_with(AT(0) + 1, 4), 1);      /* a mark not known */
    CHECK_EQ_INT(refused_with(AT(0) + 1, 2), 1);      /* two ridden */
    CHECK_EQ_INT(refused_with(AT(0) + 1, 1), 1);      /* a boat on a track */
    CHECK_EQ_INT(refused_with(AT(1) + 2, 6), 1);      /* a track end not a face */
    CHECK_EQ_INT(refused_with(AT(1) + 2, FACE_POS_Z), 1); /* from and to the same */
    CHECK_EQ_INT(refused_with(AT(1) + 1, 2), 1);      /* off the track, its values kept */
    CHECK_EQ_INT(refused_float(AT(0) + 4, NAN), 1);
    CHECK_EQ_INT(refused_float(AT(0) + 4, 2.0e7f), 1);   /* too far out */
    CHECK_EQ_INT(refused_float(AT(0) + 8, -0.5f), 1);    /* under the world */
    CHECK_EQ_INT(refused_float(AT(0) + 8, (float)WORLD_HEIGHT + 1.0f), 1);
    CHECK_EQ_INT(refused_float(AT(0) + 16, 4.0f), 1);    /* turned more than half */
    CHECK_EQ_INT(refused_float(AT(0) + 20, 100.0f), 1);  /* too fast */
    CHECK_EQ_INT(refused_float(AT(0) + 24, INFINITY), 1);
    CHECK_EQ_INT(refused_float(AT(1) + 44, 1.5f), 1);    /* past the cell's end */
    CHECK_EQ_INT(refused_float(AT(1) + 48, -1.0f), 1);   /* speed under 0 */
    CHECK_EQ_INT(refused_float(AT(1) + 48, VEHICLE_CART_SPEED + 1.0f), 1);
    CHECK_EQ_INT(refused_float(AT(0) + 44, 0.5f), 1);    /* track values off a track */
    CHECK_EQ_INT(refused_float(AT(0) + 4, 5.0f), 0);     /* a fine change: read */
}

static void test_file(void)
{
    SaveWorld sw;
    SaveInfo info;
    size_t n;
    long got;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&sw, ROOT, 1, true), 1);
    /* None there (a world from before row 6-06): false, and none. */
    three();
    CHECK_EQ_INT(save_vehicles_read(&sw, &s_a), 0);
    CHECK_EQ_INT(vehicles_live(&s_a.vs) == 0 && s_a.riding == -1, 1);
    /* As saved: read back whole. */
    three();
    n = save_vehicles_pack(&s_a, s_buf);
    CHECK_EQ_INT(file_write(W1 "/vehicles.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_vehicles_read(&sw, &s_b), 1);
    CHECK_EQ_INT(vehicles_live(&s_b.vs) == 3 && s_b.riding == 1 && same(&s_b.vs.v[1], &s_a.vs.v[5]), 1);
    /* Backups copy it, and put it back. */
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&sw, &info), 1);
    save_world_close(&sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(B1 "/vehicles.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    remove(W1 "/vehicles.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(W1 "/vehicles.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    /* Damaged: read as none, and a backup leaves it out. */
    s_buf[30] ^= 2;
    CHECK_EQ_INT(file_write(W1 "/vehicles.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_world_open(&sw, ROOT, 1, false), 1);
    three();
    CHECK_EQ_INT(save_vehicles_read(&sw, &s_a), 0);
    CHECK_EQ_INT(vehicles_live(&s_a.vs) == 0 && s_a.riding == -1, 1);
    save_world_close(&sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(B1 "/vehicles.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}

void test_save_vehicles(void)
{
    test_pack();
    test_refuse();
    test_file();
}
