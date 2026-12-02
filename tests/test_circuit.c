#include "test.h"

#include "block.h"
#include "circ.h"
#include "circuit.h"
#include "door.h"
#include "light.h"
#include "shape_world.h"

/* circ- group (row 9-20): circuits running in a world (circuit.h): the
 * dust's falloff, the red torch, the button, the repeater, the lamp and
 * the door. Saving and the drops: test_circuit_save.c. */

#define L 10 /* the stone floor's top; the parts stand at L + 1 */

static World s_w;
static Circuits s_c;

/* A stone floor under x and z -20 .. 19 and the circuits watching. */
static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -20; z < 20; z++)
        for (x = -20; x < 20; x++)
            world_set(&s_w, x, L, z, BLOCK_STONE);
    circuit_attach(&s_c, &s_w);
}

static void ticks(int n)
{
    while (n-- > 0)
        circuit_update(&s_c, &s_w, CIRC_TICK);
}

static int at(int x, int z)
{
    return world_get(&s_w, x, L + 1, z);
}

static int state(int x, int y, int z)
{
    return world_shape_state(&s_w, x, y, z);
}

static void put(int x, int z, int b, int st)
{
    world_set_shape(&s_w, x, L + 1, z, b, st);
}

/* A lever at x = 0, dust from x = 1 to n, a lamp after it. */
static void wire(int n)
{
    int x;

    floor_world();
    put(0, 0, BLOCK_LEVER, 0);
    for (x = 1; x <= n; x++)
        put(x, 0, BLOCK_RED_DUST, 0);
    put(n + 1, 0, BLOCK_LAMP, 0);
    ticks(3);
}

/* steve's arm: dust carries 15 down to 1, one less a block, and none past
 * it: a lamp after 15 dust lights, after 16 it does not. */
static void dust_falloff(void)
{
    int x;

    wire(20);
    CHECK_EQ_INT(state(1, L + 1, 0), 0); /* the lever off: nothing */
    CHECK_EQ_INT(circuit_use(&s_w, 0, L + 1, 0), 1);
    ticks(4);
    for (x = 1; x <= 15; x++)
        CHECK_EQ_INT(state(x, L + 1, 0), 16 - x);
    for (x = 16; x <= 20; x++)
        CHECK_EQ_INT(state(x, L + 1, 0), 0); /* past its length: unpowered */
    CHECK_EQ_INT(at(21, 0), BLOCK_LAMP);

    wire(15);
    circuit_use(&s_w, 0, L + 1, 0);
    ticks(4);
    CHECK_EQ_INT(state(15, L + 1, 0), 1);
    CHECK_EQ_INT(at(16, 0), BLOCK_LAMP_LIT);
    wire(16);
    circuit_use(&s_w, 0, L + 1, 0);
    ticks(4);
    CHECK_EQ_INT(state(16, L + 1, 0), 0);
    CHECK_EQ_INT(at(17, 0), BLOCK_LAMP);

    /* The lever thrown back: all dark again. */
    wire(15);
    circuit_use(&s_w, 0, L + 1, 0);
    ticks(4);
    circuit_use(&s_w, 0, L + 1, 0);
    ticks(4);
    for (x = 1; x <= 15; x++)
        CHECK_EQ_INT(state(x, L + 1, 0), 0);
    CHECK_EQ_INT(at(16, 0), BLOCK_LAMP);
}

/* Dust going up a step and down again carries on; a dust line passing a
 * lamp's side does not light it. */
static void dust_steps(void)
{
    floor_world();
    put(0, 0, BLOCK_LEVER, CIRC_ON);
    put(1, 0, BLOCK_RED_DUST, 0);
    world_set(&s_w, 2, L + 1, 0, BLOCK_STONE);
    world_set_shape(&s_w, 2, L + 2, 0, BLOCK_RED_DUST, 0); /* up a step */
    put(3, 0, BLOCK_RED_DUST, 0);                           /* down again */
    put(4, 0, BLOCK_RED_DUST, 0);
    put(4, 1, BLOCK_LAMP, 0); /* beside the line, not at its end */
    ticks(4);
    CHECK_EQ_INT(state(2, L + 2, 0), 14);
    CHECK_EQ_INT(state(3, L + 1, 0), 13);
    CHECK_EQ_INT(state(4, L + 1, 0), 12);
    put(5, 0, BLOCK_STONE, 0); /* the line's end against stone */
    ticks(4);
    CHECK_EQ_INT(at(4, 1), BLOCK_LAMP); /* the line runs past it */
}

/* A red torch is lit until the block it stands on is powered; lit, it
 * powers the lamp over it. */
