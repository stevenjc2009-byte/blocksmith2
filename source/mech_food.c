#include "mech.h"

#include "item.h"

/* MECH-13 and MECH-14: what eating does besides filling the bar. */

int mech_food(const Mech *m, int id, int food)
{
    int i, j, same = 0, mixed = 1;

    for (i = 0; i < MECH_VARIETY; i++) {
        if (m->recent[i] == id)
            same++;
        if (m->recent[i] == 0)
            mixed = 0;
        for (j = 0; j < i; j++)
            if (m->recent[j] == m->recent[i])
                mixed = 0;
    }
    if (same > 0)
        return food > same ? food - same : 1;
    return mixed ? food + 1 : food; /* a mix: the last foods all differ, and so does this */
}

bool mech_raw(int id)
{
    return id == ITEM_RAW_CHICKEN;
}

void mech_ate(Mech *m, int id)
{
    int i;

    for (i = MECH_VARIETY - 1; i > 0; i--)
        m->recent[i] = m->recent[i - 1];
    m->recent[0] = id;
    if (mech_raw(id)) {
        m->rng = m->rng * 1664525u + 1013904223u;
        if ((int)((m->rng >> 16) % 100u) < MECH_RAW_CHANCE)
            m->sick = MECH_SICK_S;
    }
}
