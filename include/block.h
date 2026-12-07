#ifndef BLOCK_H
#define BLOCK_H

#include <stdbool.h>

/* Block kinds and which texture tile each face of a block uses. */

enum {
    BLOCK_AIR,
    BLOCK_GRASS,
    BLOCK_DIRT,
    BLOCK_STONE,
    BLOCK_TORCH, /* row 3-03: a small stick that lights the cells round it (light.h) */
    BLOCK_SAND,  /* row 4-01: beaches, river beds and the sea floor */
    BLOCK_WATER, /* row 4-01: still water in seas and rivers; not solid, see-through.
                    Row 4-04: a source, the water that never runs dry (water_flow.h) */
    /* Row 4-02 (biomes). Ids are stored in saved worlds: only ever add at the end. */
    BLOCK_SNOWY_GRASS,       /* snow on top, dirt sides with a white fringe */
    BLOCK_SNOW,              /* a whole block of snow: mountain tops, cold beaches */
    BLOCK_ICE,               /* solid but see-through like glass: frozen seas and rivers */
    BLOCK_SANDSTONE,         /* under desert sand */
    BLOCK_RED_SAND,          /* badlands */
    BLOCK_TERRACOTTA,        /* badlands bands: plain orange-brown... */
    BLOCK_TERRACOTTA_WHITE,  /* ...pale... */
    BLOCK_TERRACOTTA_YELLOW, /* ...yellow... */
    BLOCK_TERRACOTTA_RED,    /* ...red... */
    BLOCK_TERRACOTTA_BROWN,  /* ...and dark brown */
    BLOCK_GRAVEL,            /* cold sea floors */
    BLOCK_PLANKS,           /* row 4-05: oak planks (villages); solid, breakable like stone */
    BLOCK_LOG,              /* row 4-05: oak log, bark sides and rings top and bottom (trees too, row 4-03) */
    BLOCK_COBBLESTONE,      /* row 4-05: village foundations, wells and ruins */
    BLOCK_MOSSY_COBBLESTONE, /* row 4-05: ruins */
    /* Row 4-04: flowing water (water_flow.h), its level in its id: level 1
     * runs beside a source, each step out one level more, level 7 the
     * thinnest. Falling water pours down from water above it, full height.
     * All water, like BLOCK_WATER (block_is_water()). These eight must stay
     * together and in this order (water.h reads the level from the id).
     * Saved ids: they come after every earlier block, never between. */
    BLOCK_FLOW_1,
    BLOCK_FLOW_2,
    BLOCK_FLOW_3,
    BLOCK_FLOW_4,
    BLOCK_FLOW_5,
    BLOCK_FLOW_6,
    BLOCK_FLOW_7,
    BLOCK_FALL,
    /* Row 4-03 (trees and plants): logs (bark sides, rings top and bottom), then
     * leaves (solid opaque cubes, gaps drawn dark, every face tinted by the biome's
     * foliage colour; birch and spruce a fixed one), then the cactus. All solid. */
    BLOCK_BIRCH_LOG,
    BLOCK_SPRUCE_LOG,
    BLOCK_DARK_OAK_LOG,
    BLOCK_JUNGLE_LOG,
    BLOCK_ACACIA_LOG,
    BLOCK_OAK_LEAVES,
    BLOCK_BIRCH_LEAVES,
    BLOCK_SPRUCE_LEAVES,
    BLOCK_DARK_OAK_LEAVES,
    BLOCK_JUNGLE_LEAVES,
    BLOCK_ACACIA_LEAVES,
    BLOCK_CACTUS,
    /* Plants: two crossed quads with a cut-out texture, not solid (block_is_plant()).
     * No block that is not solid may come before them (chunk_mesh.c's
     * first_air_layer() counts on that); row 5-09's solid blocks follow. */
    BLOCK_SHORT_GRASS, /* tinted like grass */
    BLOCK_FERN,        /* tinted like grass */
    BLOCK_DANDELION,
    BLOCK_POPPY,
    BLOCK_OXEYE_DAISY,
    BLOCK_BLUE_ORCHID,
    BLOCK_DEAD_BUSH,
    /* Row 5-09 (the special blocks, kickoff P-5): solid cubes. Saved ids
     * only ever go at the end, so these come after the plants, and
     * block_is_plant() stops at the dead bush. */
    BLOCK_CRAFTING_TABLE, /* L on it opens the 3 by 3 crafting grid (craft.h) */
    /* A chest (chest.h): L on it opens what it holds. Four ids, one for
     * each way its front can face (block_turned()); the first is the one
     * held, dropped and made, its front to +x. */
    BLOCK_CHEST,
    BLOCK_CHEST_SOUTH, /* front to +z */
    BLOCK_CHEST_WEST,  /* front to -x */
    BLOCK_CHEST_NORTH, /* front to -z */
    /* A furnace (furnace.h): L on it opens it, the screen a chest's is
     * (chest.h); it cooks what it holds with what it burns. Four ids as
     * the chest's, the first held, dropped and made. */
    BLOCK_FURNACE,
    BLOCK_FURNACE_SOUTH,
    BLOCK_FURNACE_WEST,
    BLOCK_FURNACE_NORTH,
    /* Row 5-10: glass, made from sand in a furnace. Solid (nothing walks
     * through it) but not opaque (block_opaque()): the blocks behind it
     * show through its clear texels, torch light goes through it, and it
     * hides only the faces of glass beside it. */
    BLOCK_GLASS,
    /* Row 5-10: a ladder, a flat panel hung on the side of a solid block
     * (its wall). Not solid: the player walks into its cell, and there
     * climbs (player.h). Four ids, one for each way it faces, away from
     * its wall; the first is the one held, dropped and made, facing +x
     * (its wall on its -x side). It falls when its wall breaks. */
    BLOCK_LADDER,
    BLOCK_LADDER_SOUTH, /* faces +z */
    BLOCK_LADDER_WEST,  /* faces -x */
    BLOCK_LADDER_NORTH, /* faces -z */
    /* Row 5-10: a door, two cells high, each half its own id. Sixteen ids:
     * BLOCK_DOOR + k + 4 * open + 8 * upper, k the way it was turned
     * (block_turned(), as a chest's: shut, its panel is on the side toward
     * the player who put it down). BLOCK_DOOR itself, shut and the lower
     * half, is the one held, dropped and made. Not solid and not opaque;
     * a shut one stops the player all the same (player_solid()). */
    BLOCK_DOOR,
    BLOCK_DOOR_END = BLOCK_DOOR + 15,
    /* Row 5-10: a bed, two cells long, each half its own id. Eight ids:
     * BLOCK_BED + k + 4 * head, k the way it was turned (block_turned(), as
     * a chest's): the foot where it was put, the head one step on, away
     * from the player who put it down. BLOCK_BED itself, a foot, is the
     * one held, dropped and made. Not solid and not opaque; the player
     * cannot walk into one all the same (player_solid()). */
    BLOCK_BED,
    BLOCK_BED_END = BLOCK_BED + 7,
    /* Row 6-03 (farm.h): farmland, grass or dirt a hoe has tilled. Solid,
     * its top furrowed, dirt round it; breaking it drops dirt. */
    BLOCK_FARMLAND,
    /* Wheat, planted from seeds on farmland, growing in four stages, each
     * its own id: BLOCK_WHEAT just planted up to BLOCK_WHEAT_RIPE. A plant
     * (block_is_plant()), and a crop (block_is_crop()): a block put down
     * aimed at it does not take its place, and the picker leaves it out. */
    BLOCK_WHEAT,
    BLOCK_WHEAT_RIPE = BLOCK_WHEAT + 3,
    /* Row 6-06 (rail.h): a rail, flat on the block under it, for a
     * minecart. Ten ids, one for each shape: BLOCK_RAIL + RAIL_*. Not
     * solid and not opaque; gone when the block under it goes. BLOCK_RAIL
     * itself, straight along z, is the one held, dropped and made; laid
     * down, a rail takes the shape the rails round it ask for. */
    BLOCK_RAIL,
    BLOCK_RAIL_END = BLOCK_RAIL + 9,
    /* Row 7-10 (sign.h): a sign, a solid block of planks with a board on
     * its front, and on the board the words the player typed. Four ids as
     * the chest's (block_turned(): its front toward the player who put it
     * down); the first is the one held, dropped and made, its front to +x. */
    BLOCK_SIGN,
    BLOCK_SIGN_SOUTH, /* front to +z */
    BLOCK_SIGN_WEST,  /* front to -x */
    BLOCK_SIGN_NORTH, /* front to -z */
    /* shp- group: shaped blocks (shape.h), less than a whole cube. One id
     * each, whichever way it is turned: the way, the half and open or shut
     * are the cell's state (chunk.h, chunk_state.h), so every new wood's
     * stairs and slab cost two ids, not sixteen. Stairs and slabs take
     * their looks, sound, map colour, break time and tool from the block
     * they are cut from (shape.c's material table). */
    BLOCK_OAK_STAIRS,
    BLOCK_COBBLE_STAIRS,
    BLOCK_STONE_STAIRS,
    BLOCK_SANDSTONE_STAIRS,
    BLOCK_OAK_SLAB,
    BLOCK_COBBLE_SLAB,
    BLOCK_STONE_SLAB,
    BLOCK_SANDSTONE_SLAB,
    BLOCK_OAK_TRAPDOOR,
    BLOCK_OAK_FENCE,
    BLOCK_OAK_FENCE_GATE,
    BLOCK_GLASS_PANE,
    /* sto- group: storage, fishing and enchanting. A barrel (box.h: 27
     * slots like a chest's, never two joined) and an enchanting table (its
     * Box's slot 0 the tool put in it, enchant.h). Plain cubes, not turned. */
    BLOCK_BARREL,
    BLOCK_ENCHANT_TABLE,
    /* cav- group: caves, ores and lava (world gen, caves.h and ores.h).
     * Ores are solid stone with flecks in it; lava is still, solid (the
     * player cannot walk into it), lights the cells round it like a torch
     * and hurts the player touching it (lava.h). All below 128, so the
     * fluid SWAR paths that test ids against 128 are safe. */
    BLOCK_COAL_ORE,
    BLOCK_IRON_ORE,
    BLOCK_GOLD_ORE,
    BLOCK_DIAMOND_ORE,
    BLOCK_LAVA,
    /* blk- group (overnight 11-30, blk.h): planks in the logs' order. */
    BLOCK_BIRCH_PLANKS,
    BLOCK_SPRUCE_PLANKS,
    BLOCK_DARK_OAK_PLANKS,
    BLOCK_JUNGLE_PLANKS,
    BLOCK_ACACIA_PLANKS,
    /* Saplings (plants; past 128, which chunk_layers.c takes) in the leaves' order. */
    BLOCK_OAK_SAPLING,
    BLOCK_BIRCH_SAPLING,
    BLOCK_SPRUCE_SAPLING,
    BLOCK_DARK_OAK_SAPLING,
    BLOCK_JUNGLE_SAPLING,
    BLOCK_ACACIA_SAPLING,
    BLOCK_BOOKSHELF,
    /* Wool in Minecraft's sixteen colours, white first. */
    BLOCK_WOOL_WHITE,
    BLOCK_WOOL_ORANGE,
    BLOCK_WOOL_MAGENTA,
    BLOCK_WOOL_LIGHT_BLUE,
    BLOCK_WOOL_YELLOW,
    BLOCK_WOOL_LIME,
    BLOCK_WOOL_PINK,
    BLOCK_WOOL_GRAY,
    BLOCK_WOOL_LIGHT_GRAY,
    BLOCK_WOOL_CYAN,
    BLOCK_WOOL_PURPLE,
    BLOCK_WOOL_BLUE,
    BLOCK_WOOL_BROWN,
    BLOCK_WOOL_GREEN,
    BLOCK_WOOL_RED,
    BLOCK_WOOL_BLACK,
    BLOCK_BRICKS,
    BLOCK_STONE_BRICKS,
    BLOCK_MOSSY_STONE_BRICKS,
    BLOCK_CRACKED_STONE_BRICKS,
    BLOCK_SMOOTH_STONE,
    BLOCK_CUT_SANDSTONE,
    BLOCK_CHISELED_SANDSTONE,
    BLOCK_HAY_BALE,
    BLOCK_PUMPKIN,
    BLOCK_CARVED_PUMPKIN, /* a face on every side: one id, not four turned ones */
    BLOCK_MELON,
    BLOCK_CLAY,
    BLOCK_PACKED_ICE,
    BLOCK_OBSIDIAN,
    BLOCK_JACK_O_LANTERN, /* a carved pumpkin lit inside; solid */
    BLOCK_LANTERN,        /* a small lamp on the floor; not solid (mesh_lantern()) */
    /* fxi-: flowing lava (lava_rules.h), its level in its id, then falling
     * lava; all lava (block_is_lava()): solid, drawn and hurting as still
     * lava is, but giving no light of its own. Together, in this order. */
    BLOCK_LAVA_FLOW_1,
    BLOCK_LAVA_FLOW_2,
    BLOCK_LAVA_FLOW_3,
    BLOCK_LAVA_FALL,
    /* itm-: sugar cane (a plant, cane.h) and the cobweb (crossed quads, not solid). */
    BLOCK_SUGAR_CANE,
    BLOCK_COBWEB,
    /* dye- group: lapis ore (ores.c), a cocoa pod facing +x, south (+z),
     * west and north, as the ladders do, its jungle log one step the other
     * way (block_ore.h), and lily of the valley, a flower (a plant). */
    BLOCK_LAPIS_ORE,
    BLOCK_COCOA,
    BLOCK_COCOA_SOUTH,
    BLOCK_COCOA_WEST,
    BLOCK_COCOA_NORTH,
    BLOCK_LILY_OF_THE_VALLEY,
    /* cocoa-: the pod's two younger stages (BLOCK_COCOA is the ripe one), each
     * facing as BLOCK_COCOA .. BLOCK_COCOA_NORTH do: small, then medium. */
    BLOCK_COCOA_SMALL,
    BLOCK_COCOA_SMALL_SOUTH,
    BLOCK_COCOA_SMALL_WEST,
    BLOCK_COCOA_SMALL_NORTH,
    BLOCK_COCOA_MID,
    BLOCK_COCOA_MID_SOUTH,
    BLOCK_COCOA_MID_WEST,
    BLOCK_COCOA_MID_NORTH,
    /* circ- group: circuits (circ.h): red ore, red dust (its power in its
     * cell's state), red torch, lever, button, lamp off and lit, repeater. */
    BLOCK_RED_ORE,
    BLOCK_RED_DUST,
    BLOCK_RED_TORCH,
    BLOCK_LEVER,
    BLOCK_BUTTON,
    BLOCK_LAMP,
    BLOCK_LAMP_LIT,
    BLOCK_REPEATER,
    /* und- (row 9-21): the underworld's blocks (under.h). Saved ids: only ever add at the end. */
    BLOCK_RIFT,       /* the lit doorway in an obsidian frame: not solid, glows (under_portal.h) */
    BLOCK_CINDERROCK, /* the underworld's dark red rock */
    BLOCK_ASHSAND,    /* grey ash on its cavern floors */
    BLOCK_EMBERGLOW,  /* glowing knots in its ceilings */
    BLOCK_EMERALD_ORE, /* vil-: deep in mountain stone (ores_emerald.c); drops an emerald */
    /* mel- group (melon.h, block_stem.h): pumpkin then melon stems, four stages each. Add at the end only. */
    BLOCK_PUMPKIN_STEM,
    BLOCK_MELON_STEM = BLOCK_PUMPKIN_STEM + 4,
    BLOCK_STEM_LAST = BLOCK_MELON_STEM + 3,
#include "block_more_ids.h" /* the v0.4.0 blocks */
#include "block_build_ids.h" /* BUILD-4, -5, -6: pistons and the rest, the last ids */
    BLOCK_COUNT = BLOCK_BUILD_END
};

