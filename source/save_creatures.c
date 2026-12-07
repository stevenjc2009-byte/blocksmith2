#include "save_creatures.h"

#include <math.h>

#include "breed.h"
#include "pet.h"
#include "vill.h"
#include "wild.h"
#include "save_internal.h"
#include "save_io.h"
#include "world_coords.h"

/* creatures.dat's packing and reading (save_creatures.h). */

#define CREATURES_VERSION 3u /* PLAY-6: a farm animal's 2 spare bytes hold its wool and growing */
#define CREATURES_VERSION_2 2u /* pets-: the 2 spare bytes of an animal hold its pet state; still read */
#define CREATURES_VERSION_1 1u /* before pets-: still read, the spare bytes 0 */
#define TURN_MAX 6.2831853f /* yaw and aim: -pi..pi once it has turned, 0..2 pi as made */

static uint8_t s_buf[SAVE_CREATURES_MAX]; /* one file read at a time */

/* Values an animal can have (save_creatures_ok()). A NaN or infinity
 * fails every test. */
static bool values_ok(int kind, float x, float y, float z, float yaw, float aim, float think)
{
    return creature_animal(kind) && fabsf(x) < SAVE_CREATURE_FAR && /* no monster (6-02); sq-: the squid too */
           fabsf(z) < SAVE_CREATURE_FAR && y >= 0.0f && y <= WORLD_HEIGHT + SAVE_CREATURE_OVER &&
           fabsf(yaw) <= TURN_MAX && fabsf(aim) <= TURN_MAX && think >= 0.0f &&
           think <= CREATURE_THINK_MAX;
}

static bool kept(const Creature *c)
{
    return c->live && values_ok(c->kind, c->x, c->y, c->z, c->yaw, c->aim, c->think);
}

static int kept_count(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += kept(&cs->c[k]);
    return n;
}

size_t save_creatures_size(const Creatures *cs)
{
    return SAVE_CREATURES_SIZE(kept_count(cs), cs->regions);
}

size_t save_creatures_pack(const Creatures *cs, uint8_t *out)
{
    size_t size = save_creatures_size(cs);
    uint8_t *p = out + 12;
    int k;

    put32(out + 8, (uint32_t)kept_count(cs));
    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];

        if (!kept(c))
            continue;
        p[0] = (uint8_t)c->kind;
        p[1] = c->walking ? 1 : 0;
        p[2] = p[3] = 0;
        if (pet_tamed(c)) { /* pets-: tamed, sitting, collar (high 4 bits); owner */
            p[2] = (uint8_t)(1 | ((c->pet & CREATURE_PET_SITTING) ? 2 : 0) | ((c->collar & 15) << 4));
            p[3] = (uint8_t)(c->owner & 15);
        } else if (c->kind == CREATURE_VILLAGER) { /* vil-: bit 2, its job (high 4 bits); its house */
            p[2] = (uint8_t)(4 | ((c->collar & 15) << 4));
            p[3] = c->owner;
        } else if (breed_farm(c->kind)) { /* PLAY-6 */
            breed_pack(c, p + 2);
        } else if (c->kind == CREATURE_HORSE && c->saddled) { /* WORLD-5: bit 3, its saddle */
            p[2] = 8;
        }
        put_float(p + 4, c->x);
        put_float(p + 8, c->y);
        put_float(p + 12, c->z);
        put_float(p + 16, c->yaw);
        put_float(p + 20, c->aim);
        put_float(p + 24, c->think);
        put32(p + 28, c->rng);
        p += SAVE_CREATURE_BYTES;
    }
    put32(p, (uint32_t)cs->regions);
    p += 4;
    for (k = 0; k < cs->regions; k++) {
        put32(p, (uint32_t)cs->region[k].rx);
        put32(p + 4, (uint32_t)cs->region[k].rz);
        memcpy(p + 8, cs->region[k].made, sizeof cs->region[k].made);
        p += SAVE_REGION_BYTES;
    }
    seal_as(out, size, "BS2A", CREATURES_VERSION);
    return size;
}

/* An animal's 2 pet bytes (version 2): all 0 if wild; else tamed (bit 0) on a
 * wolf or cat, sitting (bit 1), bits 2 and 3 0, collar in the high 4 bits,
 * owner under PET_OWNERS. vil-: a villager's, and only a villager's, bit 2
 * set and bits 0, 1 and 3 clear, a job (VILL_*) in the high 4 bits, its
 * house under VILLAGE_MAX_BUILD. Version 1 had no pets: both 0. */
