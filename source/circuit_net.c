#include "circuit.h"

#include <string.h>

#include "circ.h"

/* circ-: working out a run of dust's power (circuit_net(), circuit.h). */

#define NET_HASH 512 /* the dust found, by cell; twice CIRC_NET_MAX */
#define NMASK (NET_HASH - 1)

_Static_assert(NET_HASH >= 2 * CIRC_NET_MAX, "table room for every cell");

static unsigned home(int x, int y, int z)
{
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u;

    h ^= h >> 15;
    return h & NMASK;
}

/* The table slot of cell p, or the empty slot it would take (*found). */
static unsigned slot_of(const uint16_t *seen, int32_t pos[][3], const int p[3], bool *found)
{
    unsigned s = home(p[0], p[1], p[2]);

    *found = false;
    while (seen[s]) {
        const int32_t *q = pos[seen[s] - 1];

        if (q[0] == p[0] && q[1] == p[1] && q[2] == p[2]) {
            *found = true;
            break;
        }
        s = (s + 1) & NMASK;
    }
    return s;
}

int circuit_net(const World *w, int x, int y, int z, int32_t pos[][3], uint8_t *power)
{
    static uint16_t seen[NET_HASH];
    int n = 1, i, k, m, level, nb[4][3], start[3];
    bool found;

    memset(seen, 0, sizeof seen);
    start[0] = x;
    start[1] = y;
    start[2] = z;
    pos[0][0] = x;
    pos[0][1] = y;
    pos[0][2] = z;
    seen[slot_of(seen, pos, start, &found)] = 1;
    for (i = 0; i < n; i++) { /* find the dust, breadth first */
        m = circuit_dust_next(w, pos[i][0], pos[i][1], pos[i][2], nb);
        for (k = 0; k < m && n < CIRC_NET_MAX; k++) {
            unsigned s = slot_of(seen, pos, nb[k], &found);

            if (found)
                continue;
            pos[n][0] = nb[k][0];
            pos[n][1] = nb[k][1];
            pos[n][2] = nb[k][2];
            seen[s] = (uint16_t)(++n);
        }
    }
    for (i = 0; i < n; i++)
        power[i] = (uint8_t)circuit_dust_seed(w, pos[i][0], pos[i][1], pos[i][2]);
    /* Spread, from the top level down: each cell at a level gives its dust
     * one less, so every cell ends with its best. */
    for (level = CIRC_POWER_MAX; level > 1; level--)
        for (i = 0; i < n; i++) {
            if (power[i] != level)
                continue;
            m = circuit_dust_next(w, pos[i][0], pos[i][1], pos[i][2], nb);
            for (k = 0; k < m; k++) {
                unsigned s = slot_of(seen, pos, nb[k], &found);

                if (found && power[seen[s] - 1] < level - 1)
                    power[seen[s] - 1] = (uint8_t)(level - 1);
            }
        }
    return n;
}
