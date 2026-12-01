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
    BLOCK_ICE,               /* solid and opaque for now: frozen seas and rivers */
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
    BLOCK_COUNT
};

/* Overnight 11-30 (ids): a block's id is a byte in a chunk (chunk.h), a
 * chunk file and map.dat, so every id from 0 to 255 may be a block's, and
 * no more. (The items start past them, item.h.) */
_Static_assert(BLOCK_COUNT <= 256, "a block id must fit a chunk's byte");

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

/* A plant (row 4-03): short grass up to the dead bush, and row 6-03's
 * wheat at any stage. Not solid, drawn as crossed quads, gone when the
 * block under it goes. */
static inline bool block_is_plant(int block)
{
    return (block >= BLOCK_SHORT_GRASS && block <= BLOCK_DEAD_BUSH) ||
           (block >= BLOCK_WHEAT && block <= BLOCK_WHEAT_RIPE);
}

/* Row 6-03: wheat, at any stage of its growth. */
static inline bool block_is_crop(int block)
{
    return block >= BLOCK_WHEAT && block <= BLOCK_WHEAT_RIPE;
}

/* Is the block a solid cube: something the player cannot walk through?
 * Every block is except air, a torch, water and the plants (and anything
 * not a block): row 5-09's crafting table is, and row 5-10's glass. */
bool block_solid(int block);

/* Is the block a solid cube nothing shows through: one that hides the
 * faces of every block beside it, shades their corners and stops torch
 * light? Every solid block except glass (row 5-10). */
bool block_opaque(int block);

/* Row 5-09: a chest, whichever way it faces. */
static inline bool block_is_chest(int block)
{
    return block >= BLOCK_CHEST && block <= BLOCK_CHEST_NORTH;
}

/* Row 5-09: a furnace, whichever way it faces. */
static inline bool block_is_furnace(int block)
{
    return block >= BLOCK_FURNACE && block <= BLOCK_FURNACE_NORTH;
}

/* Row 7-10: a sign, whichever way it faces. */
static inline bool block_is_sign(int block)
{
    return block >= BLOCK_SIGN && block <= BLOCK_SIGN_NORTH;
}

/* Row 5-10: a ladder, whichever way it faces. */
static inline bool block_is_ladder(int block)
{
    return block >= BLOCK_LADDER && block <= BLOCK_LADDER_NORTH;
}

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

/* shp-: every kind of door by its first id, sixteen ids each laid out as
 * BLOCK_DOOR's. A door of another wood is one more X() here (its sixteen
 * ids in the block list, its tiles a line in block.c's k_doors). */
#define BLOCK_DOOR_IDS 16
#define BLOCK_DOORS(X) X(BLOCK_DOOR)

/* The first id of the door kind block is a half of; -1 for anything not a
 * door. */
static inline int block_door_first(int block)
{
#define BLOCK_DOOR_IS(first) if (block >= (first) && block < (first) + BLOCK_DOOR_IDS) return (first);
    BLOCK_DOORS(BLOCK_DOOR_IS)
#undef BLOCK_DOOR_IS
    return -1;
}

/* Row 5-10: a door, either half, shut or open, whichever way it faces. */
static inline bool block_is_door(int block)
{
    return block_door_first(block) >= 0;
}

/* Is it a door standing open? A door's upper half? A shut door? (Each
 * false for anything not a door.) */
static inline bool block_door_open(int block)
{
    return block_is_door(block) && ((block - block_door_first(block)) & 4) != 0;
}

static inline bool block_door_upper(int block)
{
    return block_is_door(block) && ((block - block_door_first(block)) & 8) != 0;
}

static inline bool block_door_shut(int block)
{
    return block_is_door(block) && ((block - block_door_first(block)) & 4) == 0;
}

/* A door half, open or shut as asked, the same half facing the same way. */
static inline int block_door_with_open(int block, bool open)
{
    int first = block_door_first(block);

    return first + (((block - first) & ~4) | (open ? 4 : 0));
}

/* A door half's other half (the upper one for the lower, and back), open
 * or shut the same and facing the same way. */
static inline int block_door_other(int block)
{
    int first = block_door_first(block);

    return first + ((block - first) ^ 8);
}

/* The side FACE_* of its cell a door's panel is against: shut, the side
 * toward the player who put it down; open, the next side round from that
 * (k_front order), having swung on the corner the two share. -1 for
 * anything not a door. */
int block_door_face(int block);

/* shp-: a door's tile (TILE_*, blocktex.h) for its hotbar picture, or for
 * its upper or lower half; -1 for anything not a door. */
int block_door_icon(int block);
int block_door_tile(int block);

/* Row 5-10: a bed, either half, whichever way it faces. */
static inline bool block_is_bed(int block)
{
    return block >= BLOCK_BED && block <= BLOCK_BED_END;
}

/* Is it a bed's head half (false for anything not a bed)? */
static inline bool block_bed_head(int block)
{
    return block_is_bed(block) && ((block - BLOCK_BED) & 4) != 0;
}

/* A bed half's other half (the head for the foot, and back), facing the
 * same way. */
static inline int block_bed_other(int block)
{
    return BLOCK_BED + ((block - BLOCK_BED) ^ 4);
}

/* The side FACE_* of its cell a bed half's other half is on: from the
 * foot, away from the player who put it down; from the head, back toward
 * them. -1 for anything not a bed. */
int block_bed_face(int block);

/* Row 6-06: a rail, whatever its shape (rail.h). */
static inline bool block_is_rail(int block)
{
    return block >= BLOCK_RAIL && block <= BLOCK_RAIL_END;
}

/* Does the block keep things in a Box (box.h): a chest, a furnace, a
 * barrel or an enchanting table (sto-)? */
static inline bool block_holds(int block)
{
    return block_is_chest(block) || block_is_furnace(block) || block == BLOCK_BARREL ||
           block == BLOCK_ENCHANT_TABLE;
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

/* Is the block water of any kind: still (BLOCK_WATER), flowing or falling
 * (row 4-04)? Everything that treats water as water asks this, never
 * BLOCK_WATER alone. */
bool block_is_water(int block);

#endif
