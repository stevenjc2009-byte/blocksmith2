#ifndef ITEM_H
#define ITEM_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "block.h"
#include "hotbar.h"

/* Things a slot holds that are not blocks (roadmap row 5-04). They share
 * the slots' ids with the blocks (block.h), from ITEM_FIRST up, past every
 * block, so a hotbar or bag byte in world.dat is one or the other. An item
 * is never put in the world (place.c turns down every id that is not a
 * block). Items stack like blocks (row 5-05, hotbar.h): eating an apple
 * takes one. Pure C, no 3DS calls, so the PC tests run it. */

/* Past every block id a chunk's byte can hold (0 .. 255, block.h), so
 * every byte is free for a block (overnight 11-30: ids). 64 until row
 * 5-09: world.dat version 7 and older keep the items from 64; 128 until
 * overnight 11-30: world.dat versions 8 and 9 and boxes.dat version 2
 * keep them from 128. Both read as today's (item_slot_from_byte()). A
 * slot's id is saved in 16 bits now (save_info.c, save_boxes.c). */
#define ITEM_FIRST 256
#define ITEM_FIRST_V7 64  /* where they were in world.dat version 7 and older */
#define ITEM_END_V7 72
#define ITEM_FIRST_V9 128 /* and in world.dat versions 8 and 9, boxes.dat version 2 */
#define ITEM_END_V9 168   /* the 40 items there were then: apple up to the twice-upgraded stone hoe */
#define ITEM_ID_BAD 0xFFFF /* what a saved id that is nothing reads as: no slot may hold it */
#define ITEM_TOOL_BASES 8 /* row 6-07: the tools that can be upgraded */

