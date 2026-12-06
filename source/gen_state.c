#include "gen_state.h"

#include <stddef.h>

/* core- (12-03): a thread's land making state (gen_state.h). */

static GenState s_main;
/* Only this pointer is in each thread's own memory: every thread made (the
 * sound's, the saves') gets a copy of it. */
static _Thread_local GenState *t_own;

GenState *gen_state(void)
{
    return t_own != NULL ? t_own : &s_main;
}

void gen_state_use(GenState *gs)
{
    t_own = gs;
}