/* The blk- group's first and last ids (blk.h). */
#define BLOCK_BLK_FIRST BLOCK_BIRCH_PLANKS
#define BLOCK_BLK_LAST BLOCK_LANTERN

/* Overnight 11-30 (ids): a block's id is a byte in a chunk (chunk.h), a
 * chunk file and map.dat, so every id from 0 to 255 may be a block's, and
 * no more. (The items start past them, item.h.) */
_Static_assert(BLOCK_COUNT <= 256, "a block id must fit a chunk's byte");
_Static_assert(BLOCK_LAVA < 128, "cav- group: lava and the ores stay under the SWAR fluid test");
#include "block_stem.h" /* the stems (mel- group), kept apart for block.h's length */

/* Is id a block's (0 up to BLOCK_COUNT)? Takes an int, so a saved byte
 * can be checked with no warning once BLOCK_COUNT reaches 256 (overnight
 * 11-30: ids). */
static inline bool block_id_ok(int id)
{
    return id >= 0 && id < BLOCK_COUNT;
}

/* The six faces of a block, by the way they face. */
enum {
    FACE_POS_X,
    FACE_NEG_X,
    FACE_POS_Y, /* top */
    FACE_NEG_Y, /* bottom */
    FACE_POS_Z,
    FACE_NEG_Z,
    FACE_COUNT
};