static bool pet_bytes_ok(uint32_t version, int kind, uint8_t flags, uint8_t owner)
{
    if (version == CREATURES_VERSION && breed_farm(kind)) /* PLAY-6: bit 3, shorn, wool; growing */
        return breed_bytes_ok(kind, flags, owner);
    if (version != CREATURES_VERSION_1 && kind == CREATURE_VILLAGER)
        return (flags & 0x0F) == 4 && ((flags >> 4) < VILL_JOBS || (flags >> 4) == VILL_JOBLESS) && owner < VILLAGE_MAX_BUILD;
    if (kind == CREATURE_HORSE) /* WORLD-5: bit 3 alone, a saddle; never a version 1 or 2 one */
        return (flags == 0 || (version == CREATURES_VERSION && flags == 8)) && owner == 0;
    if (version == CREATURES_VERSION_1 || !(flags & 1))
        return flags == 0 && owner == 0;
    return pet_kind(kind) && (flags & 0x0C) == 0 && owner < PET_OWNERS;
}

/* Where the squares start, in a file of count animals. */
static const uint8_t *regions_at(const uint8_t *in, uint32_t count)
{
    return in + 12 + count * SAVE_CREATURE_BYTES + 4;
}

bool save_creatures_ok(const uint8_t *in, long n)
{
    uint32_t count, regions, i, j;
    const uint8_t *r;

    if (n < (long)SAVE_CREATURES_SIZE(0, 0))
        return false;
    count = get32(in + 8);
    if (count > CREATURE_MAX || n < (long)SAVE_CREATURES_SIZE(count, 0))
        return false;
    regions = get32(regions_at(in, count) - 4);
    if (regions > CREATURE_REGIONS_MAX || n != (long)SAVE_CREATURES_SIZE(count, regions) ||
        !(sealed_as(in, (size_t)n, "BS2A", CREATURES_VERSION) ||
          sealed_as(in, (size_t)n, "BS2A", CREATURES_VERSION_2) ||
          sealed_as(in, (size_t)n, "BS2A", CREATURES_VERSION_1)))
        return false;
    for (i = 0; i < count; i++) {
        const uint8_t *p = in + 12 + i * SAVE_CREATURE_BYTES;

        if (p[1] > 1 || !pet_bytes_ok(get32(in + 4), p[0], p[2], p[3]) ||
            !values_ok(p[0], get_float(p + 4), get_float(p + 8), get_float(p + 12),
                       get_float(p + 16), get_float(p + 20), get_float(p + 24)))
            return false;
    }
    r = regions_at(in, count);
    for (i = 0; i < regions; i++)
        for (j = 0; j < i; j++) /* each square once */
            if (memcmp(r + i * SAVE_REGION_BYTES, r + j * SAVE_REGION_BYTES, 8) == 0)
                return false;
    return true;
}

bool save_creatures_unpack(const uint8_t *in, long n, Creatures *cs)
{
    uint32_t count, regions, i;
    const uint8_t *r;

    if (!save_creatures_ok(in, n))
        return false;
    creatures_init(cs);
    count = get32(in + 8);
    for (i = 0; i < count; i++) {
        const uint8_t *p = in + 12 + i * SAVE_CREATURE_BYTES;
        Creature *c = &cs->c[i];

        c->live = true;
        c->kind = p[0];
        c->walking = p[1] != 0;
        if (p[2] & 1) { /* pets-: a tamed wolf or cat */
            c->pet = (uint8_t)(CREATURE_PET_TAMED | ((p[2] & 2) ? CREATURE_PET_SITTING : 0));
            c->collar = (uint8_t)(p[2] >> 4);
            c->owner = p[3];
        } else if (c->kind == CREATURE_VILLAGER) { /* vil-: its job and house */
            c->collar = (uint8_t)(p[2] >> 4);
            c->owner = p[3];
        } else if (breed_farm(c->kind)) { /* PLAY-6 (version 2 and 1: both 0) */
            breed_unpack(c, p[2], p[3]);
        } else if (c->kind == CREATURE_HORSE) { /* WORLD-5 */
            c->saddled = (p[2] & 8) != 0;
        }
        c->x = get_float(p + 4);
        c->y = get_float(p + 8);
        c->z = get_float(p + 12);
        c->yaw = get_float(p + 16);
        c->aim = get_float(p + 20);
        c->think = get_float(p + 24);
        c->rng = get32(p + 28);
        c->t = -1.0f; /* worked out again, as a new one's */
        c->lit_age = CREATURE_LIGHT_REFRESH;
    }
    r = regions_at(in, count);
    regions = get32(r - 4);
    for (i = 0; i < regions; i++) {
        CreatureRegion *g = &cs->region[i];

        g->rx = (int32_t)get32(r);
        g->rz = (int32_t)get32(r + 4);
        memcpy(g->made, r + 8, sizeof g->made);
        r += SAVE_REGION_BYTES;
    }
    cs->regions = (int)regions;
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_creatures_ok(buf, n);
}

bool save_creatures_read(const SaveWorld *sw, Creatures *cs)
{
    char path[SAVE_PATH_MAX];
    long n;

    creatures_init(cs);
    if (!save_join(path, sw->dir, "creatures.dat"))
        return false;
    n = save_read_file(path, s_buf, sizeof s_buf, file_ok, NULL);
    return n >= 0 && save_creatures_unpack(s_buf, n, cs);
}
