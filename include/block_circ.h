#ifndef BLOCK_CIRC_H
#define BLOCK_CIRC_H

/* Included from block.h, after its ids; kept apart only for block.h's
 * length (circ-). The circuit group's ids and their kinds (circ.h). */

#include <stdbool.h>

#define BLOCK_CIRC_FIRST BLOCK_RED_ORE
#define BLOCK_CIRC_LAST BLOCK_REPEATER

/* circ-: a block of the circuit group. */
static inline bool block_is_circ(int block)
{
    return block >= BLOCK_CIRC_FIRST && block <= BLOCK_CIRC_LAST;
}

/* circ-: a small circuit part standing on the block under it: red dust, a
 * red torch, a lever, a button, a repeater. Not solid, drawn as boxes
 * (shape.h's SHAPE_CIRC), gone when the block under it goes. */
static inline bool block_is_circ_part(int block)
{
    return (block >= BLOCK_RED_DUST && block <= BLOCK_BUTTON) || block == BLOCK_REPEATER;
}

/* circ-: a part L does something to (circuit_use()): a lever thrown, a
 * button pressed, a repeater's delay set; BUILD-6: a note block's next note. */
static inline bool block_circ_usable(int block)
{
    return block == BLOCK_LEVER || block == BLOCK_BUTTON || block == BLOCK_REPEATER || block == BLOCK_NOTE_BLOCK;
}

/* circ-: a lamp, off or lit. */
static inline bool block_is_lamp(int block)
{
    return block == BLOCK_LAMP || block == BLOCK_LAMP_LIT;
}

#endif
