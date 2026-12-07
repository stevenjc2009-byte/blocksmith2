#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "creature.h"
#include "save.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "test.h"
#include "test_backup_files.h"
#include "weather.h"
#include "world_coords.h"

/* Row 6-01c: the animals saved with the world (save_creatures.h): packing
 * and reading creatures.dat back as it was, an animal it could not have
 * left out, every file the game must refuse, a chunk that made its
 * animals before the save making none after it, and backups copying the
 * file. The file tests work in a folder of their own under build-host
 * (wiped first). */

#define ROOT "build-host/savecreatures"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"
#define BIG SAVE_CREATURES_SIZE(CREATURE_MAX + 1, CREATURE_REGIONS_MAX + 1)

static Creatures s_a, s_b;
static World s_land;
static uint8_t s_buf[BIG], s_got[BIG];

static void reseal(uint8_t *buf, size_t n)
{
    put32(buf + n - 4, save_crc32(buf, n - 4));
}

/* s_a: three pigs (in places 0, 7 and the last, as a game leaves gaps)
 * and three squares with chunks made. */
static void three(void)
{
    static const int at[3] = { 0, 7, CREATURE_MAX - 1 };
    int k;

    creatures_init(&s_a);
    for (k = 0; k < 3; k++) {
        Creature *c = &s_a.c[at[k]];

        c->live = true;
        c->kind = CREATURE_PIG;
        c->x = -1234.25f + (float)k * 0.1f;
        c->y = 64.0f + (float)k * 0.37f;
        c->z = 98765.5f - (float)k;
        c->yaw = k == 2 ? 6.2657f : -3.0f + (float)k; /* as made: up to 2 pi */
        c->aim = 3.1f - (float)k;
        c->think = k == 1 ? 0.0f : 5.75f - (float)k; /* 0: just made */
        c->rng = 0xDEADBEEFu + (uint32_t)k;
        c->walking = k == 1;
        c->vx = 1.0f; /* not kept */
        c->vy = -2.0f;
        c->t = 0.5f;
        c->lit_age = 0.1f;
    }
    s_a.regions = 3;
    s_a.region[0].rx = 0;
    s_a.region[0].rz = 0;
    s_a.region[0].made[0] = 0x81;
    s_a.region[1].rx = -1;
    s_a.region[1].rz = 0;
    s_a.region[1].made[127] = 0x80; /* the square's last chunk */
    s_a.region[2].rx = 5;
    s_a.region[2].rz = -7;
    memset(s_a.region[2].made, 0xFF, sizeof s_a.region[2].made);
}

