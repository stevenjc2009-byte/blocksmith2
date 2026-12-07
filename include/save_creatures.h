#ifndef SAVE_CREATURES_H
#define SAVE_CREATURES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "creature.h"
#include "save.h"

/* creatures.dat (roadmap row 6-01): a world's animals (creature.h) and
 * which chunks have made theirs, next to its world.dat. Its mark "BS2A",
 * version 3 (PLAY-6; versions 2 and 1, written before, are still read), how many
 * animals, then each one's kind and whether it is walking (a byte each,
 * then 2 bytes: 0 and 0 for a wild one, else for a tamed wolf or cat the
 * flags byte (bit 0 tamed, bit 1 sitting, the collar in the high 4 bits)
 * and its owner's number; vil-: for a villager bit 2 and its job in the
 * high 4 bits, and its house's number, vill.h; PLAY-6: for a pig, cow,
 * sheep or chicken breed_pack()'s, breed.h), its x, y, z, yaw, aim and
 * think (4-byte floats) and its random numbers (4 bytes); then how many
 * remembered squares, each one's rx and rz (4 bytes each) and its
 * CREATURE_REGION * CREATURE_REGION / 8 bytes of made chunks; and a CRC-32
 * at the end, as the other files.
 *
 * An animal with values it could not have (out of the world, say) is left
 * out when packing, so one bad animal never costs the rest. Speeds and
 * torch light are not kept: one read back starts still and works its light
 * out again. A world saved before row 6-01 has no creatures.dat: its land
 * makes animals as it is loaded, as new land does. */

#define SAVE_CREATURE_BYTES 32
#define SAVE_REGION_BYTES (8 + CREATURE_REGION * CREATURE_REGION / 8)
#define SAVE_CREATURES_SIZE(n, r) (12 + (n) * SAVE_CREATURE_BYTES + 4 + (r) * SAVE_REGION_BYTES + 4)
#define SAVE_CREATURES_MAX SAVE_CREATURES_SIZE(CREATURE_MAX, CREATURE_REGIONS_MAX)
#define SAVE_CREATURE_FAR 1.0e7f /* blocks from 0 along x or z an animal may be */
#define SAVE_CREATURE_OVER 8.0f  /* blocks over the world's top its feet may be (a hop) */

/* How many bytes save_creatures_pack() writes for cs. */
size_t save_creatures_size(const Creatures *cs);

/* cs into out (save_creatures_size() bytes); returns that size. */
size_t save_creatures_pack(const Creatures *cs, uint8_t *out);

/* Is in (n bytes) a whole creatures.dat the game would take: sealed, its
 * size right for its counts (at most CREATURE_MAX animals and
 * CREATURE_REGIONS_MAX squares), each animal a kind there is, walking 0 or
 * 1 and its 2 pet bytes right for its version and kind (pets-), x and z under SAVE_CREATURE_FAR either way,
 * its feet from the world's bottom to SAVE_CREATURE_OVER over its top,
 * yaw and aim under a whole turn either way, think 0 to
 * CREATURE_THINK_MAX, and each square in the file once? */
bool save_creatures_ok(const uint8_t *in, long n);

/* in (n bytes) into cs, none of its chunks seen yet (creatures_watch()
 * looks at every loaded one again, and those made make none); false (cs
 * untouched) unless save_creatures_ok(). */
bool save_creatures_unpack(const uint8_t *in, long n, Creatures *cs);

/* The open world's creatures.dat into cs. False if it has none, or none
 * that reads whole: then cs is left with no animals and no chunk made. */
bool save_creatures_read(const SaveWorld *sw, Creatures *cs);

#endif
