#ifndef BLOCKTEX_H
#define BLOCKTEX_H

#include <stdbool.h>
#include <stdint.h>

/* The block textures, the sun and moon (row 3-02), the clouds' white
 * (row 3-04), sand and water (row 4-01), the biome blocks (row 4-02) and
 * planks, logs and cobblestone (row 4-05),
 * drawn in code (kickoff F-4): one picture 256 texels across (a power of
 * two, for the GPU) and, since row 9-02, 512 down: two pages of 16 x 16
 * tiles of 16 x 16 texels, the second page under the first (row 5-09 had
 * grown the first from 128 x 128). Tile i sits in column i % 16 and row
 * i / 16, counting rows from the top, so tiles 0 .. 255 are exactly where
 * a 256 x 256 picture (a texture pack made before row 9-02) has them.
 *
 * Memory: 256 x 512 texels x 4 bytes = 524288 bytes (it was 262144), in
 * the GPU's linear memory, and again as the flat copy main.c keeps for
 * the hotbar and the bottom screen.
 *
 * HOW TO ADD A TILE: take the next free number from the spare range below
 * (TILE_SPARE_FIRST .. TILE_SPARE_END - 1, page 2), name it in this enum
 * as TILE_X = TILE_SPARE_FIRST + n (or after the last spare you added),
 * and draw it in tile_texel() (blocktex.c) or a blocktex_*.c of its own.
 * Nothing else (UV maths, GPU upload, packs) needs touching. */
#define BLOCKTEX_SIZE 256 /* texels across (row 5-09); the picture's width */
#define BLOCKTEX_HEIGHT 512    /* texels down (row 9-02: two pages) */
#define BLOCKTEX_TILE 16
#define BLOCKTEX_PER_ROW (BLOCKTEX_SIZE / BLOCKTEX_TILE)
#define BLOCKTEX_ROWS (BLOCKTEX_HEIGHT / BLOCKTEX_TILE)
#define BLOCKTEX_TILES (BLOCKTEX_PER_ROW * BLOCKTEX_ROWS) /* 512 */
#define BLOCKTEX_TEXELS (BLOCKTEX_SIZE * BLOCKTEX_HEIGHT)      /* 131072 */
#define BLOCKTEX_OLD_TILES (BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW) /* page 1: 256 */

/* Texture coordinates are pulled this far inside each tile so a block
 * never shows a sliver of the tile next to it: a quarter of a texel,
 * across (U) and down (V, whose texels are half the size since row 9-02). */
#define BLOCKTEX_INSET (1.0f / 1024.0f)
#define BLOCKTEX_INSET_V (1.0f / 2048.0f)

/* Row 9-02: the spare tiles, page 2. Nothing uses them yet. Each is drawn
 * as a plain slate-blue square with a pale diagonal and a pale border (so
 * it is never taken for the magenta check of a tile that was forgotten):
 * a tile added later replaces its square. */
#define TILE_SPARE_FIRST BLOCKTEX_OLD_TILES
#define TILE_SPARE_END BLOCKTEX_TILES

/* cocoa-: the small and medium cocoa pod, drawn in code (blocktex_cocoa.c)
 * in two spare tiles; the ripe pod is TILE_COCOA. */
#define TILE_COCOA_SMALL (TILE_SPARE_FIRST + 40)
#define TILE_COCOA_MID (TILE_SPARE_FIRST + 41)