static void test_pack(void)
{
    static const int at[3] = { 0, 7, CREATURE_MAX - 1 };
    size_t n;
    int k, same = 0;

    /* None at all. */
    creatures_init(&s_a);
    n = save_creatures_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_CREATURES_SIZE(0, 0));
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    three();
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_a), 1);
    CHECK_EQ_INT(creatures_live(&s_a) == 0 && s_a.regions == 0, 1);

    /* Three, read back as they were, in order. */
    three();
    memset(s_buf, 0xFF, sizeof s_buf); /* junk: every byte written by the pack */
    n = save_creatures_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_CREATURES_SIZE(3, 3));
    CHECK_EQ_INT((int)save_creatures_size(&s_a), (int)n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(memcmp(s_buf, "BS2A", 4) == 0 && get32(s_buf + 4) == 3u, 1); /* pets-: version 2; PLAY-6: 3 */
    memset(&s_b, 0x5A, sizeof s_b); /* junk, all cleared by the read */
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_live(&s_b), 3);
    for (k = 0; k < 3; k++) {
        const Creature *a = &s_a.c[at[k]], *b = &s_b.c[k];

        same += b->live && b->kind == a->kind && b->x == a->x && b->y == a->y && b->z == a->z &&
                b->yaw == a->yaw && b->aim == a->aim && b->think == a->think && b->rng == a->rng &&
                b->walking == a->walking;
        /* Speeds not kept, its light worked out again at once. */
        same += b->vx == 0.0f && b->vy == 0.0f && b->vz == 0.0f && b->t == -1.0f &&
                b->lit_age == CREATURE_LIGHT_REFRESH;
    }
    CHECK_EQ_INT(same, 6);
    CHECK_EQ_INT(s_b.regions, 3);
    CHECK_EQ_INT(memcmp(s_b.region, s_a.region, 3 * sizeof s_a.region[0]), 0);
    CHECK_EQ_INT(creatures_made(&s_b, 0, 0) && creatures_made(&s_b, 7, 0) && !creatures_made(&s_b, 1, 0), 1);
    CHECK_EQ_INT(creatures_made(&s_b, -1, CREATURE_REGION - 1), 1); /* (-1, 0)'s last chunk */
    CHECK_EQ_INT(creatures_made(&s_b, -2, CREATURE_REGION - 1), 0);
    CHECK_EQ_INT(creatures_made(&s_b, 5 * CREATURE_REGION + 9, -7 * CREATURE_REGION + 30), 1);
    CHECK_EQ_INT(creatures_made(&s_b, 3 * CREATURE_REGION, 0), 0); /* a square not in the file */
    CHECK_EQ_INT(s_b.seen[0][0].loaded || s_b.seen[WORLD_SLOTS - 1][WORLD_SLOTS - 1].loaded ||
                 s_b.lit_next != 0, 0); /* nothing seen yet */

    /* One it could not have is left out; the rest kept. */
    three();
    s_a.c[7].y = -0.5f;
    s_a.c[0].x = NAN;
    n = save_creatures_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_CREATURES_SIZE(1, 3));
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_live(&s_b) == 1 && s_b.c[0].rng == 0xDEADBEEFu + 2u, 1);
    three();
    s_a.c[7].live = false; /* gone: not saved */
    CHECK_EQ_INT((int)save_creatures_size(&s_a), SAVE_CREATURES_SIZE(2, 3));
    three();
    s_a.c[0].kind = -1; /* no such kind, either way */
    s_a.c[7].kind = CREATURE_KINDS;
    CHECK_EQ_INT((int)save_creatures_size(&s_a), SAVE_CREATURES_SIZE(1, 3));
    three();
    s_a.c[0].kind = CREATURE_GHOUL; /* row 6-02: monsters are never saved */
    s_a.c[7].kind = CREATURE_CRAWLER;
    CHECK_EQ_INT((int)save_creatures_size(&s_a), SAVE_CREATURES_SIZE(1, 3));
}

/* Animal k's bytes in a packed file. */
static uint8_t *animal(uint8_t *b, int k)
{
    return b + 12 + k * SAVE_CREATURE_BYTES;
}

static uint8_t *square(uint8_t *b, int k)
{
    return animal(b, 3) + 4 + k * SAVE_REGION_BYTES;
}

/* Packs three() into s_got, runs edit on it, reseals it unless told not
 * to, and asks save_creatures_ok(). */
static int ok_after(void (*edit)(uint8_t *buf), int seal)
{
    size_t n;

    three();
    n = save_creatures_pack(&s_a, s_got);
    edit(s_got);
    if (seal)
        reseal(s_got, n);
    return save_creatures_ok(s_got, (long)n);
}

