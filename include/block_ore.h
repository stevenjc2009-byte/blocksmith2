#ifndef BLOCK_ORE_H
#define BLOCK_ORE_H

/* Included from block.h, after its ids; kept apart only for block.h's
 * length (dye-). */

#include <stdbool.h>

/* cav- group: an ore, coal up to diamond; dye-: lapis ore too; circ-: red ore. */
static inline bool block_is_ore(int block)
{
    return (block >= BLOCK_COAL_ORE && block <= BLOCK_DIAMOND_ORE) || block == BLOCK_LAPIS_ORE ||
           block == BLOCK_RED_ORE || block == BLOCK_EMERALD_ORE; /* vil- */
}

/* fxi-: lava of any kind: still (BLOCK_LAVA), flowing or falling. */
static inline bool block_is_lava(int block)
{
    return block == BLOCK_LAVA || (block >= BLOCK_LAVA_FLOW_1 && block <= BLOCK_LAVA_FALL);
}

/* Does the block give off light of its own (light.h): a torch, lava (cav-
 * group), a jack o'lantern or a lantern (blk- group), a rift (und-), a glow crystal (BLK-24)? All shine at
 * LIGHT_TORCH, the brightest the light grid holds. blk_find_light() finds
 * them in a run of blocks. */
static inline bool block_emits_light(int block)
{
    return block == BLOCK_TORCH || block == BLOCK_LAVA || block == BLOCK_JACK_O_LANTERN ||
           block == BLOCK_LANTERN || block == BLOCK_LAMP_LIT || /* circ-: a lit lamp */
           block == BLOCK_RIFT || /* und- */
           block == BLOCK_GLOW_CRYSTAL; /* BLK-24 */
}

/* dye-: a cocoa pod, whichever way it faces. Not solid, not opaque, drawn
 * as a small box (mesh_cocoa()); it hangs on the jungle log one step back
 * from the way it faces (block_cocoa_face()) and falls with it. */
static inline bool block_is_cocoa(int block)
{
    return (block >= BLOCK_COCOA && block <= BLOCK_COCOA_NORTH) ||
           (block >= BLOCK_COCOA_SMALL && block <= BLOCK_COCOA_MID_NORTH); /* cocoa-: the young stages */
}

/* cocoa-: a pod's growth stage: COCOA_SMALL 0, COCOA_MID 1, COCOA_RIPE 2 (the
 * BLOCK_COCOA .. BLOCK_COCOA_NORTH ones, which worldgen makes); -1 for a
 * block that is no pod. */
#define COCOA_SMALL 0
#define COCOA_MID 1
#define COCOA_RIPE 2
int block_cocoa_stage(int block);

/* cocoa-: the pod of `stage` facing out of side `face` (BLOCK_AIR for a top
 * or a bottom or a bad stage). block_cocoa_facing(f) is the ripe one. */
int block_cocoa_facing_stage(int face, int stage);

/* cocoa-: the same pod one stage on, facing the same way; BLOCK_AIR for a
 * ripe pod or a block that is no pod. */
int block_cocoa_next(int block);

/* dye-: the cocoa pod that faces out of side `face` of a jungle log
 * (BLOCK_COCOA + k, as block_ladder_facing()); BLOCK_AIR for a top or a
 * bottom. */
int block_cocoa_facing(int face);

/* dye-: the side FACE_* a cocoa pod faces (its log is one step the other
 * way); -1 for anything not a pod. */
int block_cocoa_face(int block);

#endif
