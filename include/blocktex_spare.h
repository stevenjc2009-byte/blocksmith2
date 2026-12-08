#ifndef BLOCKTEX_SPARE_H
#define BLOCKTEX_SPARE_H

/* The groups of tiles in blocktex.h's spare range (page 2, TILE_SPARE_FIRST
 * on), split out of blocktex.h to keep it under 400 lines. Included by
 * blocktex.h after TILE_SPARE_FIRST; include blocktex.h, not this. */

/* cocoa-: the small and medium cocoa pod, drawn in code (blocktex_cocoa.c)
 * in two spare tiles; the ripe pod is TILE_COCOA. */
#define TILE_COCOA_SMALL (TILE_SPARE_FIRST + 40)
#define TILE_COCOA_MID (TILE_SPARE_FIRST + 41)

enum {
    /* Row 9-08: the iron, gold and diamond swords, the first three spare
     * tiles (drawn with the other tools, blocktex_items.c). */
    TILE_IRON_SWORD = TILE_SPARE_FIRST,
    TILE_GOLD_SWORD,
    TILE_DIAMOND_SWORD,
    TILE_SWORDS_END
};

/* pets- group (blocktex_pet.c): spare tiles of page 2, from TILE_SPARE_FIRST + 80:
 * the bone, the wolf's fur and face, the cat's fur and face, the grey collar
 * (tinted per dye) and the taming's bits (top half red hearts, bottom half grey
 * smoke). */
#define TILE_PET_FIRST (TILE_SPARE_FIRST + 80)
enum {
    TILE_BONE = TILE_PET_FIRST,
    TILE_WOLF_FUR,
    TILE_WOLF_FACE,
    TILE_CAT_FUR,
    TILE_CAT_FACE,
    TILE_COLLAR,
    TILE_PET_FX,
    TILE_PET_END
};

/* circ- group (blocktex_circ.c): spare tiles of page 2, from
 * TILE_SPARE_FIRST + 120: red ore, red dust, a red torch's side, a lever's
 * side, a lamp off and lit, a repeater's top and its sides. */
#define TILE_CIRC_FIRST (TILE_SPARE_FIRST + 120)
enum {
    TILE_RED_ORE = TILE_CIRC_FIRST,
    TILE_RED_DUST,
    TILE_RED_TORCH,
    TILE_LEVER,
    TILE_LAMP,
    TILE_LAMP_LIT,
    TILE_REPEATER,
    TILE_REPEATER_SIDE,
    TILE_CIRC_END
};
/* und- group (row 9-21): the underworld's blocks, drawn in code
 * (blocktex_under.c), spare tiles of page 2 from TILE_SPARE_FIRST + 160. */
#define TILE_RIFT (TILE_SPARE_FIRST + 160)
#define TILE_CINDERROCK (TILE_SPARE_FIRST + 161)
#define TILE_ASHSAND (TILE_SPARE_FIRST + 162)
#define TILE_EMBERGLOW (TILE_SPARE_FIRST + 163)
/* vil- group (blocktex_vill.c): spare tiles of page 2, from TILE_SPARE_FIRST + 200:
 * the emerald (cut out), a villager's skin, face and hair, and the pale cloth of
 * its outfit (tinted per job where it is drawn, creature_mesh_vill.c). */
#define TILE_VILL_FIRST (TILE_SPARE_FIRST + 200)
enum {
    TILE_EMERALD = TILE_VILL_FIRST,
    TILE_VILL_SKIN,
    TILE_VILL_FACE,
    TILE_VILL_HAIR,
    TILE_VILL_CLOTH,
    TILE_EMERALD_ORE, /* the ore block: stone with green clumps */
    TILE_VILL_END
};
/* mel- group (blocktex_melon.c): spare tiles of page 2, from TILE_SPARE_FIRST + 170:
 * the four stages of a pumpkin or melon stem (cut out), the pumpkin seeds, the
 * melon seeds, the melon slice and (bugs-8) the tops of a pumpkin and a melon. */
#define TILE_MELON_FIRST (TILE_SPARE_FIRST + 170)
enum {
    TILE_STEM_0 = TILE_MELON_FIRST,
    TILE_STEM_1,
    TILE_STEM_2,
    TILE_STEM_3,
    TILE_PUMPKIN_SEEDS,
    TILE_MELON_SEEDS,
    TILE_MELON_SLICE,
    TILE_PUMPKIN_TOP,
    TILE_MELON_TOP,
    TILE_MELON_END
};
/* rem- group (remote_skins.c): the looks of the other players on a server,
 * three skin tiles each (head, body, limbs: skin.h) for TILE_REMOTE_SKINS
 * players, spare tiles of page 2 from TILE_SPARE_FIRST + 210. They are
 * painted when a player comes (remote_skins_sync()), not by blocktex. */
