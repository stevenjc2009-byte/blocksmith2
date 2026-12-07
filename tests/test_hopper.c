#include "test.h"

#include "block.h"
#include "blocktex.h"
#include "box.h"
#include "circ.h"
#include "circuit.h"
#include "dropped.h"
#include "furnace.h"
#include "hopper.h"
#include "item.h"
#include "recipe.h"
#include "shape_world.h"
#include "tool.h"
#include "test_build2.h"

/* BUILD-6: hoppers (one thing at a time down a chain, into a furnace,
 * locked by power), droppers (into a chest, or thrown out, once as power
 * comes) and note blocks (tapped up the scale, a note as power comes). */

#define L 10 /* the stone floor's top */

static World s_w;
static Circuits s_c;

static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -8; z < 8; z++)
        for (x = -8; x < 8; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
    circuit_attach(&s_c, &s_w);
}

static Box *box(int x, int y, int z)
{
    return box_at(&s_w.boxes, x, y, z);
}

static int held(int x, int y, int z, int id)
{
    Box *b = box(x, y, z);
    int s, n = 0;

    for (s = 0; b != NULL && s < BOX_SLOTS; s++)
        n += b->block[s] == id ? b->count[s] : 0;
    return n;
}

static void ticks(int n)
{
    while (n-- > 0)
        hopper_tick(&s_w, HOPPER_MS / 4);
}

static void crafted(void)
{
    int I = ITEM_IRON_INGOT, P = BLOCK_PLANKS, C = BLOCK_COBBLESTONE, R = BLOCK_RED_DUST;
    int hop[CRAFT_CELLS] = { I, 0, I, I, BLOCK_CHEST, I, 0, I, 0 };
    int drop[CRAFT_CELLS] = { C, C, C, C, 0, C, C, R, C };
    int note[CRAFT_CELLS] = { P, P, P, P, R, P, P, P, P };
    const Recipe *r;

    r = recipe_match(hop);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_HOPPER, 1);
    r = recipe_match(drop);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_DROPPER, 1);
    r = recipe_match(note);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_NOTE_BLOCK, 1);
}

static void placing(void)
{
    CHECK_EQ_INT(hopper_place_state(FACE_POS_Y), FACE_NEG_Y); /* on top of a block: down */
    CHECK_EQ_INT(hopper_place_state(FACE_NEG_Y), FACE_NEG_Y); /* under one: down too */
    CHECK_EQ_INT(hopper_place_state(FACE_POS_X), FACE_NEG_X); /* against a side: into it */
    CHECK_EQ_INT(hopper_place_state(FACE_NEG_Z), FACE_POS_Z);
    CHECK_EQ_INT(block_holds(BLOCK_HOPPER) && block_holds(BLOCK_DROPPER) && !block_holds(BLOCK_NOTE_BLOCK), 1);
    CHECK_EQ_INT(hopper_holds(BLOCK_CHEST) && hopper_holds(BLOCK_FURNACE) && !hopper_holds(BLOCK_ENCHANT_TABLE), 1);
    CHECK_EQ_INT(block_solid(BLOCK_HOPPER) && block_opaque(BLOCK_DROPPER) && block_opaque(BLOCK_NOTE_BLOCK), 1);
}

/* A chest over a hopper over a hopper over a chest: one thing a
 * HOPPER_MS down each step, none faster. */
static void chain(void)
{
    Box *top;

    floor_world();
    world_set(&s_w, 0, L + 4, 0, BLOCK_CHEST);
    world_set_shape(&s_w, 0, L + 3, 0, BLOCK_HOPPER, FACE_NEG_Y);
    world_set_shape(&s_w, 0, L + 2, 0, BLOCK_HOPPER, FACE_NEG_Y);
    world_set(&s_w, 0, L + 1, 0, BLOCK_CHEST);
    top = box_get(&s_w.boxes, 0, L + 4, 0);
    top->block[0] = BLOCK_COBBLESTONE;
    top->count[0] = 3;
    hopper_tick(&s_w, 0);
    CHECK_EQ_INT(held(0, L + 4, 0, BLOCK_COBBLESTONE), 2); /* one taken at once */
    CHECK_EQ_INT(held(0, L + 3, 0, BLOCK_COBBLESTONE), 1);
    ticks(3);
    CHECK_EQ_INT(held(0, L + 3, 0, BLOCK_COBBLESTONE), 1); /* not before HOPPER_MS */
    ticks(1);
    CHECK_EQ_INT(held(0, L + 2, 0, BLOCK_COBBLESTONE), 1);
    CHECK_EQ_INT(held(0, L + 4, 0, BLOCK_COBBLESTONE), 2); /* it gave: it waits again before it takes */
    ticks(40);
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_COBBLESTONE), 3); /* all the way down, none lost */
    CHECK_EQ_INT(held(0, L + 4, 0, BLOCK_COBBLESTONE) + held(0, L + 3, 0, BLOCK_COBBLESTONE) +
                 held(0, L + 2, 0, BLOCK_COBBLESTONE), 0);
}

