#ifndef BLOCK_TURN_H
#define BLOCK_TURN_H

/* CODE-1: kept apart only for block.h's length (block.h includes this). */

/* The block a player looking yaw radians round (camera.h: 0 north, -z;
 * more turns towards +x) puts down when holding block: a chest, a furnace,
 * a door, a bed (row 5-10) or a sign (row 7-10) turned to face the player,
 * anything else as it is. */
int block_turned(int block, float yaw);

/* The id a placed block is held, dropped and made as: a turned chest's,
 * furnace's or ladder's first id, its kind's first (BLOCK_DOOR) for either half of a door,
 * open or shut, BLOCK_BED for either half of a bed, BLOCK_SIGN for a sign,
 * anything else itself. */
int block_unturned(int block);

#endif
