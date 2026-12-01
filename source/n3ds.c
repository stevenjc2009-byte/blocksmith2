#include "n3ds.h"

#include <stddef.h>

/* Whether this is a New 3DS, and its speed as last set (n3ds.h). */

static const N3dsHw *s_hw;
static bool s_new; /* a New 3DS */
static bool s_big; /* with the extended memory */
static bool s_set; /* the speed set since n3ds_use()... */
static bool s_on;  /* ...on or off */

void n3ds_use(const N3dsHw *hw)
{
    s_hw = hw;
    s_new = hw != NULL && hw->is_new != NULL && hw->is_new();
    s_big = s_new && hw->big_memory != NULL && hw->big_memory();
    s_set = false;
    s_on = false;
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