/* A side hopper into a furnace's fuel, one from above into what cooks, a
 * hopper under it takes only what came out; power locks a hopper. */
static void furnace(void)
{
    Box *f, *in;

    floor_world();
    world_set(&s_w, 0, L + 2, 0, BLOCK_FURNACE);
    world_set_shape(&s_w, 1, L + 2, 0, BLOCK_HOPPER, FACE_NEG_X);
    world_set_shape(&s_w, 0, L + 3, 0, BLOCK_HOPPER, FACE_NEG_Y);
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_HOPPER, FACE_POS_X);
    in = box_get(&s_w.boxes, 1, L + 2, 0);
    in->block[0] = BLOCK_COBBLESTONE; /* no fuel: stays */
    in->count[0] = 1;
    in->block[1] = ITEM_COAL;
    in->count[1] = 2;
    in = box_get(&s_w.boxes, 0, L + 3, 0);
    in->block[0] = BLOCK_SAND;
    in->count[0] = 1;
    f = box_get(&s_w.boxes, 0, L + 2, 0);
    f->block[FURNACE_OUT] = BLOCK_GLASS;
    f->count[FURNACE_OUT] = 1;
    hopper_tick(&s_w, 0);
    CHECK_EQ_INT(f->block[FURNACE_FUEL] == ITEM_COAL && f->count[FURNACE_FUEL] == 1, 1);
    CHECK_EQ_INT(f->block[FURNACE_IN] == BLOCK_SAND && f->count[FURNACE_IN] == 1, 1);
    CHECK_EQ_INT(held(1, L + 2, 0, BLOCK_COBBLESTONE), 1);
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_GLASS), 1);  /* what it made, out below */
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_SAND), 0);   /* never what cooks */
    world_set_shape(&s_w, 1, L + 2, 1, BLOCK_LEVER, 0); /* beside the side hopper, thrown: powered */
    circuit_use(&s_w, 1, L + 2, 1);
    ticks(20);
    CHECK_EQ_INT(circuit_powered(&s_w, 1, L + 2, 0), 1);
    CHECK_EQ_INT(held(1, L + 2, 0, ITEM_COAL), 1); /* locked */
}

/* A tool goes whole; a full chest takes nothing. */
static void moving(void)
{
    Box a = { 0 }, b = { 0 };
    int s;

    a.block[0] = ITEM_IRON_PICKAXE;
    a.count[0] = 17;
    CHECK_EQ_INT(hopper_move(&a, 0, &b, -1), 1);
    CHECK_EQ_INT(b.block[0] == ITEM_IRON_PICKAXE && b.count[0] == 17 && a.block[0] == BLOCK_AIR, 1);
    for (s = 0; s < BOX_SLOTS; s++) {
        b.block[s] = BLOCK_DIRT;
        b.count[s] = STACK_MAX;
    }
    a.block[0] = BLOCK_DIRT;
    a.count[0] = 1;
    CHECK_EQ_INT(hopper_move(&a, 0, &b, -1), 0);
    b.count[5] = 10;
    CHECK_EQ_INT(hopper_move(&a, 0, &b, -1), 1);
    CHECK_EQ_INT(b.count[5], 11);
}

static int fired(int block)
{
    int i, n = 0;

    for (i = 0; i < s_c.fired_n; i++)
        n += s_c.fired[i].block == block;
    return n;
}

/* Power through a lever: a dropper throws one out per power coming, a
 * second into a chest before it; a note block plays its note once. */
