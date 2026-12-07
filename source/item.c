#include "item.h"

#include <stddef.h>

#include "block.h"
#include "blocktex.h"
#include "bucket.h"
#include "crops.h"
#include "dye.h"
#include "item_more.h"
#include "melon.h"
#include "snow.h"
#include "tool.h"
#include "tool_more.h"

bool item_is(int id)
{
    return id >= ITEM_FIRST && id < ITEM_END;
}

bool item_slot_ok(int id)
{
    return (id >= BLOCK_AIR && id < BLOCK_COUNT) || item_is(id);
}

int item_slot_from_byte(int byte, int first, int end)
{
    if (byte < first)
        return byte;
    return byte < end ? byte - first + ITEM_FIRST : ITEM_ID_BAD;
}

int item_food(int id)
{
    switch (id) {
    case ITEM_APPLE:       return ITEM_APPLE_FOOD;
    case ITEM_RAW_PORK:    return ITEM_RAW_PORK_FOOD;
    case ITEM_COOKED_PORK: return ITEM_COOKED_PORK_FOOD;
    case ITEM_RAW_BEEF:    return ITEM_RAW_BEEF_FOOD;
    case ITEM_COOKED_BEEF: return ITEM_COOKED_BEEF_FOOD;
    case ITEM_RAW_MUTTON:    return ITEM_RAW_MUTTON_FOOD; /* row 6-01g */
    case ITEM_COOKED_MUTTON: return ITEM_COOKED_MUTTON_FOOD;
    case ITEM_RAW_CHICKEN:    return ITEM_RAW_CHICKEN_FOOD; /* row 6-01h */
    case ITEM_COOKED_CHICKEN: return ITEM_COOKED_CHICKEN_FOOD;
    case ITEM_BREAD:       return ITEM_BREAD_FOOD; /* row 6-03 */
    case ITEM_RAW_FISH:    return ITEM_RAW_FISH_FOOD; /* sto- */
    case ITEM_COOKED_FISH: return ITEM_COOKED_FISH_FOOD;
    case ITEM_MELON_SLICE: return ITEM_MELON_SLICE_FOOD; /* mel- */
    default:               return item_more_food(id); /* the v0.4.0 item picks */
    }
}

int item_tile(int id)
{
    int b = tool_base(id); /* an upgraded tool looks like its plain one (row 6-07) */

    if (tool_more_is(id)) /* ITM-13: a tool, but its tile is in the item picks' */
        return tool_more_tile(id);
    if (id == ITEM_FLINT_STEEL) /* PLAY-3: a tool of no kind, as the rod */
        return TILE_FLINT_STEEL;
    if (id == ITEM_SHEARS) /* ITM-1 */
        return TILE_SHEARS;
    if (id == ITEM_FISHING_ROD) /* sto-: a tool of no kind, not in the tools' order */
        return TILE_FISHING_ROD;
    if (b == ITEM_WOOD_HOE || b == ITEM_STONE_HOE) /* row 6-03 */
        return b == ITEM_WOOD_HOE ? TILE_WOOD_HOE : TILE_STONE_HOE;
    if (b == ITEM_IRON_PICKAXE) /* cav- group: past the others (swd-: enchanted too) */
        return TILE_IRON_PICKAXE;
    if (b == ITEM_WOOD_SWORD || b == ITEM_STONE_SWORD) /* swd-: in the itm- group's row, enchanted too */
        return b == ITEM_WOOD_SWORD ? TILE_WOOD_SWORD : TILE_STONE_SWORD;
    if (b >= ITEM_IRON_SWORD && b <= ITEM_DIAMOND_SWORD) /* row 9-08: spare tiles, enchanted too */
        return TILE_IRON_SWORD + (b - ITEM_IRON_SWORD);
    if (tool_is(id)) /* the tools' tiles lie in their ids' order */
        return TILE_WOOD_PICKAXE + (b - ITEM_WOOD_PICKAXE);
    if (dye_item_tile(id) >= 0) /* dye- group */
        return dye_item_tile(id);
    switch (id) {
    case ITEM_APPLE:       return TILE_APPLE;
    case ITEM_STICK:       return TILE_STICK;
    case ITEM_CHARCOAL:    return TILE_CHARCOAL;
    case ITEM_RAW_PORK:    return TILE_RAW_PORK;
    case ITEM_COOKED_PORK: return TILE_COOKED_PORK;
    case ITEM_RAW_BEEF:    return TILE_RAW_BEEF;
    case ITEM_COOKED_BEEF: return TILE_COOKED_BEEF;
    case ITEM_RAW_MUTTON:    return TILE_RAW_MUTTON; /* row 6-01g */
    case ITEM_COOKED_MUTTON: return TILE_COOKED_MUTTON;
    case ITEM_RAW_CHICKEN:    return TILE_RAW_CHICKEN; /* row 6-01h */
    case ITEM_COOKED_CHICKEN: return TILE_COOKED_CHICKEN;
    case ITEM_SEEDS:       return TILE_SEEDS; /* row 6-03 */
    case ITEM_WHEAT:       return TILE_WHEAT;
    case ITEM_BREAD:       return TILE_BREAD;
    case ITEM_BOAT:        return TILE_BOAT; /* row 6-06 */
    case ITEM_MINECART:    return TILE_MINECART;
    case ITEM_STRING:      return TILE_STRING; /* sto- */
    case ITEM_RAW_FISH:    return TILE_RAW_FISH;
    case ITEM_COOKED_FISH: return TILE_COOKED_FISH;
    case ITEM_COAL:        return TILE_COAL; /* cav- group */
    case ITEM_IRON_INGOT:  return TILE_IRON_INGOT;
    case ITEM_GOLD_INGOT:  return TILE_GOLD_INGOT;
    case ITEM_DIAMOND:     return TILE_DIAMOND;
    case ITEM_BUCKET:       return TILE_EMPTY_BUCKET; /* bkt- group */
    case ITEM_WATER_BUCKET: return TILE_WATER_BUCKET;
    case ITEM_LAVA_BUCKET:  return TILE_LAVA_BUCKET;
    case ITEM_LEATHER:      return TILE_LEATHER; /* itm- group */
    case ITEM_PAPER:        return TILE_PAPER;
    case ITEM_BOOK:         return TILE_BOOK;
    case ITEM_IRON_NUGGET:  return TILE_IRON_NUGGET;
    case ITEM_BONE:         return TILE_BONE; /* pets- */
    case ITEM_EMERALD:      return TILE_EMERALD; /* vil- */
    case ITEM_PUMPKIN_SEEDS: return TILE_PUMPKIN_SEEDS; /* mel- */
    case ITEM_MELON_SEEDS:   return TILE_MELON_SEEDS;
    case ITEM_MELON_SLICE:   return TILE_MELON_SLICE;
    case ITEM_BOW:           return TILE_BOW_FIRST; /* PLAY-2 */
    case ITEM_ARROW:         return TILE_BOW_FIRST + 1;
    case ITEM_FLINT:         return TILE_BOW_FIRST + 3;
    default: { /* the v0.4.0 item picks; then PLAY-1 armor; -1 for the rest */
        int t = item_more_tile(id);
        return t >= 0 ? t : (id >= ITEM_ARMOR && id < ITEM_ARMOR_END ? TILE_ARMOR_FIRST + (id - ITEM_ARMOR) : -1);
    }
    }
}