static void e_none(uint8_t *b) { (void)b; }
static void e_byte(uint8_t *b) { b[20] ^= 1; }
static void e_mark(uint8_t *b) { b[3] = 'B'; }
static void e_version(uint8_t *b) { put32(b + 4, 4); } /* pets-: 1 and 2 are read; PLAY-6: 3 */
static void e_count_less(uint8_t *b) { put32(b + 8, 2); }
static void e_count_more(uint8_t *b) { put32(b + 8, 4); }
static void e_squares_less(uint8_t *b) { put32(animal(b, 3), 2); }
static void e_squares_more(uint8_t *b) { put32(animal(b, 3), 4); }
static void e_kind(uint8_t *b) { animal(b, 1)[0] = CREATURE_KINDS; }
static void e_walking(uint8_t *b) { animal(b, 1)[1] = 2; }
static void e_spare(uint8_t *b) { animal(b, 2)[3] = 1; }
static void e_spare_first(uint8_t *b) { animal(b, 0)[2] = 1; }
static void e_x_nan(uint8_t *b) { put_float(animal(b, 0) + 4, NAN); }
static void e_x_far(uint8_t *b) { put_float(animal(b, 0) + 4, SAVE_CREATURE_FAR); }
static void e_x_near(uint8_t *b) { put_float(animal(b, 0) + 4, -9.9e6f); }
static void e_z_far(uint8_t *b) { put_float(animal(b, 2) + 12, -SAVE_CREATURE_FAR); }
static void e_z_inf(uint8_t *b) { put_float(animal(b, 2) + 12, INFINITY); }
static void e_y_low(uint8_t *b) { put_float(animal(b, 1) + 8, -0.01f); }
static void e_y_floor(uint8_t *b) { put_float(animal(b, 1) + 8, 0.0f); }
static void e_y_top(uint8_t *b) { put_float(animal(b, 1) + 8, WORLD_HEIGHT + SAVE_CREATURE_OVER); }
static void e_y_high(uint8_t *b) { put_float(animal(b, 1) + 8, WORLD_HEIGHT + SAVE_CREATURE_OVER + 0.5f); }
static void e_y_nan(uint8_t *b) { put_float(animal(b, 1) + 8, NAN); }
static void e_yaw_over(uint8_t *b) { put_float(animal(b, 0) + 16, 6.3f); }
static void e_yaw_back(uint8_t *b) { put_float(animal(b, 0) + 16, -3.14f); }
static void e_aim_under(uint8_t *b) { put_float(animal(b, 1) + 20, -6.3f); }
static void e_aim_nan(uint8_t *b) { put_float(animal(b, 1) + 20, NAN); }
static void e_think_less(uint8_t *b) { put_float(animal(b, 2) + 24, -0.01f); }
static void e_think_max(uint8_t *b) { put_float(animal(b, 2) + 24, CREATURE_THINK_MAX); }
static void e_think_over(uint8_t *b) { put_float(animal(b, 2) + 24, CREATURE_THINK_MAX + 0.01f); }
static void e_think_nan(uint8_t *b) { put_float(animal(b, 2) + 24, NAN); }
static void e_twin(uint8_t *b) { memcpy(square(b, 2), square(b, 0), 8); }
static void e_near_twin(uint8_t *b) { memcpy(square(b, 2), square(b, 0), 8); square(b, 2)[4] ^= 1; }