enum {
    ITEM_APPLE = ITEM_FIRST, /* food: oak and dark oak leaves drop it */
    ITEM_STICK,              /* row 5-06: two planks make four (recipe.h) */
    ITEM_WOOD_PICKAXE,       /* row 5-08: the tools (tool.h), wood ones... */
    ITEM_WOOD_AXE,
    ITEM_WOOD_SHOVEL,
    ITEM_STONE_PICKAXE,      /* ...then stone ones, in the same order */
    ITEM_STONE_AXE,
    ITEM_STONE_SHOVEL,
    ITEM_CHARCOAL,           /* row 5-09: a furnace makes it from a log; it burns, and lights torches */
    ITEM_RAW_PORK,           /* row 6-01d: a pig drops it; food */
    ITEM_COOKED_PORK,        /* row 6-01e: a furnace cooks raw pork; better food */
    ITEM_RAW_BEEF,           /* row 6-01f: a cow drops it */
    ITEM_COOKED_BEEF,        /* and a furnace cooks it */
    ITEM_RAW_MUTTON,         /* row 6-01g: a sheep drops it */
    ITEM_COOKED_MUTTON,      /* and a furnace cooks it */
    ITEM_RAW_CHICKEN,        /* row 6-01h: a chicken drops it */
    ITEM_COOKED_CHICKEN,     /* and a furnace cooks it */
    ITEM_SEEDS,              /* row 6-03 (farm.h): short grass and wheat drop them; planted on farmland */
    ITEM_WHEAT,              /* ripe wheat drops it; three make bread */
    ITEM_BREAD,              /* food */
    ITEM_WOOD_HOE,           /* tools (tool.h) that till grass or dirt into farmland */
    ITEM_STONE_HOE,
    ITEM_BOAT,               /* row 6-06 (vehicle.h): put on water, ridden */
    ITEM_MINECART,           /* put on a rail, ridden along the track */
    /* Row 6-07 (tool.h): the eight tools upgraded once, in tool_base()
     * order (wood pickaxe, axe, shovel, stone pickaxe, axe, shovel, wood
     * hoe, stone hoe), then the same eight upgraded twice. */
    ITEM_TOOL_UP1,
    ITEM_TOOL_UP2 = ITEM_TOOL_UP1 + ITEM_TOOL_BASES,
    /* The end of the items there were at overnight 11-30's ids (the
     * twice-upgraded stone hoe the last): every item saved then is under
     * it. New items go on from here. */
    ITEM_END_1130 = ITEM_TOOL_UP2 + ITEM_TOOL_BASES,
    /* sto- group: fishing (fish.h) and enchanting (enchant.h). */
    ITEM_FISHING_ROD = ITEM_END_1130, /* a tool (tool.h) of no kind: casts a bobber */
    ITEM_STRING,             /* two wheat make two; the rod's line */
    ITEM_RAW_FISH,           /* caught with the rod; food */
    ITEM_COOKED_FISH,        /* and a furnace cooks it */
    /* Every tool enchanted (enchant.h): ENCH_KINDS kinds, ENCH_LEVEL_MAX
     * levels each, of each of the 24 tools (plain, upgraded once, twice). */
    ITEM_ENCH,
    ITEM_ENCH_END = ITEM_ENCH + 3 * 3 * 3 * ITEM_TOOL_BASES,
    /* cav- group: what the ores give (caves.h, ores.h). Coal ore drops
     * coal, which burns and lights torches; iron and gold ore drop
     * themselves, which a furnace smelts into ingots; diamond ore drops a
     * diamond. The iron pickaxe (tool.h), made from three iron ingots and
     * two sticks, is the one that digs gold and diamond ore; it is not
     * upgraded (row 6-07's upgrades stay the eight tools before it). */
    ITEM_COAL = ITEM_ENCH_END,
    ITEM_IRON_INGOT,
    ITEM_GOLD_INGOT,
    ITEM_DIAMOND,
    ITEM_IRON_PICKAXE,
    /* bkt- group: buckets (bucket.h), as Minecraft's. Three iron ingots in
     * a V make an empty one; it takes up a water or lava source and holds
     * it, and pours it out again. Empty ones stack to BUCKET_STACK, full
     * ones one to a slot. */
    ITEM_BUCKET,
    ITEM_WATER_BUCKET,
    ITEM_LAVA_BUCKET,
    /* Every tool with Silk Touch (enchant.h, silk.h), after every other item
     * so that no saved id moves: ITEM_SILK + the tool's place among the 24. */
    ITEM_SILK,
    ITEM_SILK_END = ITEM_SILK + 3 * ITEM_TOOL_BASES,
    /* itm- group: a cow drops leather; three sugar cane make paper, paper
     * and leather a book; an iron ingot breaks into nine nuggets. */
    ITEM_LEATHER = ITEM_SILK_END,
    ITEM_PAPER,
    ITEM_BOOK,
    ITEM_IRON_NUGGET,
    /* swd- group: the wood and stone swords (tool.h), as Minecraft's; then
     * the iron pickaxe enchanted (enchant.h's ench_can(), mapped in enchant.c): ITEM_IRON_ENCH
     * + (kind - 1) * 3 + level - 1 for the three levelled kinds, and its
     * Silk Touch last. After every other item, so that no saved id moves. */
    ITEM_WOOD_SWORD,
    ITEM_STONE_SWORD,
    ITEM_IRON_ENCH,
    ITEM_IRON_SILK = ITEM_IRON_ENCH + 3 * 3,
    ITEM_IRON_ENCH_END,
    /* dye- group (dye.h): an ink sac (a squid drops it), cocoa beans (a
     * cocoa pod drops them; they plant a pod on a jungle log) and lapis
     * lazuli (lapis ore drops it), each crafting into a dye; then the 16
     * dyes, in the wool's order (BLOCK_WOOL_WHITE on), so a dye's wool is
     * BLOCK_WOOL_WHITE + (dye - ITEM_DYE_WHITE). After every other item,
     * so that no saved id moves. */
    ITEM_INK_SAC = ITEM_IRON_ENCH_END,
    ITEM_COCOA_BEANS,
    ITEM_LAPIS_LAZULI,
    ITEM_DYE_WHITE,
    ITEM_DYE_GREEN = ITEM_DYE_WHITE + (BLOCK_WOOL_GREEN - BLOCK_WOOL_WHITE), /* a cactus smelted (furnace.c) */
    ITEM_DYE_END = ITEM_DYE_WHITE + 16,
    /* swd- group 2: the two swords enchanted (enchant.h, mapped in
     * enchant.c): ITEM_SWORD_ENCH + sword * 6 + (Sharpness ? 3 : 0) +
     * level - 1, sword 0 wood, 1 stone. Sharpness and Unbreaking only, as
     * Minecraft's within the kinds here. After every other item. */
    ITEM_SWORD_ENCH = ITEM_DYE_END,
    ITEM_SWORD_ENCH_END = ITEM_SWORD_ENCH + 2 * 2 * 3,
    /* swd- group 3 (row 9-08): the iron, gold and diamond swords (tool.h),
     * then the three enchanted, ITEM_SWORD_ENCH2 + (sword - 2) * 6 + the
     * same offset as above. After every other item, so that no saved id
     * moves: every id saved before this row reads as it did. */
    ITEM_IRON_SWORD = ITEM_SWORD_ENCH_END,
    ITEM_GOLD_SWORD,
    ITEM_DIAMOND_SWORD,
    ITEM_SWORD_ENCH2,
    ITEM_SWORD_ENCH2_END = ITEM_SWORD_ENCH2 + 3 * 2 * 3,
    /* pets-: a wolf's taming bone (pet.h), dropped by a ghoul. After every other item. */
    ITEM_BONE = ITEM_SWORD_ENCH2_END,
    /* vil- group: the emerald villagers trade in (trade.h). After every other item. */
    ITEM_EMERALD,
    /* mel- group (melon.h): the seeds that plant the stems, and the melon's slice. After every other item. */
    ITEM_PUMPKIN_SEEDS,
    ITEM_MELON_SEEDS,
    ITEM_MELON_SLICE,
    /* The v0.4.0 item picks (item_more.h): after every other item, so no saved id moves. */
    ITEM_GOLD_NUGGET, /* ITM-23 */
    ITEM_FEATHER,     /* ITM-22: a chicken drops it */
    ITEM_EGG,         /* ITM-10: so does it */
    ITEM_GOLDEN_APPLE, /* ITM-7: an apple and eight gold nuggets; heals a lot */
    ITEM_COOKIE,       /* ITM-9: wheat, cocoa beans, wheat */
    ITEM_RAW_SALMON,   /* ITM-12: the rod catches it too; the furnace cooks it */
    ITEM_COOKED_SALMON,
    ITEM_PUFFERFISH,   /* ITM-12: the small puffer fish: raw only */
    ITEM_MILK_BUCKET,  /* ITM-6: an empty bucket milks a cow; drinking it gives the bucket back */
    ITEM_CLOCK,        /* ITM-3: shows the time of day on the bottom screen while held */
    /* ITM-13: iron, gold, diamond: the axes, the shovels, the hoes (tool_more.h) */
    ITEM_IRON_AXE, ITEM_GOLD_AXE, ITEM_DIAMOND_AXE,
    ITEM_IRON_SHOVEL, ITEM_GOLD_SHOVEL, ITEM_DIAMOND_SHOVEL,
    ITEM_IRON_HOE, ITEM_GOLD_HOE, ITEM_DIAMOND_HOE,
    ITEM_ZOOM_LENS,    /* ITM-14: a spyglass: held, the world is seen three times nearer (item_zoom.h) */
    ITEM_GLASS_BOTTLE, /* ITM-20: L at a water source fills it (item_bottle.h) */
    ITEM_WATER_BOTTLE, /* ITM-20: drunk, it fills one food point and gives the glass bottle back */
    /* PLAY-1 (armor.h): twelve armor pieces, id ITEM_ARMOR + kind * 4 + place. After every other item. */
    ITEM_ARMOR,
    ITEM_ARMOR_END = ITEM_ARMOR + 12,
    /* PLAY-2 (arrow.h): the bow, its arrows, a chicken's feather and flint from gravel. After every other item. */
    ITEM_BOW = ITEM_ARMOR_END,
    ITEM_ARROW,
    ITEM_FLINT,
    ITEM_FLINT_STEEL, /* PLAY-3 (fire.h): an iron ingot and a flint; lights a flammable block. A tool of no kind */
    ITEM_CARROT,        /* PLAY-7 (crops.h): planted on farmland, carrots grow; food. The grower sells them */
    ITEM_POTATO,        /* PLAY-7: planted the same; food raw, better baked */
    ITEM_BAKED_POTATO,  /* PLAY-7: a potato from the furnace */
    ITEM_BONE_MEAL,     /* PLAY-7: a bone makes three; L on a crop ripens it, on a sapling grows its tree */
    ITEM_SHEARS,        /* ITM-1 (shears.h): two iron ingots corner to corner; a tool of no kind */
    ITEM_FORTUNE,       /* PLAY-9 (enchant.h): pickaxes, shovels and axes with Fortune I..III, each upgrade */
    ITEM_FORTUNE_END = ITEM_FORTUNE + (3 * ITEM_TOOL_BASES + 1) * 3,
    ITEM_SWORD_ENCH3 = ITEM_FORTUNE_END, /* PLAY-9: the 5 swords with Knockback, then Looting, I..III */
    ITEM_SWORD_ENCH3_END = ITEM_SWORD_ENCH3 + 5 * 2 * 3,
    ITEM_POTION_HEAL = ITEM_SWORD_ENCH3_END, /* PLAY-8 (potion.h): brewed at a brewing stand, drunk with L */
    ITEM_POTION_SPEED,
    ITEM_POTION_NIGHT,
    ITEM_DARK_HEART, /* PLAY-10 (boss.h): the underworld brute's rare drop */
    ITEM_SNOWBALL,   /* WORLD-3 (snow.h): thrown with L; stacks to 16 */
    ITEM_SADDLE,     /* WORLD-5 (wild.h): L on a horse puts it on; alone in a slot */
    ITEM_RAW_RABBIT, /* WORLD-5: a rabbit's meat; food, and a furnace cooks it */
    ITEM_COOKED_RABBIT,
    ITEM_EMBER_SEEDS, /* DIM-17 (dim_crop.h): now and then from the underworld's ash; planted on farmland */
    ITEM_EMBER_WHEAT, /* DIM-17: ripe ember wheat's crop; food */
    ITEM_END
};