enum {
    TILE_GRASS_TOP,
    TILE_GRASS_SIDE,
    TILE_DIRT,
    TILE_STONE,
    TILE_SUN, /* the sun and moon in the sky (sky.h) */
    TILE_MOON,
    TILE_TORCH, /* row 3-03: the torch's stick and flame in columns 7 and 8, rows 6 to
                   15 (TORCH_* in mesh.h); the rest is the hotbar's empty-slot grey */
    TILE_CLOUD, /* row 3-04: plain white, for the clouds (cloud.h) */
    TILE_SAND,  /* row 4-01: pale sand with darker grains */
    TILE_WATER, /* row 4-01: blue with soft ripples, every texel BLOCKTEX_WATER_ALPHA;
                   overnight 11-30: they shimmer (water_anim.h) */
    TILE_SNOW,               /* row 4-02: white with pale blue shadows */
    TILE_SNOWY_GRASS_SIDE,   /* dirt under a ragged fringe of snow */
    TILE_ICE,                /* pale blue with lighter streaks */
    TILE_SANDSTONE_TOP,      /* smooth pale sand */
    TILE_SANDSTONE_SIDE,     /* the same in layers */
    TILE_RED_SAND,
    TILE_TERRACOTTA,         /* plain orange-brown */
    TILE_TERRACOTTA_WHITE,
    TILE_TERRACOTTA_YELLOW,
    TILE_TERRACOTTA_RED,
    TILE_TERRACOTTA_BROWN,
    TILE_GRAVEL,
    TILE_PLANKS,      /* row 4-05: oak boards */
    TILE_LOG_SIDE,    /* row 4-05: oak bark */
    TILE_LOG_TOP,     /* row 4-05: oak rings */
    TILE_COBBLE,      /* row 4-05: grey rounded stones */
    TILE_MOSSY_COBBLE, /* row 4-05: the same with green moss */
    /* Row 4-03 (trees and plants). Each log: side then top, in the order of the
     * BLOCK_*_LOG ids (birch, spruce, dark oak, jungle, acacia). */
    TILE_BIRCH_LOG_SIDE,
    TILE_BIRCH_LOG_TOP,
    TILE_SPRUCE_LOG_SIDE,
    TILE_SPRUCE_LOG_TOP,
    TILE_DARK_OAK_LOG_SIDE,
    TILE_DARK_OAK_LOG_TOP,
    TILE_JUNGLE_LOG_SIDE,
    TILE_JUNGLE_LOG_TOP,
    TILE_ACACIA_LOG_SIDE,
    TILE_ACACIA_LOG_TOP,
    TILE_LEAVES,         /* light grey-green with dark gaps: tinted per biome */
    TILE_LEAVES_CONIFER, /* the same, needle-like */
    TILE_CACTUS_SIDE,
    TILE_CACTUS_TOP,
    /* The plants, in the order of the BLOCK_SHORT_GRASS.. ids. Texels outside the
     * plant have alpha 0 (the solid pass cuts alpha under 0x80). */
    TILE_SHORT_GRASS,
    TILE_FERN,
    TILE_DANDELION,
    TILE_POPPY,
    TILE_OXEYE_DAISY,
    TILE_BLUE_ORCHID,
    TILE_DEAD_BUSH,
    /* Row 5-04: an item's icon (item.h), never on a block: see-through
     * round it like a plant (alpha 0 or 0xFF). */
    TILE_APPLE,
    /* Row 5-05: the cracks on a block being mined, stage 0 to 3 (mine.h):
     * dark lines, see-through between (alpha 0 or 0xFF, like a plant). */
    TILE_CRACK_0,
    TILE_CRACK_1,
    TILE_CRACK_2,
    TILE_CRACK_3,
    /* Row 5-06 on: items' icons (item.h) drawn in blocktex_items.c,
     * see-through round them like the apple. */
    TILE_STICK,
    /* Row 5-08: the tools, in item.h's order (item_tile()): a handle
     * like the stick's with a dark outline round it all, the head in
     * planks' browns or stone greys. */
    TILE_WOOD_PICKAXE,
    TILE_WOOD_AXE,
    TILE_WOOD_SHOVEL,
    TILE_STONE_PICKAXE,
    TILE_STONE_AXE,
    TILE_STONE_SHOVEL,
    /* Row 5-09: the crafting table (blocktex_boxes.c), planks under it all:
     * its top with a grid scored in it, then the sides with a hammer and
     * with a saw hung on them. */
    TILE_TABLE_TOP,
    TILE_TABLE_SIDE,
    TILE_TABLE_FRONT,
    /* The chest (blocktex_boxes.c): its lid's top, a side with the lid's
     * edge across it, and the front with its latch. */
    TILE_CHEST_TOP,
    TILE_CHEST_SIDE,
    TILE_CHEST_FRONT,
    /* The furnace (blocktex_boxes.c): cobblestone in a smooth stone frame
     * on top, plain stone sides, and the front with its dark mouth. */
    TILE_FURNACE_TOP,
    TILE_FURNACE_SIDE,
    TILE_FURNACE_FRONT,
    /* Charcoal (item.h, blocktex_items.c): a black lump, see-through round
     * it like the stick. */
    TILE_CHARCOAL,
    /* Row 5-10 (blocktex_house.c): glass, a pale frame and three glints,
     * clear (alpha 0) between. */
    TILE_GLASS,
    /* The ladder (blocktex_house.c): two rails and four rungs, clear
     * between like glass. */
    TILE_LADDER,
    /* The door (blocktex_house.c): oak boards in a frame, the lower half
     * with its handle, the upper with two small windows (clear), and the
     * whole door at half size for the hotbar. */
    TILE_DOOR_LOW,
    TILE_DOOR_TOP,
    TILE_DOOR_ICON,
    /* The bed (blocktex_house.c): the foot's top all red blanket, the
     * head's a white pillow at its far end (the tile's top rows) and the
     * blanket's turned-down edge; its sides (rows 7-15 only: the bed is
     * 9/16 high) blanket, sheet and an oak frame; the whole bed from the
     * side for the hotbar. */
    TILE_BED_TOP_FOOT,
    TILE_BED_TOP_HEAD,
    TILE_BED_SIDE,
    TILE_BED_ICON,
    /* Row 6-01's animals (blocktex_animals.c), wholly solid: the pig's pink
     * skin, its face (two eyes), its snout (two nostrils), and a leg with a
     * dark hoof along the tile's bottom rows. */
    TILE_PIG_SKIN,
    TILE_PIG_FACE,
    TILE_PIG_SNOUT,
    TILE_PIG_LEG,
    /* Row 6-01f's cow: brown hide with white patches, its face (a white
     * blaze, eyes, a pale muzzle), a leg with a dark hoof, and a horn. */
    TILE_COW_SKIN,
    TILE_COW_FACE,
    TILE_COW_LEG,
    TILE_COW_HORN,
    /* Row 6-01g's sheep: thick off-white wool, its face (pale tan skin,
     * a fringe of wool, eyes, a pink nose), a leg (wool at the top, tan
     * skin, a dark hoof). */
    TILE_SHEEP_WOOL,
    TILE_SHEEP_FACE,
    TILE_SHEEP_LEG,
    /* Row 6-01h's chicken: white feathers, its face (white, eyes, a red
     * comb on top), its beak (yellow-orange, its legs too) and its red
     * wattle. */
    TILE_CHICKEN_FEATHER,
    TILE_CHICKEN_FACE,
    TILE_CHICKEN_BEAK,
    TILE_CHICKEN_WATTLE,
    /* Row 6-01d's food (blocktex_food.c), an item's icon, see-through
     * round it: raw pork, a pink cut with a pale rind and fat streaks. */
    TILE_RAW_PORK,
    TILE_COOKED_PORK, /* row 6-01e: the same cut, browned */
    TILE_RAW_BEEF,    /* row 6-01f: a dark red steak, marbled */
    TILE_COOKED_BEEF,
    TILE_RAW_MUTTON,  /* row 6-01g: a chop with a bone */
    TILE_COOKED_MUTTON,
    TILE_RAW_CHICKEN, /* row 6-01h: a drumstick */
    TILE_COOKED_CHICKEN,
    /* Row 6-02's monsters (blocktex_monsters.c), wholly solid: the ghoul's
     * grey-green skin, its face (pale yellow eyes, a dark mouth with
     * teeth), its torn dark tunic; the crawler's dark purple shell, its
     * face (a cluster of red eyes), its leg (a lighter joint band). */
    TILE_GHOUL_SKIN,
    TILE_GHOUL_FACE,
    TILE_GHOUL_CLOTH,
    TILE_CRAWLER_SHELL,
    TILE_CRAWLER_FACE,
    TILE_CRAWLER_LEG,
    /* Row 6-03's farming (blocktex_farm.c): farmland's top, ridges and
     * furrows of damp earth; wheat in its four stages, plants cut out round
     * their stalks, short green shoots up to tall gold ears; the icons of
     * seeds, wheat (a bound sheaf) and bread (a loaf), see-through round. */
    TILE_FARMLAND,
    TILE_WHEAT_0,
    TILE_WHEAT_1,
    TILE_WHEAT_2,
    TILE_WHEAT_3,
    TILE_SEEDS,
    TILE_WHEAT,
    TILE_BREAD,
    /* The hoes (blocktex_items.c), drawn like the other tools. */
    TILE_WOOD_HOE,
    TILE_STONE_HOE,
    /* Row 6-06's rails and rides (blocktex_ride.c): a straight rail, two
     * steel bars along the tile over wooden ties, and a corner, the bars
     * curving from the tile's bottom edge round to its right edge, both cut
     * out between the bars and ties; the boat's and the minecart's icons,
     * see-through round; and the minecart's grey metal sides, solid. */
    TILE_RAIL,
    TILE_RAIL_CORNER,
    TILE_BOAT,
    TILE_MINECART,
    TILE_CART_SIDE,
    /* Row 7-10's signs (blocktex_sign.c): the board on a sign's front, oak
     * boards in a darker frame, solid; then the font's letters (font.h) for
     * the words on it, four to a tile in 8 by 8 cells, each FONT_W by
     * FONT_H texels at its cell's top left, white ink (a sign tints it black)
     * clear round it (blocktex_glyph_uv()); the last cell: blocktex_tag.h. */
    TILE_SIGN,
    TILE_GLYPHS,
    TILE_GLYPHS_END = TILE_GLYPHS + 9, /* FONT_GLYPHS cells, four a tile */
    /* Row 7-08's player figure (skin.c): the head, the body, the arms and
     * legs, each face a part of a tile (skin_face()), painted from a look
     * (SkinLook) so row 7-09 can paint another. */
    TILE_SKIN_HEAD,
    TILE_SKIN_BODY,
    TILE_SKIN_LIMBS,
    /* Overnight 11-30: water. Flowing water's tile, pale streaks running
     * down it; it and TILE_WATER move (water_anim.h). */
    TILE_WATER_FLOW,
    /* shp- group: the oak trapdoor's boards (blocktex_shape.c). */
    TILE_TRAPDOOR,
    /* sto- group (blocktex_sto.c): the barrel's side, staves under two
     * dark hoops, and its lid, boards in a dark rim round a bung; the
     * enchanting table's top, a red cloth with an open book on it, and its
     * side, dark stone under the cloth's hem; then items, see-through round
     * them: the fishing rod, string, raw and cooked fish, and the bobber
     * (a red and white float in a dark edge, whose edge's texel
     * BLOCKTEX_BOBBER_LINE_X/Y the fishing line is drawn with). */
    TILE_BARREL_SIDE,
    TILE_BARREL_TOP,
    TILE_ENCHANT_TOP,
    TILE_ENCHANT_SIDE,
    TILE_FISHING_ROD,
    TILE_STRING,
    TILE_RAW_FISH,
    TILE_COOKED_FISH,
    TILE_BOBBER,
    /* cav- group (blocktex_ores.c): the four ores, stone with flecks of
     * their own colour in it, and still lava, orange and yellow with dark
     * crust; all wholly solid. Lava's tile does not move. Then the icons,
     * see-through round them: coal, the iron and gold ingots, the diamond
     * and the iron pickaxe. */
    TILE_COAL_ORE,
    TILE_IRON_ORE,
    TILE_GOLD_ORE,
    TILE_DIAMOND_ORE,
    TILE_LAVA,
    TILE_COAL,
    TILE_IRON_INGOT,
    TILE_GOLD_INGOT,
    TILE_DIAMOND,
    TILE_IRON_PICKAXE,
    /* blk- group (blocktex_blk.c, blk.h): planks in the logs' order;
     * saplings in the leaves' order (cut out round them, like the plants);
     * then the decor blocks, wool in the BLOCK_WOOL_WHITE.. order; the
     * lantern's tile is cut out round its parts (mesh_lantern()). The
     * pumpkins and the melon wear their side tile on top too: 45 tiles,
     * after the cav- group's (158..202), inside the free 138..205 (206/207
     * and 222.. are the sky's; the bkt- group's buckets then take 203..205,
     * the last of them). */
    TILE_BIRCH_PLANKS,
    TILE_SPRUCE_PLANKS,
    TILE_DARK_OAK_PLANKS,
    TILE_JUNGLE_PLANKS,
    TILE_ACACIA_PLANKS,
    TILE_OAK_SAPLING,
    TILE_BIRCH_SAPLING,
    TILE_SPRUCE_SAPLING,
    TILE_DARK_OAK_SAPLING,
    TILE_JUNGLE_SAPLING,
    TILE_ACACIA_SAPLING,
    TILE_BOOKSHELF,
    TILE_WOOL_WHITE,
    TILE_WOOL_BLACK = TILE_WOOL_WHITE + 15,
    TILE_BRICKS,
    TILE_STONE_BRICKS,
    TILE_MOSSY_STONE_BRICKS,
    TILE_CRACKED_STONE_BRICKS,
    TILE_SMOOTH_STONE,
    TILE_CUT_SANDSTONE,
    TILE_CHISELED_SANDSTONE,
    TILE_HAY_SIDE,
    TILE_HAY_TOP,
    TILE_PUMPKIN_SIDE,
    TILE_PUMPKIN_FACE,
    TILE_JACK_FACE,
    TILE_MELON_SIDE,
    TILE_CLAY,
    TILE_PACKED_ICE,
    TILE_OBSIDIAN,
    TILE_LANTERN,
    TILE_EMPTY_BUCKET, /* bkt- group: the buckets' icons (blocktex_bucket.c) */
    TILE_WATER_BUCKET,
    TILE_LAVA_BUCKET,
    TILE_COUNT,
    /* itm- group (blocktex_itm.c): in the free tiles of row 13, columns 0
     * to 13, before the sun's block (blocktex_sky.c); past TILE_COUNT. */
    TILE_ITM_FIRST = 13 * BLOCKTEX_PER_ROW,
    TILE_SUGAR_CANE = TILE_ITM_FIRST,
    TILE_COBWEB,
    TILE_LEATHER,
    TILE_PAPER,
    TILE_BOOK,
    TILE_IRON_NUGGET,
    TILE_WOOD_SWORD, /* swd- group: drawn with the other tools (blocktex_items.c) */
    TILE_STONE_SWORD,
    TILE_ITM_END,
    /* dye- group (blocktex_dye.c): the last free tiles of row 13, before
     * the sun's lower half. One grey dye, tinted per dye (dye_rgb()), the
     * ink sac, the cocoa pod (the pod block's box and the beans' icon),
     * lapis lazuli, lily of the valley and lapis ore, the one solid one. */
    TILE_DYE_FIRST = TILE_ITM_END,
    TILE_DYE = TILE_DYE_FIRST,
    TILE_INK_SAC,
    TILE_COCOA,
    TILE_LAPIS,
    TILE_LILY_OF_THE_VALLEY,
    TILE_LAPIS_ORE,
    TILE_DYE_END,
    /* Row 9-08: the iron, gold and diamond swords, the first three spare
     * tiles (drawn with the other tools, blocktex_items.c). */
    TILE_IRON_SWORD = TILE_SPARE_FIRST,
    TILE_GOLD_SWORD,
    TILE_DIAMOND_SWORD,
    TILE_SWORDS_END
};