static void test_refuse(void)
{
    size_t n;
    int k;

    CHECK_EQ_INT(ok_after(e_none, 1), 1);         /* as packed: fine */
    CHECK_EQ_INT(ok_after(e_byte, 0), 0);         /* a byte off */
    CHECK_EQ_INT(ok_after(e_mark, 1), 0);         /* another file's mark (boxes.dat's) */
    CHECK_EQ_INT(ok_after(e_version, 1), 0);      /* a version it does not know */
    CHECK_EQ_INT(ok_after(e_count_less, 1), 0);   /* a count wrong for its size */
    CHECK_EQ_INT(ok_after(e_count_more, 1), 0);
    CHECK_EQ_INT(ok_after(e_squares_less, 1), 0);
    CHECK_EQ_INT(ok_after(e_squares_more, 1), 0);
    CHECK_EQ_INT(ok_after(e_kind, 1), 0);         /* no such animal */
    CHECK_EQ_INT(ok_after(e_walking, 1), 0);      /* walking neither 0 nor 1 */
    CHECK_EQ_INT(ok_after(e_spare, 1), 0);        /* a spare byte not 0 */
    CHECK_EQ_INT(ok_after(e_spare_first, 1), 0);  /* the other one */
    CHECK_EQ_INT(ok_after(e_x_nan, 1), 0);        /* not a number */
    CHECK_EQ_INT(ok_after(e_x_far, 1), 0);        /* too far out */
    CHECK_EQ_INT(ok_after(e_x_near, 1), 1);       /* far, but not that far: fine */
    CHECK_EQ_INT(ok_after(e_z_far, 1), 0);
    CHECK_EQ_INT(ok_after(e_z_inf, 1), 0);
    CHECK_EQ_INT(ok_after(e_y_low, 1), 0);        /* under the world */
    CHECK_EQ_INT(ok_after(e_y_floor, 1), 1);      /* on its bottom: fine */
    CHECK_EQ_INT(ok_after(e_y_top, 1), 1);        /* a hop over the top: fine */
    CHECK_EQ_INT(ok_after(e_y_high, 1), 0);       /* farther over */
    CHECK_EQ_INT(ok_after(e_y_nan, 1), 0);
    CHECK_EQ_INT(ok_after(e_yaw_over, 1), 0);     /* more than a whole turn */
    CHECK_EQ_INT(ok_after(e_yaw_back, 1), 1);     /* half a turn back: fine */
    CHECK_EQ_INT(ok_after(e_aim_under, 1), 0);
    CHECK_EQ_INT(ok_after(e_aim_nan, 1), 0);
    CHECK_EQ_INT(ok_after(e_think_less, 1), 0);   /* chooses before now */
    CHECK_EQ_INT(ok_after(e_think_max, 1), 1);    /* the longest wait: fine */
    CHECK_EQ_INT(ok_after(e_think_over, 1), 0);   /* longer than any */
    CHECK_EQ_INT(ok_after(e_think_nan, 1), 0);
    CHECK_EQ_INT(ok_after(e_twin, 1), 0);         /* one square twice */
    CHECK_EQ_INT(ok_after(e_near_twin, 1), 1);    /* another rz: fine */
    /* Too short to be one; cut short. */
    three();
    n = save_creatures_pack(&s_a, s_got);
    CHECK_EQ_INT(save_creatures_ok(s_got, SAVE_CREATURES_SIZE(0, 0) - 1), 0);
    CHECK_EQ_INT(save_creatures_ok(s_got, (long)n - 1), 0);
    /* Refused: what it read into is left as it was. */
    s_got[20] ^= 1;
    creatures_init(&s_b);
    s_b.c[3].live = true;
    s_b.regions = 1;
    CHECK_EQ_INT(save_creatures_unpack(s_got, (long)n, &s_b), 0);
    CHECK_EQ_INT(creatures_live(&s_b) == 1 && s_b.c[3].live && s_b.regions == 1, 1);
    /* Every place full and every square remembered: fine. */
    creatures_init(&s_a);
    for (k = 0; k < CREATURE_MAX; k++) {
        s_a.c[k].live = true;
        s_a.c[k].x = (float)k;
        s_a.c[k].y = 70.0f;
    }
    for (k = 0; k < CREATURE_REGIONS_MAX; k++)
        s_a.region[k].rx = k;
    s_a.regions = CREATURE_REGIONS_MAX;
    n = save_creatures_pack(&s_a, s_buf);
    CHECK_EQ_INT((int)n, SAVE_CREATURES_MAX);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_live(&s_b) == CREATURE_MAX && s_b.regions == CREATURE_REGIONS_MAX, 1);
    /* One animal more, the file's size right for it: refused. */
    memmove(animal(s_buf, CREATURE_MAX + 1), animal(s_buf, CREATURE_MAX), n - (size_t)(animal(s_buf, CREATURE_MAX) - s_buf));
    memcpy(animal(s_buf, CREATURE_MAX), animal(s_buf, 0), SAVE_CREATURE_BYTES);
    put32(s_buf + 8, CREATURE_MAX + 1);
    reseal(s_buf, n + SAVE_CREATURE_BYTES);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)(n + SAVE_CREATURE_BYTES)), 0);
    /* One square more, likewise. */
    n = save_creatures_pack(&s_a, s_buf);
    put32(s_buf + n - 4, CREATURE_REGIONS_MAX); /* the new square: rx 256, a place of its own */
    memset(s_buf + n, 0, SAVE_REGION_BYTES);
    put32(animal(s_buf, CREATURE_MAX), CREATURE_REGIONS_MAX + 1);
    reseal(s_buf, n + SAVE_REGION_BYTES);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)(n + SAVE_REGION_BYTES)), 0);
    put32(animal(s_buf, CREATURE_MAX), CREATURE_REGIONS_MAX); /* as it was, but for its size */
    reseal(s_buf, n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
}