/* Overnight 11-30 (ids): a block never shares an id with an item, the
 * items saved from 128 all still exist, and every id fits the 16 bits a
 * save keeps of it, with ITEM_ID_BAD left over. */
_Static_assert(BLOCK_COUNT <= ITEM_FIRST, "a block id collides with an item's: move ITEM_FIRST up");
_Static_assert(ITEM_END_V9 - ITEM_FIRST_V9 == ITEM_END_1130 - ITEM_FIRST, "an item saved before overnight 11-30 is gone");
_Static_assert(ITEM_END < ITEM_ID_BAD, "slot ids are saved in 16 bits");

#define ITEM_MELON_SLICE_FOOD 2 /* a melon slice (mel-) */
#define ITEM_APPLE_FOOD 4    /* food points (survival.h) eating an apple gives */
#define ITEM_RAW_PORK_FOOD 3 /* and raw pork (row 6-01d) */
#define ITEM_COOKED_PORK_FOOD 8 /* and cooked pork (row 6-01e) */
#define ITEM_RAW_BEEF_FOOD 3    /* raw beef (row 6-01f) */
#define ITEM_COOKED_BEEF_FOOD 8 /* cooked beef */
#define ITEM_RAW_MUTTON_FOOD 2    /* raw mutton (row 6-01g) */
#define ITEM_COOKED_MUTTON_FOOD 6 /* cooked mutton */
#define ITEM_RAW_CHICKEN_FOOD 2    /* raw chicken (row 6-01h) */
#define ITEM_COOKED_CHICKEN_FOOD 6 /* cooked chicken */
#define ITEM_BREAD_FOOD 5          /* bread (row 6-03) */
#define ITEM_RAW_FISH_FOOD 2       /* raw fish (sto-) */
#define ITEM_COOKED_FISH_FOOD 5    /* cooked fish */
#define ITEM_APPLE_CHANCE 10 /* one oak or dark oak leaf block in this many drops one */
#define ITEM_FLINT_CHANCE 10 /* PLAY-2: one gravel block in this many breaks to flint, not gravel */

