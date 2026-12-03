    /* Included inside block.h's enum, after every older id (kept apart for
     * block.h's length): the v0.4.0 blocks (more_blk.h). Saved ids: only
     * ever add at the end, just before BLOCK_MORE_LAST. */
    BLOCK_POLISHED_STONE, /* smooth stone, polished */
    BLOCK_RED_ROCK,       /* BLK-6: three rocks in patches underground (gen_more.h) */
    BLOCK_PALE_ROCK,
    BLOCK_DARK_ROCK,
    BLOCK_MORE_END, /* one past the last of them */
    BLOCK_MORE_LAST = BLOCK_MORE_END - 1,