static void torch_inverts(void)
{
    floor_world();
    world_set(&s_w, 0, L + 1, 0, BLOCK_STONE);
    world_set_shape(&s_w, 0, L + 2, 0, BLOCK_RED_TORCH, 0);
    world_set(&s_w, 0, L + 3, 0, BLOCK_LAMP);
    put(1, 0, BLOCK_RED_DUST, 0);
    put(2, 0, BLOCK_LEVER, 0);
    ticks(4);
    CHECK_EQ_INT(state(0, L + 2, 0) & CIRC_ON, 0); /* lit */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 3, 0), BLOCK_LAMP_LIT);
    circuit_use(&s_w, 2, L + 1, 0); /* dust into the torch's block */
    ticks(5);
    CHECK_EQ_INT(state(0, L + 2, 0) & CIRC_ON, CIRC_ON); /* out */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 3, 0), BLOCK_LAMP);
    circuit_use(&s_w, 2, L + 1, 0);
    ticks(5);
    CHECK_EQ_INT(state(0, L + 2, 0) & CIRC_ON, 0); /* lit again */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 3, 0), BLOCK_LAMP_LIT);
}

/* A button: power for CIRC_BUTTON_TICKS, then let go by itself. */
static void button_pulse(void)
{
    int t, lit = 0, first = -1, last = -1;

    floor_world();
    put(0, 0, BLOCK_BUTTON, 0);
    put(1, 0, BLOCK_RED_DUST, 0);
    put(2, 0, BLOCK_LAMP, 0);
    ticks(3);
    CHECK_EQ_INT(circuit_use(&s_w, 0, L + 1, 0), 1);
    CHECK_EQ_INT(state(0, L + 1, 0) & CIRC_ON, CIRC_ON);
    for (t = 0; t < 40; t++) {
        ticks(1);
        if (at(2, 0) == BLOCK_LAMP_LIT) {
            lit++;
            if (first < 0)
                first = t;
            last = t;
        }
    }
    CHECK_EQ_INT(first >= 0 && first <= 3, 1); /* lit at once */
    CHECK_EQ_INT(lit, last - first + 1);     /* one pulse */
    CHECK_EQ_INT(lit >= CIRC_BUTTON_TICKS - 1 && lit <= CIRC_BUTTON_TICKS + 1, 1); /* about a second */
    CHECK_EQ_INT(state(0, L + 1, 0) & CIRC_ON, 0);   /* let go */
    CHECK_EQ_INT(at(2, 0), BLOCK_LAMP);
}

/* A repeater facing +x (turn 0): its front, toward the player, takes the
 * power, its back gives it. */
static void repeater_way(void)
{
    floor_world(); /* lever in front, lamp behind: lights */
    put(2, 0, BLOCK_LEVER, CIRC_ON);
    put(1, 0, BLOCK_REPEATER, 0);
    put(0, 0, BLOCK_RED_DUST, 0);
    put(-1, 0, BLOCK_LAMP, 0);
    ticks(8);
    CHECK_EQ_INT(state(1, L + 1, 0) & CIRC_ON, CIRC_ON);
    CHECK_EQ_INT(state(0, L + 1, 0), CIRC_POWER_MAX); /* full again */
    CHECK_EQ_INT(at(-1, 0), BLOCK_LAMP_LIT);

    floor_world(); /* the other way round: nothing goes back through it */
    put(-1, 0, BLOCK_LEVER, CIRC_ON);
    put(0, 0, BLOCK_RED_DUST, 0);
    put(1, 0, BLOCK_REPEATER, 0);
    put(2, 0, BLOCK_LAMP, 0);
    ticks(8);
    CHECK_EQ_INT(state(0, L + 1, 0), CIRC_POWER_MAX);
    CHECK_EQ_INT(state(1, L + 1, 0) & CIRC_ON, 0);
    CHECK_EQ_INT(at(2, 0), BLOCK_LAMP);

    /* A repeater refreshes: 15 dust, a repeater, 15 more, a lamp. */
    {
        int x;

        floor_world();
        put(-1, 0, BLOCK_LEVER, CIRC_ON);
        for (x = 0; x < 15; x++)
            put(x, 0, BLOCK_RED_DUST, 0);
        put(15, 0, BLOCK_REPEATER, 2); /* turn 2: front -x */
        for (x = 16; x < 31; x++)
            put(x, 0, BLOCK_RED_DUST, 0);
        ticks(12);
        CHECK_EQ_INT(state(14, L + 1, 0), 1);
        CHECK_EQ_INT(state(16, L + 1, 0), CIRC_POWER_MAX);
    }
}