/* Is id an item (ITEM_FIRST up to ITEM_END)? */
bool item_is(int id);

/* May a hotbar or bag slot hold id, as world.dat keeps it: a block id
 * (air for an empty slot) or an item. */
bool item_slot_ok(int id);

/* A slot's id byte from a file saved before overnight 11-30 (ids), when
 * the items were first up to end (ITEM_FIRST_V7 and ITEM_END_V7 for
 * world.dat version 7 and older, ITEM_FIRST_V9 and ITEM_END_V9 after),
 * as numbered now: a byte under first is the block it was, one from first
 * up to end the item it was; anything past them was never a slot's and
 * reads as ITEM_ID_BAD. */
int item_slot_from_byte(int byte, int first, int end);

/* The food points eating id gives (ITEM_APPLE_FOOD for an apple,
 * ITEM_RAW_PORK_FOOD for raw pork, ITEM_COOKED_PORK_FOOD cooked, and the
 * same for beef, mutton and chicken; ITEM_BREAD_FOOD for bread); 0 for
 * anything that is not food, blocks included. */
int item_food(int id);

/* The atlas tile (blocktex.h) of id's icon in a slot: TILE_APPLE for an
 * apple, TILE_STICK for a stick, TILE_WOOD_PICKAXE on for the tools in
 * their order, TILE_CHARCOAL for charcoal, TILE_RAW_PORK for raw pork,
 * TILE_COOKED_PORK cooked, TILE_RAW_BEEF and TILE_COOKED_BEEF,
 * TILE_RAW_MUTTON and TILE_COOKED_MUTTON, TILE_RAW_CHICKEN and
 * TILE_COOKED_CHICKEN; row 6-03's TILE_SEEDS, TILE_WHEAT, TILE_BREAD,
 * TILE_WOOD_HOE and TILE_STONE_HOE; row 6-06's TILE_BOAT and
 * TILE_MINECART; -1
 * for anything that is not an
 * item. */