/* The step to the cell over face f along x and along z (row 5-10): 1, -1
 * or 0. */
static inline int block_face_dx(int face)
{
    return (face == FACE_POS_X) - (face == FACE_NEG_X);
}

static inline int block_face_dz(int face)
{
    return (face == FACE_POS_Z) - (face == FACE_NEG_Z);
}

/* The TILE_* (blocktex.h) for one face of a block, or -1 for air or a
 * value out of range. */
int block_face_tile(int block, int face);

/* A plant (row 4-03): short grass up to the dead bush, row 6-03's wheat
 * at any stage, the blk- group's saplings and itm-'s sugar cane. Not solid, drawn as crossed
 * quads, gone when the block under it goes. */
static inline bool block_is_plant(int block)
{
    return (block >= BLOCK_SHORT_GRASS && block <= BLOCK_DEAD_BUSH) ||
           (block >= BLOCK_WHEAT && block <= BLOCK_WHEAT_RIPE) || (block >= BLOCK_CARROTS && block <= BLOCK_POTATOES_RIPE) || /* PLAY-7 */
           (block >= BLOCK_OAK_SAPLING && block <= BLOCK_ACACIA_SAPLING) || block == BLOCK_SUGAR_CANE ||
           block == BLOCK_LILY_OF_THE_VALLEY || block_is_stem(block) || (block >= BLOCK_TULIP && block <= BLOCK_LARGE_FERN); /* dye-, mel-, BLK-18, -19 */
}

