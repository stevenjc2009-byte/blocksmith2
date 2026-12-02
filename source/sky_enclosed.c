#include "sky_enclosed.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "block.h"
#include "chunk.h"

/* Spreading through the blocks round the eye (sky_enclosed.h). */

#define SIDE (2 * SKY_ENCLOSED_REACH + 1)

static uint8_t s_seen[(SIDE * SIDE * SIDE + 7) / 8];
static int16_t s_queue[SKY_ENCLOSED_CELLS][3]; /* offsets from the eye's block */

/* Kept answer. */
static bool s_have, s_answer;
static const World *s_world;
static int s_x, s_y, s_z;
static unsigned s_edits;
static int s_age;

void sky_enclosed_reset(void)
{
    s_have = false;
}

static bool seen_get(int dx, int dy, int dz)
{
    int i = ((dy + SKY_ENCLOSED_REACH) * SIDE + dz + SKY_ENCLOSED_REACH) * SIDE + dx + SKY_ENCLOSED_REACH;

    return s_seen[i >> 3] >> (i & 7) & 1;
}

static void seen_set(int dx, int dy, int dz)
{
    int i = ((dy + SKY_ENCLOSED_REACH) * SIDE + dz + SKY_ENCLOSED_REACH) * SIDE + dx + SKY_ENCLOSED_REACH;

    s_seen[i >> 3] |= (uint8_t)(1u << (i & 7));
}

/* Block (x, y, z) if it is in a loaded chunk inside the world, else -1. */
static int block_at(const World *w, int x, int y, int z)
{
    const Chunk *c;

    if (y < 0 || y >= WORLD_HEIGHT)
        return -1;
    c = world_chunk(w, block_to_chunk(x), block_to_chunk(z));
    return c == NULL ? -1 : chunk_get(c, block_to_local(x), y, block_to_local(z));
}

static bool work_out(const World *w, int ex, int ey, int ez)
{
    static const int k_step[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    int head = 0, tail = 0, b, k;

    b = block_at(w, ex, ey, ez);
    if (b < 0 || block_opaque(b))
        return false;
    for (k = ey + 1;; k++) { /* open ground: the column above has no roof */
        b = block_at(w, ex, k, ez);
        if (b < 0)
            return false; /* the top of the world, or not loaded */
        if (block_opaque(b))
            break;
    }
    memset(s_seen, 0, sizeof s_seen);
    seen_set(0, 0, 0);
    s_queue[tail][0] = s_queue[tail][1] = s_queue[tail][2] = 0;
    tail++;
    while (head < tail) {
        const int16_t *p = s_queue[head++];

        for (k = 0; k < 6; k++) {
            int dx = p[0] + k_step[k][0], dy = p[1] + k_step[k][1], dz = p[2] + k_step[k][2];

            b = block_at(w, ex + dx, ey + dy, ez + dz);
            if (b < 0)
                return false; /* the top or bottom of the world, or not loaded */
            if (block_opaque(b))
                continue;
            if (dx < -SKY_ENCLOSED_REACH || dx > SKY_ENCLOSED_REACH || dy < -SKY_ENCLOSED_REACH ||
                dy > SKY_ENCLOSED_REACH || dz < -SKY_ENCLOSED_REACH || dz > SKY_ENCLOSED_REACH)
                return false; /* the edge of the reach */
            if (seen_get(dx, dy, dz))
                continue;
            if (tail >= SKY_ENCLOSED_CELLS)
                return false; /* too big to be sure */
            seen_set(dx, dy, dz);
            s_queue[tail][0] = (int16_t)dx;
            s_queue[tail][1] = (int16_t)dy;
            s_queue[tail][2] = (int16_t)dz;
            tail++;
        }
    }
    return true;
}

bool sky_enclosed(const World *w, float x, float y, float z)
{
    int ex = (int)floorf(x), ey = (int)floorf(y), ez = (int)floorf(z);

    if (s_have && s_world == w && s_x == ex && s_y == ey && s_z == ez && s_edits == w->edits &&
        s_age < SKY_ENCLOSED_AGE) {
        s_age++;
        return s_answer;
    }
    s_answer = work_out(w, ex, ey, ez);
    s_have = true;
    s_world = w;
    s_x = ex;
    s_y = ey;
    s_z = ez;
    s_edits = w->edits;
    s_age = 0;
    return s_answer;
}
