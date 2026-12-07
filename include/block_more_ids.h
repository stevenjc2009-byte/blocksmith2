    /* Included inside block.h's enum, after every older id (kept apart for
     * block.h's length): the v0.4.0 blocks (more_blk.h). Saved ids: only
     * ever add at the end, just before BLOCK_MORE_LAST. */
    BLOCK_POLISHED_STONE, /* smooth stone, polished */
    BLOCK_RED_ROCK,       /* BLK-6: three rocks in patches underground (gen_more.h) */
    BLOCK_PALE_ROCK,
    BLOCK_DARK_ROCK,
    BLOCK_CHISELED_STONE, /* BLK-8: stone bricks with a carved square */
    BLOCK_PILLAR,         /* pale; lies along the axis it was put down on (its cell's state, more_blk.h) */
    BLOCK_IRON_BLOCK, /* BLK-16: nine of each metal or gem, and back */
    BLOCK_GOLD_BLOCK,
    BLOCK_DIAMOND_BLOCK,
    BLOCK_LAPIS_BLOCK,
    BLOCK_EMERALD_BLOCK,
    BLOCK_COAL_BLOCK, /* BLK-17: nine coal, burns as ten; nine sugar canes dried and tied */
    BLOCK_CANE_BUNDLE,
    BLOCK_FRAMED_GLASS, /* BLK-13: glass in a wooden frame; see-through like glass */
    BLOCK_BONE_BLOCK,   /* BLK-10: nine bones; rings on top */
    BLOCK_PODZOL,       /* BLK-25: pine-needle soil; coarse dirt (crafted); river mud (slows walking) */
    BLOCK_COARSE_DIRT,
    BLOCK_MUD,
    BLOCK_MOSS_BLOCK,   /* BLK-14: grows on damp cave stone; with cobblestone, mossy cobblestone */
    BLOCK_GLOW_CRYSTAL, /* BLK-24: a solid crystal that shines as a torch does; found deep in caves */
    BLOCK_TULIP,        /* BLK-18: four flowers, a dye each (plants: one id range, block_is_plant()) */
    BLOCK_ALLIUM,
    BLOCK_CORNFLOWER,
    BLOCK_SUNFLOWER,
    BLOCK_TALL_GRASS, /* BLK-19: grass-tinted, taller than the short grass; drops seeds */
    BLOCK_LARGE_FERN,
    BLOCK_LILY_PAD, /* BLK-21: a flat leaf on still water, stood on; not a plant (its own flat mesh) */
    BLOCK_VINE, /* BLK-20: hangs on the side of a solid block; climbed like a ladder (vine.h) */
    BLOCK_CARROTS, /* PLAY-7 (crops.h): carrots in three stages, then potatoes; crops on farmland */
    BLOCK_CARROTS_RIPE = BLOCK_CARROTS + 2,
    BLOCK_POTATOES,
    BLOCK_POTATOES_RIPE = BLOCK_POTATOES + 2,
    BLOCK_ANVIL, /* PLAY-9 (anvil.h): mends and joins tools; its screen is anvil_ui.h's */
    /* Keep the brewing stand last: the merge with opt/build2 puts that
     * branch's blocks (245..253) before it, so it becomes 254. */
    BLOCK_BREWING_STAND, /* PLAY-8 (potion.h): brews potions; its screen is brew_ui.h's */
    BLOCK_MORE_END, /* one past the last of them */
    BLOCK_MORE_LAST = BLOCK_MORE_END - 1,
