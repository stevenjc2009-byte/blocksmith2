    /* Included inside block.h's enum after the v0.4.0 blocks
     * (block_more_ids.h): the build picks' blocks (build_blk.h). Saved
     * ids: only ever add at the end, just before BLOCK_BUILD_END. */
    BLOCK_PISTON = BLOCK_MORE_END, /* BUILD-5: pushes up to PISTON_PUSH_MAX blocks when powered (piston.h) */
    BLOCK_STICKY_PISTON,           /* ... and pulls the one in front of it back */
    BLOCK_PISTON_HEAD,             /* the arm out in front of a pushed-out piston: not in the picker */
    BLOCK_STICKY_HEAD,
    BLOCK_BUILD_END, /* one past the last of them */
    BLOCK_BUILD_LAST = BLOCK_BUILD_END - 1,
