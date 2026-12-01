#include "n3ds.h"

#include <stddef.h>

#include "n3ds_budget.h"
#include "stream.h"

/* Whether this is a New 3DS, and its speed as last set (n3ds.h). */

static const N3dsHw *s_hw;
static bool s_new; /* a New 3DS */
static bool s_big; /* with the extended memory */
static bool s_set; /* the speed set since n3ds_use()... */
static bool s_on;  /* ...on or off */
static int s_view_max = STREAM_VIEW_MAX; /* row 9-10 */
static int s_keep;                       /* ...and the ring kept */

void n3ds_use(const N3dsHw *hw)
{
    s_hw = hw;
    s_new = hw != NULL && hw->is_new != NULL && hw->is_new();
    s_big = s_new && hw->big_memory != NULL && hw->big_memory();
    s_set = false;
    s_on = false;
    s_view_max = STREAM_VIEW_MAX;
    s_keep = 0;
    if (s_big && hw->heap_free != NULL && hw->linear_free != NULL) {
        size_t heap = hw->heap_free();

        s_view_max = n3ds_view_fit(heap, hw->linear_free());
        s_keep = n3ds_keep_fit(heap);
    } else if (s_big) {
        s_view_max = STREAM_VIEW_MAX + 1; /* as before row 9-10 */
    }
}

int n3ds_view_max(void)
{
    return s_view_max;
}

int n3ds_keep_ring(void)
{
    return s_keep;
}

bool n3ds_new(void)
{
    return s_new;
}

bool n3ds_big_memory(void)
{
    return s_big;
}

bool n3ds_speed(bool on)
{
    if (!s_new || s_hw->speedup == NULL)
        return false;
    if (s_set && s_on == on)
        return false;
    s_hw->speedup(on);
    s_set = true;
    s_on = on;
    return true;
}