/* A world's animals saved and read back: the chunks that made theirs make
 * none again, and the animals are the ones saved. */
static void test_made_stays_made(void)
{
    uint32_t seed;
    int kind, mx, mz, made, k, same = 0;
    size_t n;

    for (seed = 1u; creature_group(seed, 0, 0, &kind, &mx, &mz) == 0; seed++)
        ;
    test_world_cleared(&s_land);
    s_land.seed = seed;
    for (mz = SMALL_MIN * CHUNK_SIZE; mz < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; mz++)
        for (mx = SMALL_MIN * CHUNK_SIZE; mx < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; mx++)
            world_set(&s_land, mx, 10, mz, BLOCK_GRASS);
    creatures_init(&s_a);
    made = creatures_watch(&s_a, &s_land);
    CHECK_EQ_INT(made > 0, 1);
    for (k = 0; k < 60; k++) { /* two seconds of wandering */
        creatures_think(&s_a, &s_land, 1.0f / 30.0f);
        creatures_step(&s_a, &s_land, 1.0f / 30.0f);
    }
    n = save_creatures_pack(&s_a, s_buf);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_watch(&s_b, &s_land), 0); /* every loaded chunk made its own */
    CHECK_EQ_INT(creatures_live(&s_b), made);
    for (k = 0; k < made; k++)
        same += s_b.c[k].x == s_a.c[k].x && s_b.c[k].z == s_a.c[k].z && s_b.c[k].rng == s_a.c[k].rng;
    CHECK_EQ_INT(same, made);
    /* Read back with no squares: the same land makes them again. */
    s_b.regions = 0;
    n = save_creatures_pack(&s_b, s_buf);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_watch(&s_b, &s_land), made);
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
    /* None there (a world from before row 6-01): false, and none. */
    three();
    CHECK_EQ_INT(save_creatures_read(&sw, &s_a), 0);
    CHECK_EQ_INT(creatures_live(&s_a) == 0 && s_a.regions == 0, 1);
    /* As saved: read back whole. */
    three();
    n = save_creatures_pack(&s_a, s_buf);
    CHECK_EQ_INT(file_write(W1 "/creatures.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_creatures_read(&sw, &s_b), 1);
    CHECK_EQ_INT(creatures_live(&s_b) == 3 && s_b.regions == 3 && s_b.c[2].rng == 0xDEADBEEFu + 2u, 1);
    /* Backups copy it, and put it back. */
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&sw, &info), 1);
    save_world_close(&sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    got = file_read(B1 "/creatures.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    remove(W1 "/creatures.dat");
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    got = file_read(W1 "/creatures.dat", s_got, sizeof s_got);
    CHECK_EQ_INT(got == (long)n && memcmp(s_got, s_buf, n) == 0, 1);
    /* Damaged: read as none, and a backup leaves it out. */
    s_buf[30] ^= 2;
    CHECK_EQ_INT(file_write(W1 "/creatures.dat", s_buf, n), 1);
    CHECK_EQ_INT(save_world_open(&sw, ROOT, 1, false), 1);
    three();
    CHECK_EQ_INT(save_creatures_read(&sw, &s_a), 0);
    CHECK_EQ_INT(creatures_live(&s_a) == 0 && s_a.regions == 0, 1);
    /* Damaged, but a whole one left half-written beside it: that is read. */
    s_buf[30] ^= 2;
    CHECK_EQ_INT(file_write(W1 "/creatures.dat.tmp", s_buf, n), 1);
    CHECK_EQ_INT(save_creatures_read(&sw, &s_a), 1);
    CHECK_EQ_INT(creatures_live(&s_a) == 3 && s_a.regions == 3, 1);
    remove(W1 "/creatures.dat.tmp");
    save_world_close(&sw);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(B1 "/creatures.dat", s_got, sizeof s_got), -1);
    wipe(ROOT);
}

void test_save_creatures(void)
{
    test_pack();
    test_refuse();
    test_made_stays_made();
    test_file();
}
