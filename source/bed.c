#include "bed.h"

#include <math.h>

#include "achieve.h"
#include "block.h"
#include "body.h"
#include "sky.h"
#include "under.h"

bool bed_night(float t)
{
    t -= floorf(t); /* the time of day; the whole part counts the moon's days (sky.h) */
    return t >= BED_NIGHT_FROM && t < BED_NIGHT_TO;
}

static bool s_shared, s_asked; /* MP-3 */

void bed_shared(bool on)
{
    s_shared = on;
    s_asked = false;
}

bool bed_sleep_asked(void)
{
    bool asked = s_asked;

    s_asked = false;
    return asked;
}

bool bed_use(Survival *s, float *daytime, int x, int y, int z)
{
    s->bed = true;
    s->bed_x = x;
    s->bed_y = y;
    s->bed_z = z;
    if (!bed_night(*daytime))
        return false;
    if (s_shared) { /* MP-3: the server's night, slept by its players together */
        s_asked = true;
        achieve_earn(achieve_live(), ACHIEVE_SLEEP);
        return false;
    }
    /* The next morning (overnight 11-30: the night's moon is passed). */
    *daytime = sky_advance(floorf(*daytime) + 1.0f + BED_MORNING, 0.0f);
    achieve_earn(achieve_live(), ACHIEVE_SLEEP); /* row 7-07 */
    return true;
}

bool bed_use_in(int dim, Survival *s, float *daytime, int x, int y, int z)
{
    return dim == UNDER_OVER && bed_use(s, daytime, x, y, z);
}

/* Can the player stand with their feet in cell (x, y, z): it and the cell
 * over it not water, something under it within the block below, and the
 * body fitting there (fxs-: as the player meets blocks, body.h, so a slab
 * or a stair under it is stood on at its top, not as a whole cell)? The
 * feet's height in *feet. */
static bool stand_ok(const World *w, int x, int y, int z, float *feet)
{
    float cx = (float)x + 0.5f, cz = (float)z + 0.5f;
    float lo[3] = { cx - PLAYER_HALF, (float)(y - 1), cz - PLAYER_HALF };
    float hi[3] = { cx + PLAYER_HALF, (float)y, cz + PLAYER_HALF };

    if (world_get(w, x, y, z) == BLOCK_WATER || world_get(w, x, y + 1, z) == BLOCK_WATER ||
        !body_box_hits(w, lo, hi, 1, -1, feet))
        return false;
    return player_fits(w, cx, *feet, cz);
}

/* The first spot beside the bed half at (x, y, z), or on top of it if
 * top: the feet cell in *at, the feet's height in *feet. */
static bool spot_by(const World *w, int x, int y, int z, bool top, int at[3], float *feet)
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int k;

    for (k = 0; k < (top ? 1 : 4); k++) {
        int cx = top ? x : x + block_face_dx(k_sides[k]);
        int cy = top ? y + 1 : y;
        int cz = top ? z : z + block_face_dz(k_sides[k]);

        if (stand_ok(w, cx, cy, cz, feet)) {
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
    float feet = 0.0f;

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
            if (spot_by(w, half[h][0], half[h][1], half[h][2], top != 0, at, &feet)) {
                p->x = (float)at[0] + 0.5f;
                p->y = feet;
                p->z = (float)at[2] + 0.5f;
                p->vy = 0.0f;
                p->on_ground = false;
                return true;
            }
    s->bed = false; /* walled in */
    return false;
}
