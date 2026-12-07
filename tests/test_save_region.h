#ifndef TEST_SAVE_REGION_H
#define TEST_SAVE_REGION_H

#include "save.h"

/* OPT-14: test_save_region.c's helpers, for test_save_region2.c. A chunk
 * whose blocks say which chunk it is and which version v (0 .. 15); does
 * sw read chunk (cx, cz) as version v; write it as version v. */
void sr_fill(Chunk *c, int cx, int cz, int v);
int sr_reads(SaveWorld *sw, int cx, int cz, int v);
int sr_write(SaveWorld *sw, int cx, int cz, int v);
void test_save_region2(void); /* legacy files folded in, saves rewriting only what changed, backups */

#endif