/* Row 6-03: wheat (PLAY-7: carrots, potatoes), at any stage of its growth. */
static inline bool block_is_crop(int block)
{
    return (block >= BLOCK_WHEAT && block <= BLOCK_WHEAT_RIPE) || block_is_stem(block) || (block >= BLOCK_CARROTS && block <= BLOCK_POTATOES_RIPE); /* mel-: and the stems; PLAY-7 */
}

/* Is the block a solid cube: something the player cannot walk through?
 * Every block is except air, a torch, water and the plants (and anything
 * not a block): row 5-09's crafting table is, and row 5-10's glass. */
bool block_solid(int block);

/* Is the block a solid cube nothing shows through: one that hides the
 * faces of every block beside it, shades their corners and stops torch
 * light? Every solid block except glass (row 5-10). */
bool block_opaque(int block);

/* The ladder that faces `face` (a side FACE_*): the one put down against
 * the side of a block that faces that way. BLOCK_AIR for the top, the
 * bottom or a value out of range: a ladder hangs only on a side. */
int block_ladder_facing(int face);

/* The side FACE_* a ladder faces (its wall is one step the other way);
 * -1 for anything not a ladder. */
int block_ladder_face(int block);

/* Row 7-10: the side FACE_* a sign's board (and its words) is on; -1 for
 * anything not a sign. */
int block_sign_face(int block);

#include "block_door.h" /* doors and beds, kept apart for block.h's length */

/* Row 6-06: a rail, whatever its shape (rail.h). */
static inline bool block_is_rail(int block)
{
    return block >= BLOCK_RAIL && block <= BLOCK_RAIL_END;
}

/* Does the block keep things in a Box (box.h): a chest, a furnace, a
 * barrel or an enchanting table (sto-), a hopper or a dropper (BUILD-6)? */
static inline bool block_holds(int block)
{
    return block_is_chest(block) || block_is_furnace(block) || block == BLOCK_BARREL ||
           block == BLOCK_ENCHANT_TABLE || block == BLOCK_ANVIL || block == BLOCK_BREWING_STAND || block == BLOCK_HOPPER ||
           block == BLOCK_DROPPER;
}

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

#include "block_ore.h" /* the ores, lava, the lights and cocoa (dye-), kept apart for block.h's length */
#include "block_circ.h" /* circ- group: its ids' kinds, kept apart for block.h's length */

/* Is the block water of any kind: still (BLOCK_WATER), flowing or falling
 * (row 4-04)? Everything that treats water as water asks this, never
 * BLOCK_WATER alone. */
bool block_is_water(int block);

#endif
