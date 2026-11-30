#include "bed.h"

#include <math.h>

#include "achieve.h"
#include "block.h"
#include "sky.h"

bool bed_night(float t)
{
    t -= floorf(t); /* the time of day; the whole part counts the moon's days (sky.h) */
    return t >= BED_NIGHT_FROM && t < BED_NIGHT_TO;
}

bool bed_use(Survival *s, float *daytime, int x, int y, int z)
{
    s->bed = true;
    s->bed_x = x;
    s->bed_y = y;
    s->bed_z = z;
    if (!bed_night(*daytime))
        return false;
    /* The next morning (overnight 11-30: the night's moon is passed). */
    *daytime = sky_advance(floorf(*daytime) + 1.0f + BED_MORNING, 0.0f);
    achieve_earn(achieve_live(), ACHIEVE_SLEEP); /* row 7-07 */
    return true;
}

/* Can the player stand with their feet in cell (x, y, z): it and the cell
 * over it free and not water, something solid under it? */
static bool stand_ok(const World *w, int x, int y, int z)
{
    return !player_solid(w, x, y, z) && !player_solid(w, x, y + 1, z) &&
           world_get(w, x, y, z) != BLOCK_WATER && world_get(w, x, y + 1, z) != BLOCK_WATER &&
           player_solid(w, x, y - 1, z);
}

/* The first spot beside the bed half at (x, y, z), or on top of it if
 * top: the feet cell in *at. */
static bool spot_by(const World *w, int x, int y, int z, bool top, int at[3])
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int k;

    for (k = 0; k < (top ? 1 : 4); k++) {
        int cx = top ? x : x + block_face_dx(k_sides[k]);
        int cy = top ? y + 1 : y;
        int cz = top ? z : z + block_face_dz(k_sides[k]);

        if (stand_ok(w, cx, cy, cz)) {
            at[0] = cx;
            at[1] = cy;
            at[2] = cz;
            return true;
        }
    }
    return false;
}

bool bed_spawn(Survival *s, const World *w, Player *p)
{
    int b, f, half[2][3], at[3], h, top;

    if (!s->bed)
        return false;
    b = world_get(w, s->bed_x, s->bed_y, s->bed_z); /* air outside the world */
    if (!block_is_bed(b)) {
        s->bed = false; /* broken since */
        return false;
    }
    f = block_bed_face(b);
    half[0][0] = s->bed_x;
    half[0][1] = s->bed_y;
    half[0][2] = s->bed_z;
    half[1][0] = s->bed_x + block_face_dx(f);
    half[1][1] = s->bed_y;
    half[1][2] = s->bed_z + block_face_dz(f);
    for (top = 0; top < 2; top++)
        for (h = 0; h < 2; h++)
            if (spot_by(w, half[h][0], half[h][1], half[h][2], top != 0, at)) {
                p->x = (float)at[0] + 0.5f;
                p->y = (float)at[1];
                p->z = (float)at[2] + 0.5f;
                p->vy = 0.0f;
                p->on_ground = false;
                return true;
            }
    s->bed = false; /* walled in */
    return false;
}