int item_tile(int id);

/* The most a slot holding id may count (row 5-08): a tool's uses
 * (tool_uses(), its count being the uses it has left), BUCKET_STACK for
 * an empty bucket and 1 for a full one (bkt- group, bucket.h), STACK_MAX
 * for anything else. */
int item_count_max(int id);

/* Does breaking block (x, y, z) of the world with this seed drop an apple?
 * Only oak and dark oak leaves do, one in ITEM_APPLE_CHANCE of them, as a
 * hash of the seed and the place picks: the same every time. */
bool item_apple_drops(uint32_t seed, int x, int y, int z, int block);

/* PLAY-2: does breaking gravel at (x, y, z) of the world with this seed drop flint instead of
 * the gravel? One in ITEM_FLINT_CHANCE, as a hash (the same every time); false for any other block. */
bool item_flint_drops(uint32_t seed, int x, int y, int z, int block);

/* What breaking block in a survival world drops (row 5-05), as in
 * Minecraft by hand: grass (and snowy grass) dirt, stone cobblestone;
 * leaves, short grass, ferns, dead bushes and ice nothing (BLOCK_AIR);
 * row 6-03's farmland dirt, unripe wheat its seed, ripe wheat wheat;
 * air and water nothing; anything else itself. (Apples from leaves come
 * by item_apple_drops(), seeds from short grass and ripe wheat by
 * farm_seeds().) */
int item_drop_of(int block);

/* Give n of id (row 5-05): onto stacks of id that are not full, the
 * hotbar's in slot order then the bag's, then into empty slots the same
 * way, STACK_MAX at most in each. Returns how many went in (n when there
 * was room for all); the rest is left to the caller.
 * A tool (row 5-08) never stacks: n is its uses left, and it goes whole
 * into the first empty slot, the hotbar's then the bag's, with
 * tool_uses() at most, and it returns n; 0 if there is no empty slot. */
int item_give_n(Hotbar *hb, Bag *bag, int id, int n);

/* Empty every hotbar and bag slot, and shut the bag, letting go of any
 * held slot: what dying does under the NORMAL death rule (gamemode.h),
 * once use_spill() has dropped them (row 5-05). */
void item_lose_all(Hotbar *hb, Bag *bag);

#endif
