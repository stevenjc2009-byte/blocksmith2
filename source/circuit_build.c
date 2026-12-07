#include "circuit.h"

#include "block.h"
#include "dropped.h"
#include "hopper.h"
#include "shape_world.h"

/* BUILD-6: droppers and note blocks in the circuits (circuit.h, hopper.h). */

void circuit_build_turn(Circuits *c, World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), s = world_shape_state(w, x, y, z), bit = b == BLOCK_DROPPER ? BLD_ON : NOTE_ON;
    bool on = circuit_powered(w, x, y, z);
    CircFired *f;

    if (on == ((s & bit) != 0))
        return;
    world_set_shape(w, x, y, z, b, on ? s | bit : s & ~bit);
    if (!on || c->fired_n >= CIRC_FIRED_MAX)
        return; /* fires only as power comes */
    f = &c->fired[c->fired_n];
    f->block = b;
    f->at[0] = x;
    f->at[1] = y;
    f->at[2] = z;
    f->id = s & NOTE_PITCH;
    f->n = 0;
    if (b == BLOCK_NOTE_BLOCK || dropper_fire(w, x, y, z, &f->id, &f->n, f->at) == 2)
        c->fired_n++;
}

int circuit_fired_drops(const Circuits *c, Dropped *d)
{
    int i, made = 0;

    for (i = 0; i < c->fired_n; i++)
        if (c->fired[i].block == BLOCK_DROPPER) {
            const CircFired *f = &c->fired[i];

            dropped_pop(d, (float)f->at[0] + 0.5f, (float)f->at[1], (float)f->at[2] + 0.5f, f->id, f->n);
            made++;
        }
    return made;
}