/* How solid the water tiles are (0xFF would hide what is behind it). Every
 * other tile is wholly solid, except the plant tiles (TILE_SHORT_GRASS up),
 * the items', glass, the ladder, the door and the bed's side and icon (row
 * 5-10), whose texels are 0xFF or 0
 * (row 4-03). */
#define BLOCKTEX_WATER_ALPHA 0xB0

/* sto-: a texel of the bobber's dark edge (TILE_BOBBER): the line's colour. */
#define BLOCKTEX_BOBBER_LINE_X 8
#define BLOCKTEX_BOBBER_LINE_Y 3

/* Where the torch's stick is in its tile, in texels from the tile's top
 * left (x1 and y1 one past the end): columns 7 and 8, rows 6 to 15, the
 * flame in rows 6 and 7 and the ember in row 8 (BLOCKTEX_TORCH_FLAME_Y1). */
#define BLOCKTEX_TORCH_X0 7
#define BLOCKTEX_TORCH_X1 9
#define BLOCKTEX_TORCH_Y0 6
#define BLOCKTEX_TORCH_Y1 16
#define BLOCKTEX_TORCH_FLAME_Y1 8

/* Draw the whole picture into atlas (BLOCKTEX_TEXELS texels,
 * row by row from the top, 0xRRGGBBAA). Always draws the same picture.
 * Unused tiles below TILE_SPARE_FIRST are a loud magenta and black check, so a
 * wrong tile shows; the spare ones are marked as above. */