int item_count_max(int id)
{
    if (id == ITEM_BUCKET) /* bkt- group: empties stack to 16, full ones alone */
        return BUCKET_STACK;
    if (id == ITEM_SNOWBALL) /* WORLD-3 */
        return SNOWBALL_STACK;
    if (id == ITEM_WATER_BUCKET || id == ITEM_LAVA_BUCKET || id == ITEM_MILK_BUCKET ||
        id == ITEM_ZOOM_LENS || id == ITEM_WATER_BOTTLE || id == ITEM_SADDLE || (id >= ITEM_ARMOR && id < ITEM_ARMOR_END) || id == ITEM_BOW ||
        (id >= ITEM_POTION_HEAL && id <= ITEM_POTION_NIGHT))
        return 1; /* ITM-14: one lens, one slot; ITM-20: water alone; PLAY-1: armor one at a time; PLAY-2: the bow; PLAY-8: potions */
    return tool_is(id) ? tool_uses(id) : STACK_MAX;
}

bool item_apple_drops(uint32_t seed, int x, int y, int z, int block)
{
    uint32_t h;

    if (block != BLOCK_OAK_LEAVES && block != BLOCK_DARK_OAK_LEAVES)
        return false;
    h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
        (uint32_t)z * 0x27D4EB2Fu;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h % ITEM_APPLE_CHANCE == 0;
}

bool item_flint_drops(uint32_t seed, int x, int y, int z, int block)
{
    uint32_t h;

    if (block != BLOCK_GRAVEL)
        return false;
    h = seed * 0x7FEB352Du ^ (uint32_t)x * 0x846CA68Bu ^ (uint32_t)y * 0x9E3779B1u ^ (uint32_t)z * 0x85EBCA77u;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h % ITEM_FLINT_CHANCE == 0;
}

