#include <3ds.h>

#include "n3ds.h"

/* The system's calls behind n3ds.h (row 7-13). 3DS only, so not in the PC
 * tests, which hand n3ds_use() their own. */

static bool is_new(void)
{
    bool n = false;

    return R_SUCCEEDED(APT_CheckNew3DS(&n)) && n;
}

/* 804 MHz and the L2 cache on, or back to 268 MHz (through ptm:sysm, which
 * meta/blocksmith2.rsf allows). */
static void speedup(bool on)
{
    osSetSpeedupEnable(on);
}

/* An old 3DS's linear heap is 32 MB; the extended memory's is over 50 MB. */
#define BIG_LINEAR (48u * 1024u * 1024u)

static bool big_memory(void)
{
    return envGetLinearHeapSize() >= BIG_LINEAR;
}

static const N3dsHw HW = { is_new, speedup, big_memory };

void n3ds_start(void)
{
    n3ds_use(&HW);
}
