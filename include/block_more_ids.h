    /* Included inside block.h's enum, after every older id (kept apart for
     * block.h's length): the v0.4.0 blocks (more_blk.h). Saved ids: only
     * ever add at the end, just before BLOCK_MORE_LAST. */
    BLOCK_POLISHED_STONE, /* smooth stone, polished */
    BLOCK_RED_ROCK,       /* BLK-6: three rocks in patches underground (gen_more.h) */
    BLOCK_PALE_ROCK,
    BLOCK_DARK_ROCK,
    BLOCK_CHISELED_STONE, /* BLK-8: stone bricks with a carved square */
    BLOCK_PILLAR,         /* pale; lies along the axis it was put down on (its cell's state, more_blk.h) */
    BLOCK_MORE_END, /* one past the last of them */
    BLOCK_MORE_LAST = BLOCK_MORE_END - 1,