#define TILE_REMOTE_SKINS 8
#define TILE_REMOTE_SKIN_FIRST (TILE_SPARE_FIRST + 210)

/* The v0.4.0 blocks' tiles (blocktex_more.c, more_blk.h), spare tiles from
 * TILE_SPARE_FIRST + 42. */
#define TILE_MORE_FIRST (TILE_SPARE_FIRST + 42)
enum {
    TILE_POLISHED_STONE = TILE_MORE_FIRST,
    TILE_RED_ROCK,
    TILE_PALE_ROCK,
    TILE_DARK_ROCK,
    TILE_CHISELED_STONE, /* BLK-8 */
    TILE_PILLAR_SIDE,
    TILE_PILLAR_END,
    TILE_IRON_BLOCK, /* BLK-16 */
    TILE_GOLD_BLOCK,
    TILE_DIAMOND_BLOCK,
    TILE_LAPIS_BLOCK,
    TILE_EMERALD_BLOCK,
    TILE_COAL_BLOCK, /* BLK-17 (blocktex_more2.c from here) */
    TILE_CANE_BUNDLE_SIDE,
    TILE_CANE_BUNDLE_TOP,
    TILE_FRAMED_GLASS, /* BLK-13 */
    TILE_BONE_BLOCK_SIDE, /* BLK-10 */
    TILE_BONE_BLOCK_TOP,
    TILE_PODZOL_TOP, /* BLK-25 */
    TILE_PODZOL_SIDE,
    TILE_COARSE_DIRT,
    TILE_MUD,
    TILE_MOSS_BLOCK, /* BLK-14 */
    TILE_GLOW_CRYSTAL, /* BLK-24 */
    TILE_TULIP, /* BLK-18: cut-out plant tiles from here (blocktex_more3.c) */
    TILE_ALLIUM,
    TILE_CORNFLOWER,
    TILE_SUNFLOWER,
    TILE_TALL_GRASS, /* BLK-19: grey-green, tinted with the biome as the short grass is */
    TILE_LARGE_FERN,
    TILE_LILY_PAD, /* BLK-21 */
    TILE_VINE, /* BLK-20 */
    TILE_MORE_END
};

/* PLAY-1: the twelve armor pieces' pictures (blocktex_armor.c), spare tiles from TILE_SPARE_FIRST + 3:
 * helmet, chestplate, leggings, boots of leather, then iron, then diamond (armor.h). */
#define TILE_ARMOR_FIRST (TILE_SPARE_FIRST + 3) /* + 56 drew over the v0.4.0 blocks' (TILE_MORE_*) */
#define TILE_ARMOR_END (TILE_ARMOR_FIRST + 12)

/* PLAY-2: the bow, arrow, feather and flint item pictures, then the arrow in flight (blocktex_bow.c): spare
 * tiles from TILE_SPARE_FIRST + 15, straight after the armor's. */
#define TILE_BOW_FIRST (TILE_SPARE_FIRST + 15)
#define TILE_ARROW_FLIGHT (TILE_BOW_FIRST + 4)
#define TILE_BOW_END (TILE_BOW_FIRST + 5)

/* LIGHT-12: the blob shadow under the player and animals (blob_shadow.h),
 * drawn in code (blocktex_spare.c): a black disc, two alphas, both over the
 * alpha test's 0x80 so the whole of it is drawn. */
#define TILE_BLOB_SHADOW (TILE_SPARE_FIRST + 250)
#define BLOB_SHADOW_ALPHA_IN 0x98
#define BLOB_SHADOW_ALPHA_OUT 0x80

#include "item_more_tiles.h" /* the v0.4.0 item picks' icons, spare tiles from +88 */
#include "fire_tiles.h" /* PLAY-3: flint and steel and the flames, spare tiles from +20 */
#include "crop_tiles.h" /* PLAY-7: the carrots, potatoes and bone meal, spare tiles from +23 */
#include "kit_tiles.h" /* ITM-1: the shears, straight after */
#include "build_tiles.h" /* BUILD-5 and on: pistons and the rest, spare tiles from +128 */
#include "brew_tiles.h" /* PLAY-8: the brewing stand and the potions, spare tiles from +234 */
#include "world1_tiles.h" /* WORLD-1 .. 5: their icons, spare tiles from +180 */
#include "dim_tiles.h" /* DIM-17: the dimension crops' icons, spare tiles from +186 */
#endif
