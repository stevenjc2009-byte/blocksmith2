#include "netsleep.h"

#include <math.h>

#include "bed.h"
#include "sky.h"

float netsleep_daytime(uint32_t wire)
{
    /* the days too (it was masked to the time of day: the moon stood still) */
    return sky_advance((float)wire / 65536.0f, 0.0f);
}

bool netsleep_step(NetSleep *ns, bool asked, float x, float z, bool dead, float daytime)
{
    if (asked) { /* got up at once below if dead or the day */
        ns->on = true;
        ns->x = x;
        ns->z = z;
    }
    if (ns->on && (dead || !bed_night(daytime) || fabsf(x - ns->x) > NETSLEEP_MOVE ||
                   fabsf(z - ns->z) > NETSLEEP_MOVE))
        ns->on = false;
    return ns->on;
}
