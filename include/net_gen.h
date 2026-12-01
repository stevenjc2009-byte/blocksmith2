#ifndef NET_GEN_H
#define NET_GEN_H

#include <stdint.h>

/* mp-: a fingerprint of the land a seed makes (world_gen_chunk()): a
 * CRC of the blocks of a few chunks. The server sends its own in the
 * welcome (NetWelcome.gen_crc); a 3DS whose land would come out different
 * (another version of the game) must not join, or every edit would land
 * on the wrong ground. 0 if there was no memory to work it out. */
uint32_t net_gen_crc(uint32_t seed);

#endif
