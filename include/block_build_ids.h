    /* Included inside block.h's enum after the v0.4.0 blocks
     * (block_more_ids.h): the build picks' blocks (build_blk.h). Saved
     * ids: only ever add at the end, just before BLOCK_BUILD_END. */
    BLOCK_PISTON = BLOCK_MORE_END, /* BUILD-5: pushes up to PISTON_PUSH_MAX blocks when powered (piston.h) */
    BLOCK_STICKY_PISTON,           /* ... and pulls the one in front of it back */
    BLOCK_PISTON_HEAD,             /* the arm out in front of a pushed-out piston: not in the picker */
    BLOCK_STICKY_HEAD,
    BLOCK_HOPPER,     /* BUILD-6: moves things down into what keeps things (hopper.h) */
    BLOCK_DROPPER,    /* gives or throws one thing out of its front when powered */
    BLOCK_NOTE_BLOCK, /* plays its note when powered; tapped, the next note */
    BLOCK_BANNER,     /* BUILD-4: a cloth hung on a block, dyed with any dye (deco.h) */
    BLOCK_ITEM_FRAME, /* a board hung on a block, showing the one thing put in it */
    BLOCK_SNOW_LAYER, /* WORLD-3: 1 to 7 layers of snow, its cell's state (snow.h); the last id there is */
    BLOCK_BUILD_END, /* one past the last of them */
    BLOCK_BUILD_LAST = BLOCK_BUILD_END - 1,