/* The ticks from a lever thrown to the repeater giving, at delay d. */
static int repeater_ticks(int d)
{
    int i, t;

    floor_world();
    put(2, 0, BLOCK_LEVER, 0);
    put(1, 0, BLOCK_REPEATER, 0);
    for (i = 1; i < d; i++)
        CHECK_EQ_INT(circuit_use(&s_w, 1, L + 1, 0), 1);
    CHECK_EQ_INT(circ_delay(state(1, L + 1, 0)), d);
    ticks(3);
    circuit_use(&s_w, 2, L + 1, 0);
    for (t = 1; t <= 10; t++) {
        ticks(1);
        if (state(1, L + 1, 0) & CIRC_ON)
            return t;
    }
    return -1;
}

static void repeater_delay(void)
{
    int d;

    for (d = 1; d <= 4; d++)
        CHECK_EQ_INT(repeater_ticks(d), d + 1); /* woken next tick, then its delay */
    floor_world(); /* four taps: back to 1 */
    put(1, 0, BLOCK_REPEATER, 0);
    for (d = 0; d < 4; d++)
        circuit_use(&s_w, 1, L + 1, 0);
    CHECK_EQ_INT(circ_delay(state(1, L + 1, 0)), 1);
    CHECK_EQ_INT(state(1, L + 1, 0) & SHAPE_TURN, 0); /* still facing the same way */
}

/* A lit lamp lights the cells round it; off, it does not. */
static void lamp_light(void)
{
    int n, found = 0;

    wire(1);
    CHECK_EQ_INT(light_world_level(&s_w, 2, L + 2, 0), 0);
    circuit_use(&s_w, 0, L + 1, 0);
    s_c.changed_n = 0;
    for (n = 0; n < 4; n++) {
        int i, k = circuit_update(&s_c, &s_w, CIRC_TICK);

        for (i = 0; i < k; i++)
            if (s_c.changed[i].x == 2 && s_c.changed[i].y == L + 1 && s_c.changed[i].z == 0)
                found += s_c.changed[i].torch; /* its light changed: the meshes relight */
    }
    CHECK_EQ_INT(found, 1);
    CHECK_EQ_INT(at(2, 0), BLOCK_LAMP_LIT);
    CHECK_EQ_INT(light_world_level(&s_w, 2, L + 2, 0) > 0, 1);
    CHECK_EQ_INT(block_emits_light(BLOCK_LAMP_LIT), 1);
    CHECK_EQ_INT(block_emits_light(BLOCK_LAMP), 0);
}

/* Power opens a wooden door and shuts it as it goes; L still works on it. */
static void door_power(void)
{
    Player p = { 0 };

    p.x = 10.5f;
    p.y = (float)(L + 1);
    p.z = 10.5f;
    floor_world();
    world_set(&s_w, 0, L + 1, 0, BLOCK_DOOR);
    world_set(&s_w, 0, L + 2, 0, block_door_other(BLOCK_DOOR));
    put(1, 0, BLOCK_RED_DUST, 0);
    put(2, 0, BLOCK_LEVER, 0);
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 0);
    circuit_use(&s_w, 2, L + 1, 0);
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 1);
    CHECK_EQ_INT(block_door_open(world_get(&s_w, 0, L + 2, 0)), 1);
    CHECK_EQ_INT(door_toggle(&s_w, &p, 0, L + 2, 0), 1); /* shut by hand, still powered */
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 0);
    CHECK_EQ_INT(state(0, L + 1, 0) & CIRC_DOOR_POWERED, CIRC_DOOR_POWERED);
    circuit_use(&s_w, 2, L + 1, 0); /* power gone, then back: opens */
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 0);
    circuit_use(&s_w, 2, L + 1, 0);
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 1);
    circuit_use(&s_w, 2, L + 1, 0);
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 0);
    CHECK_EQ_INT(block_door_open(world_get(&s_w, 0, L + 2, 0)), 0);
    CHECK_EQ_INT(door_toggle(&s_w, &p, 0, L + 1, 0), 1); /* unpowered: L opens it, and it stays */
    ticks(4);
    CHECK_EQ_INT(block_door_open(at(0, 0)), 1);
}

/* Chunks with no circuit are never searched; the queue holds. */
static void circuit_quiet(void)
{
    floor_world();
    world_set(&s_w, 5, L + 1, 5, BLOCK_STONE);
    CHECK_EQ_INT(s_c.count, 0);
    wire(3);
    world_set(&s_w, 3, L + 1, 1, BLOCK_STONE); /* beside the dust: woken */
    CHECK_EQ_INT(s_c.count > 0, 1);
    ticks(3);
    CHECK_EQ_INT(s_c.count, 0);
    CHECK_EQ_INT(s_c.dropped, 0);
}

void test_circuit(void)
{
    dust_falloff();
    dust_steps();
    torch_inverts();
    button_pulse();
    repeater_way();
    repeater_delay();
    lamp_light();
    door_power();
    circuit_quiet();
}
