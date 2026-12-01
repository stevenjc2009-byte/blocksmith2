#ifndef N3DS_H
#define N3DS_H

#include <stdbool.h>

/* Row 7-13: the New 3DS's extra speed. A New 3DS can run its CPU at 804
 * MHz with its L2 cache on (osSetSpeedupEnable()) instead of an old 3DS's
 * 268 MHz; the settings' NEW 3DS SPEED row turns that on and off (on out
 * of the box). An old 3DS has no such speed: there the row is greyed and
 * nothing is ever asked of the system.
 *
 * The system's two calls come in through an N3dsHw, so the PC tests can
 * hand in their own and see what would be asked: on the 3DS n3ds_start()
 * (n3ds_hw.c) hands in APT_CheckNew3DS() and osSetSpeedupEnable(). With
 * none handed in it is an old 3DS. Pure C, no 3DS calls. */

typedef struct {
    bool (*is_new)(void);     /* a New 3DS? asked once, by n3ds_use() */
    void (*speedup)(bool on); /* the speed on (804 MHz, L2 cache) or off */
    bool (*big_memory)(void); /* view-: is the linear heap the extended one? NULL: no */
} N3dsHw;

/* Use hw from now on (kept, not copied; NULL: none): asks whether this is
 * a New 3DS, and forgets any speed set before. */
void n3ds_use(const N3dsHw *hw);

/* The 3DS's own calls (n3ds_hw.c; 3DS only): n3ds_use() with them. */
void n3ds_start(void);

/* Is this a New 3DS? */
bool n3ds_new(void);

/* view- (12-01): does this run have the New 3DS's extended memory (the
 * linear heap far bigger than an old 3DS's 32 MB: meta/blocksmith2.rsf
 * asks for it, but a launch that does not give it, as a .3dsx from the
 * Homebrew Launcher may be, has the old size)? Asked once, by n3ds_use().
 * The view distance past STREAM_VIEW_MAX needs it (settings.h). */
bool n3ds_big_memory(void);

/* The speed as NEW 3DS SPEED says (on or off). On a New 3DS the system is
 * told the first time after n3ds_use() and then whenever on changes, never
 * twice the same; on an old 3DS never. True if it was told now. */
bool n3ds_speed(bool on);

#endif
