#include <string.h>

#include "creature.h"
#include "pet.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "test.h"

/* pets- group: a tamed wolf or cat saved with the world (save_creatures.h,
 * version 2): tamed, sitting, owner and collar read back as they were; a
 * version 1 file (before pets) still read; and every pet byte a game could
 * not have written refused. */

static Creatures s_a, s_b;
static uint8_t s_buf[SAVE_CREATURES_SIZE(CREATURE_MAX, CREATURE_REGIONS_MAX)];

static Creature *put(int i, int kind, float x)
{
    Creature *c = &s_a.c[i];

    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = kind;
    c->x = x;
    c->y = 12.0f;
    c->z = 3.5f;
    c->think = 2.0f;
    c->rng = 100u + (uint32_t)i;
    return c;
}

static void tame(Creature *c, int sitting, int collar, int owner)
{
    c->pet = (uint8_t)(CREATURE_PET_TAMED | (sitting ? CREATURE_PET_SITTING : 0));
    c->collar = (uint8_t)collar;
    c->owner = (uint8_t)owner;
}

/* The four pet states and a pig, packed into s_buf; its size. */
static size_t pack_five(void)
{
    creatures_init(&s_a);
    tame(put(0, CREATURE_WOLF, 1.5f), 1, 3, 5); /* sitting, collar 3, owner 5 */
    tame(put(1, CREATURE_CAT, 2.5f), 0, 15, 0); /* standing, the last collar */
    put(2, CREATURE_WOLF, 3.5f); /* a wild wolf */
    put(3, CREATURE_CAT, 4.5f);
    put(4, CREATURE_PIG, 5.5f);
    return save_creatures_pack(&s_a, s_buf);
}

static uint8_t *rec(int i)
{
    return s_buf + 12 + i * SAVE_CREATURE_BYTES;
}

static void reseal_buf(size_t n)
{
    put32(s_buf + n - 4, save_crc32(s_buf, n - 4));
}

static void test_round_trip(void)
{
    size_t n = pack_five();
    const Creature *c;

    CHECK_EQ_INT(get32(s_buf + 4), 3); /* PLAY-6: version 3 */
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_live(&s_b), 5);
    c = &s_b.c[0];
    CHECK_EQ_INT(c->kind == CREATURE_WOLF && pet_tamed(c) && pet_sitting(c), 1);
    CHECK_EQ_INT(c->collar, 3);
    CHECK_EQ_INT(c->owner, 5);
    c = &s_b.c[1];
    CHECK_EQ_INT(c->kind == CREATURE_CAT && pet_tamed(c) && !pet_sitting(c), 1);
    CHECK_EQ_INT(c->collar, 15);
    CHECK_EQ_INT(c->owner, 0);
    CHECK_EQ_INT(s_b.c[2].kind == CREATURE_WOLF && !pet_tamed(&s_b.c[2]) && s_b.c[2].pet == 0, 1);
    CHECK_EQ_INT(s_b.c[3].kind == CREATURE_CAT && !pet_tamed(&s_b.c[3]) && s_b.c[3].collar == 0, 1);
    CHECK_EQ_INT(s_b.c[4].kind == CREATURE_PIG && s_b.c[4].pet == 0, 1);
    CHECK_EQ_INT(s_b.c[0].foe == 0 && s_b.owner_foe == 0, 1); /* a grudge is not kept */
    CHECK_NEAR(s_b.c[0].x, 1.5f, 0.0f);
    CHECK_EQ_INT(s_b.c[1].rng, 101);
    /* A second trip leaves it the same, bytes and all. */
    {
        static uint8_t again[sizeof s_buf];
        size_t m = save_creatures_pack(&s_b, again);

        CHECK_EQ_INT(m == n && memcmp(again, s_buf, n) == 0, 1);
    }
}

static void test_old_file(void)
{
    size_t n;

    /* A file saved before pets: version 1, a pig and a wild wolf, spare bytes 0. */
    creatures_init(&s_a);
    put(0, CREATURE_PIG, 1.5f);
    put(1, CREATURE_WOLF, 2.5f);
    n = save_creatures_pack(&s_a, s_buf);
    put32(s_buf + 4, 1u);
    reseal_buf(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 1);
    CHECK_EQ_INT(save_creatures_unpack(s_buf, (long)n, &s_b), 1);
    CHECK_EQ_INT(creatures_live(&s_b), 2);
    CHECK_EQ_INT(s_b.c[0].kind == CREATURE_PIG && s_b.c[0].pet == 0 && s_b.c[0].owner == 0, 1);
    CHECK_EQ_INT(s_b.c[1].kind == CREATURE_WOLF && !pet_tamed(&s_b.c[1]), 1);
    /* In a version 1 file the spare bytes are still 0: a tamed flag there is refused. */
    rec(0)[2] = 1;
    reseal_buf(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    rec(0)[2] = 0;
    rec(1)[3] = 1;
    reseal_buf(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    /* Version 4 is unknown (PLAY-6: 3 is read). */
    rec(1)[3] = 0;
    put32(s_buf + 4, 4u);
    reseal_buf(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
    /* Version 0 too. */
    put32(s_buf + 4, 0u);
    reseal_buf(n);
    CHECK_EQ_INT(save_creatures_ok(s_buf, (long)n), 0);
}

/* Record i of the five with its pet bytes set, resealed: does it read? */
static int reads_with(int i, uint8_t flags, uint8_t owner)
{
    size_t n = pack_five();

    rec(i)[2] = flags;
    rec(i)[3] = owner;
    reseal_buf(n);
    return save_creatures_ok(s_buf, (long)n);
}

static void test_refuse(void)
{
    CHECK_EQ_INT(reads_with(0, 1 | 2 | (3 << 4), 5), 1); /* as packed */
    CHECK_EQ_INT(reads_with(0, 1 | (15 << 4), 15), 1); /* the last owner and collar */
    CHECK_EQ_INT(reads_with(0, 1 | (3 << 4), 16), 0); /* no such owner */
    CHECK_EQ_INT(reads_with(0, 1 | 4, 0), 0); /* a bit never used */
    CHECK_EQ_INT(reads_with(0, 1 | 8, 0), 0);
    CHECK_EQ_INT(reads_with(2, 2, 0), 0); /* sitting, not tamed */
    CHECK_EQ_INT(reads_with(2, 0x30, 0), 0); /* a collar on a wild one */
    CHECK_EQ_INT(reads_with(2, 0, 1), 0); /* an owner on a wild one */
    CHECK_EQ_INT(reads_with(4, 1, 0), 0); /* a tamed pig */
    CHECK_EQ_INT(reads_with(4, 0, 0), 1); /* a pig as it is */
    CHECK_EQ_INT(reads_with(2, 1 | (14 << 4), 0), 1); /* tamed the wild wolf by hand: fine */
}

void test_pet_save(void)
{
    test_round_trip();
    test_old_file();
    test_refuse();
}