void blocktex_build(uint32_t *atlas);

/* Texture coordinates of a tile: uv[0] = left u, uv[1] = bottom v,
 * uv[2] = right u, uv[3] = top v (v = 0 is the bottom of the picture). */
void blocktex_tile_uv(int tile, float uv[4]);

/* The same for part of a tile: texels x0 .. x1 - 1 across and y0 .. y1 - 1
 * down from the tile's top left, pulled in by BLOCKTEX_INSET like a whole
 * tile, so a nearest-texel sample never lands outside the part. */
void blocktex_sub_uv(int tile, int x0, int y0, int x1, int y1, float uv[4]);

/* Row 7-10: the same for the picture of the font's letter glyph
 * (font_glyph_index()) in TILE_GLYPHS on. */
void blocktex_glyph_uv(int glyph, float uv[4]);

/* The sun and the moon's SKY_MOON_DAYS phases as 32 x 32 pictures
 * (overnight 11-30: lighting; blocktex_sky.c), each a 2 x 2 block of tiles
 * past TILE_COUNT that blocktex_build() draws them into. `which` is
 * BLOCKTEX_SKY_SUN, or BLOCKTEX_SKY_MOON + a phase (0 full .. 4 new .. 7). */
#define BLOCKTEX_SKY_PIC 32
#define BLOCKTEX_SKY_SUN 0
#define BLOCKTEX_SKY_MOON 1
#define BLOCKTEX_SKY_PICS 9

/* The top left tile of a picture's block (the sun's for a `which` out of range). */
int blocktex_sky_tile(int which);

/* Texture coordinates of a whole picture, as blocktex_tile_uv(). */
void blocktex_sky_uv(int which, float uv[4]);

/* Texel (x, y) (0 .. BLOCKTEX_SKY_PIC - 1 from the top left) of the sun and
 * of moon phase `phase`, 0xRRGGBBAA; alpha 0 off the disc. */
uint32_t blocktex_sun32_texel(int x, int y);
uint32_t blocktex_moon32_texel(int phase, int x, int y);

/* The texel at (ax, ay) of the whole picture, if it is in one of those
 * blocks: written to *out, and true. */
bool blocktex_sky_texel(int ax, int ay, uint32_t *out);

#endif