int item_drop_of(int block)
{
    switch (block) {
    case BLOCK_GRASS:
    case BLOCK_SNOWY_GRASS:
        return BLOCK_DIRT;
    case BLOCK_STONE:
        return BLOCK_COBBLESTONE;
    case BLOCK_OAK_LEAVES:
    case BLOCK_BIRCH_LEAVES:
    case BLOCK_SPRUCE_LEAVES:
    case BLOCK_DARK_OAK_LEAVES:
    case BLOCK_JUNGLE_LEAVES:
    case BLOCK_ACACIA_LEAVES:
    case BLOCK_SHORT_GRASS:
    case BLOCK_FERN:
    case BLOCK_TALL_GRASS: /* BLK-19 */
    case BLOCK_LARGE_FERN:
    case BLOCK_DEAD_BUSH:
    case BLOCK_ICE:
    case BLOCK_GLASS: /* row 5-10: it breaks to nothing, as Minecraft's does */
    case BLOCK_GLASS_PANE: /* shp-: so does a pane */
        return BLOCK_AIR;
    case BLOCK_FARMLAND: /* row 6-03 */
        return BLOCK_DIRT;
    case BLOCK_WHEAT_RIPE:
        return ITEM_WHEAT;
    case BLOCK_MELON: /* mel-: slices (melon_slices()), not the block */
        return ITEM_MELON_SLICE;
    case BLOCK_SNOW_LAYER: /* WORLD-3: a ball a layer (use_broke_cell()) */
        return ITEM_SNOWBALL;
    case BLOCK_COAL_ORE: /* cav- group: iron and gold ore drop themselves */
        return ITEM_COAL;
    case BLOCK_DIAMOND_ORE:
        return ITEM_DIAMOND;
    case BLOCK_LAPIS_ORE: /* dye- group: several (dye_drop_count()) */
        return ITEM_LAPIS_LAZULI;
    case BLOCK_EMERALD_ORE: /* vil-: one emerald */
        return ITEM_EMERALD;
    case BLOCK_RED_ORE: /* circ- group: 4 or 5 dust (dye_drop_count()) */
        return BLOCK_RED_DUST;
    case BLOCK_COCOA:
    case BLOCK_COCOA_SOUTH:
    case BLOCK_COCOA_WEST:
    case BLOCK_COCOA_NORTH:
    case BLOCK_COCOA_SMALL:
    case BLOCK_COCOA_SMALL_SOUTH:
    case BLOCK_COCOA_SMALL_WEST:
    case BLOCK_COCOA_SMALL_NORTH:
    case BLOCK_COCOA_MID:
    case BLOCK_COCOA_MID_SOUTH:
    case BLOCK_COCOA_MID_WEST:
    case BLOCK_COCOA_MID_NORTH:
        return ITEM_COCOA_BEANS;
    case BLOCK_LAVA:
    case BLOCK_LAVA_FLOW_1: /* fxi- */
    case BLOCK_LAVA_FLOW_2:
    case BLOCK_LAVA_FLOW_3:
    case BLOCK_LAVA_FALL:
    case BLOCK_COBWEB: /* itm-: string only from a sword (swd-: tool_sword_web()) */
        return BLOCK_AIR;
    default:
        if (block_is_stem(block)) /* mel-: a stem gives its seeds back */
            return melon_seeds_of(block);
        if (block_is_crop(block)) /* not yet ripe: its seed back (PLAY-7: a carrot or potato its own) */
            return crop_item_of(block);
        if (block <= BLOCK_AIR || block >= BLOCK_COUNT || block_is_water(block))
            return BLOCK_AIR;
        return block_unturned(block); /* row 5-09: a chest or furnace, however it faced */
    }
}

/* Put up to n of id into slot (block, count): with fill, only onto a
 * stack of id; without, only into an empty slot. Returns how many went in. */
static int put(int *block, int *count, int id, int n, bool fill)
{
    int room;

    if (fill ? *block != id : *block != BLOCK_AIR)
        return 0;
    room = item_count_max(id) - (fill ? *count : 0); /* bkt-: a bucket's own limit */
    room = room < n ? room : n;
    if (room <= 0)
        return 0;
    *block = id;
    *count = (fill ? *count : 0) + room;
    return room;
}

/* A tool with n uses left, whole into the first empty slot (row 5-08). */
static int give_tool(Hotbar *hb, Bag *bag, int id, int n)
{
    int *block = NULL, *count = NULL, s;

    for (s = 0; s < HOTBAR_SLOTS && block == NULL; s++)
        if (hb->block[s] == BLOCK_AIR) {
            block = &hb->block[s];
            count = &hb->count[s];
        }
    for (s = 0; s < BAG_SLOTS && block == NULL; s++)
        if (bag->block[s] == BLOCK_AIR) {
            block = &bag->block[s];
            count = &bag->count[s];
        }
    if (block == NULL)
        return 0;
    *block = id;
    *count = n < tool_uses(id) ? n : tool_uses(id);
    return n;
}

int item_give_n(Hotbar *hb, Bag *bag, int id, int n)
{
    int given = 0, pass, s;

    if (id == BLOCK_AIR || n <= 0)
        return 0;
    if (tool_is(id))
        return give_tool(hb, bag, id, n);
    for (pass = 0; pass < 2; pass++) { /* onto stacks of id, then into empty slots */
        for (s = 0; s < HOTBAR_SLOTS && given < n; s++)
            given += put(&hb->block[s], &hb->count[s], id, n - given, pass == 0);
        for (s = 0; s < BAG_SLOTS && given < n; s++)
            given += put(&bag->block[s], &bag->count[s], id, n - given, pass == 0);
    }
    return given;
}

void item_lose_all(Hotbar *hb, Bag *bag)
{
    int s;

    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb->block[s] = BLOCK_AIR;
        hb->count[s] = 0;
    }
    bag_init(bag); /* empty, shut, nothing held */
}