static void dropper(void)
{
    Dropped d;
    Box *b;
    int i, seen = 0, n0;

    floor_world();
    dropped_init(&d);
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_DROPPER, FACE_POS_X);
    b = box_get(&s_w.boxes, 0, L + 1, 0);
    b->block[3] = BLOCK_DIRT;
    b->count[3] = 2;
    world_set_shape(&s_w, 0, L + 1, 1, BLOCK_LEVER, 0);
    for (i = 0; i < 4; i++)
        circuit_update(&s_c, &s_w, CIRC_TICK);
    n0 = dropped_live(&d);
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 6; i++) {
        circuit_update(&s_c, &s_w, CIRC_TICK);
        seen += fired(BLOCK_DROPPER);
        circuit_fired_drops(&s_c, &d);
    }
    CHECK_EQ_INT(seen, 1); /* once, as power came */
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_DIRT), 1);
    CHECK_EQ_INT(dropped_live(&d) - n0, 1);
    circuit_use(&s_w, 0, L + 1, 1); /* off: nothing */
    for (i = 0; i < 6; i++)
        circuit_update(&s_c, &s_w, CIRC_TICK);
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_DIRT), 1);
    world_set(&s_w, 1, L + 1, 0, BLOCK_STONE); /* stone before it: it keeps its thing */
    n0 = dropped_live(&d);
    seen = 0;
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 6; i++) {
        circuit_update(&s_c, &s_w, CIRC_TICK);
        seen += fired(BLOCK_DROPPER);
        circuit_fired_drops(&s_c, &d);
    }
    CHECK_EQ_INT(seen, 0);
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_DIRT), 1);
    CHECK_EQ_INT(dropped_live(&d) - n0, 0);
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 6; i++)
        circuit_update(&s_c, &s_w, CIRC_TICK);
    world_set(&s_w, 1, L + 1, 0, BLOCK_CHEST); /* now a chest before it */
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 6; i++)
        circuit_update(&s_c, &s_w, CIRC_TICK);
    CHECK_EQ_INT(held(1, L + 1, 0, BLOCK_DIRT), 1);
    CHECK_EQ_INT(held(0, L + 1, 0, BLOCK_DIRT), 0);
}

static void note(void)
{
    int i, s, seen = 0, pitch = -1;

    floor_world();
    world_set_shape(&s_w, 0, L + 1, 0, BLOCK_NOTE_BLOCK, 0);
    CHECK_EQ_INT(block_circ_usable(BLOCK_NOTE_BLOCK), 1);
    for (i = 0; i < 26; i++) /* 25 taps: once round the scale and one on */
        circuit_use(&s_w, 0, L + 1, 0);
    s = world_shape_state(&s_w, 0, L + 1, 0);
    CHECK_EQ_INT(s & NOTE_PITCH, 1);
    CHECK_EQ_INT(note_tapped(NOTE_TOP), 0);
    world_set_shape(&s_w, 0, L + 1, 1, BLOCK_LEVER, 0);
    circuit_use(&s_w, 0, L + 1, 1);
    for (i = 0; i < 6; i++) {
        circuit_update(&s_c, &s_w, CIRC_TICK);
        seen += fired(BLOCK_NOTE_BLOCK);
        if (s_c.fired_n > 0)
            pitch = s_c.fired[0].id;
    }
    CHECK_EQ_INT(seen, 1);
    CHECK_EQ_INT(pitch, 1);
    CHECK_EQ_INT(note_rate(12) == 1.0f && note_rate(0) == 0.5f && note_rate(NOTE_TOP) == 2.0f, 1);
    CHECK_EQ_INT(note_heard(0.0f) == 1.0f && note_heard(NOTE_NEAR) == 0.0f && note_heard(NOTE_NEAR / 2) == 0.5f, 1);
}

static void tiles(void)
{
    CHECK_EQ_INT(hopper_tile(BLOCK_DROPPER, FACE_POS_X, FACE_POS_X), TILE_DROPPER_FRONT);
    CHECK_EQ_INT(hopper_tile(BLOCK_DROPPER, FACE_POS_X, FACE_NEG_X), TILE_COBBLE);
    CHECK_EQ_INT(hopper_tile(BLOCK_DROPPER, FACE_POS_Y, FACE_POS_Y), TILE_DROPPER_FRONT);
    CHECK_EQ_INT(block_face_tile(BLOCK_DROPPER, FACE_POS_Y), TILE_DROPPER_FRONT); /* held: its front up, as a piston's */
    CHECK_EQ_INT(block_face_tile(BLOCK_DROPPER, FACE_NEG_Z), TILE_COBBLE);
    CHECK_EQ_INT(block_face_tile(BLOCK_HOPPER, FACE_POS_Y), TILE_HOPPER_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_HOPPER, FACE_POS_X), TILE_HOPPER_SIDE);
    CHECK_EQ_INT(block_face_tile(BLOCK_NOTE_BLOCK, FACE_POS_Y), TILE_NOTE_SIDE);
}

void test_hopper(void)
{
    crafted();
    placing();
    chain();
    furnace();
    moving();
    dropper();
    note();
    tiles();
}
