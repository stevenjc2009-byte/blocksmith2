#include <math.h>
#include <stdint.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "craft.h"
#include "craft_list.h"
#include "hotbar.h"
#include "item.h"
#include "mine.h"
#include "picker.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* Row 5-09 (second part): the chest as a block. Four ids, one for each way
 * its front can face (the way the player looked when placing it, turned
 * round), one tile for its lid and one for its front, dug and dropped as
 * the plain chest, made from eight planks round an empty middle on the
 * crafting table's grid. Its screen and its store are test_chest_ui.c and
 * test_box.c. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];

static uint32_t texel(int tile, int x, int y)
{
    return s_atlas[((tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                   (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x];
}

static int red(uint32_t c) { return (int)(c >> 24); }
static int green(uint32_t c) { return (int)(c >> 16 & 0xFF); }
static int blue(uint32_t c) { return (int)(c >> 8 & 0xFF); }

/* Grey steel, as the table's tools (test_table.c). */
static int is_steel(uint32_t c)
{
    return red(c) > 120 && green(c) - red(c) < 16 && blue(c) - red(c) < 16 &&
           red(c) <= green(c) && green(c) <= blue(c);
}

/* The way a face points, as x and z (y faces: 0, 0). */
static void face_dir(int face, int *dx, int *dz)
{
    *dx = face == FACE_POS_X ? 1 : face == FACE_NEG_X ? -1 : 0;
    *dz = face == FACE_POS_Z ? 1 : face == FACE_NEG_Z ? -1 : 0;
}

/* The one side face of chest id b showing its front. */
static int front_of(int b)
{
    int f, front = -1, fronts = 0;

    for (f = 0; f < FACE_COUNT; f++)
        if (block_face_tile(b, f) == TILE_CHEST_FRONT) {
            front = f;
            fronts++;
        }
    return fronts == 1 ? front : -1;
}

static void test_ids(void)
{
    int b, f, others = 0;

    /* Saved ids: they never move. */
    CHECK_EQ_INT(BLOCK_CHEST, 50);
    CHECK_EQ_INT(BLOCK_CHEST_SOUTH, 51);
    CHECK_EQ_INT(BLOCK_CHEST_WEST, 52);
    CHECK_EQ_INT(BLOCK_CHEST_NORTH, 53);
    CHECK_EQ_INT(BLOCK_FURNACE, 54);
    CHECK_EQ_INT(BLOCK_FURNACE_SOUTH, 55);
    CHECK_EQ_INT(BLOCK_FURNACE_WEST, 56);
    CHECK_EQ_INT(BLOCK_FURNACE_NORTH, 57);
    CHECK_EQ_INT(BLOCK_GLASS, 58); /* row 5-10 */
    CHECK_EQ_INT(BLOCK_LADDER, 59);
    CHECK_EQ_INT(BLOCK_LADDER_NORTH, 62);
    CHECK_EQ_INT(BLOCK_DOOR, 63);
    CHECK_EQ_INT(BLOCK_DOOR_END, 78);
    CHECK_EQ_INT(BLOCK_BED, 79);
    CHECK_EQ_INT(BLOCK_BED_END, 86);
    CHECK_EQ_INT(BLOCK_COUNT >= 106, 1); /* more may come after (shp-: not pinned);  row 6-03: farmland and 4 wheat stages; row 6-06: 10 rail shapes; row 7-10: 4 signs */
    CHECK_EQ_INT(BLOCK_COUNT <= ITEM_FIRST, 1);
    for (b = 0; b < BLOCK_COUNT + 2; b++) {
        int chest = b >= BLOCK_CHEST && b <= BLOCK_CHEST_NORTH;
        int furnace = b >= BLOCK_FURNACE && b <= BLOCK_FURNACE_NORTH;

        CHECK_EQ_INT(block_is_chest(b), chest);
        CHECK_EQ_INT(block_is_furnace(b), furnace);
        CHECK_EQ_INT(block_holds(b), chest || furnace || b == BLOCK_BARREL || b == BLOCK_ENCHANT_TABLE || b == BLOCK_ANVIL || b == BLOCK_BREWING_STAND ||
                                         b == BLOCK_HOPPER || b == BLOCK_DROPPER); /* sto-; PLAY-9; PLAY-8; BUILD-6 */
        CHECK_EQ_INT(block_unturned(b), chest     ? BLOCK_CHEST
                                        : furnace ? BLOCK_FURNACE
                                        : block_is_ladder(b) ? BLOCK_LADDER
                                        : block_is_door(b) ? BLOCK_DOOR
                                        : block_is_bed(b) ? BLOCK_BED
                                        : block_is_rail(b) ? BLOCK_RAIL /* row 6-06 */
                                        : block_is_cocoa(b) ? BLOCK_COCOA /* dye- */
                                        : block_is_sign(b) ? BLOCK_SIGN /* row 7-10 */
                                        : b == BLOCK_LAMP_LIT ? BLOCK_LAMP /* circ- */
                                        : b == BLOCK_PISTON_HEAD ? BLOCK_PISTON /* BUILD-5: a head is its piston */
                                        : b == BLOCK_STICKY_HEAD ? BLOCK_STICKY_PISTON : b);
        if (!chest && !furnace && !block_is_door(b) && !block_is_bed(b) && !block_is_sign(b))
            others += block_turned(b, 1.0f) != b;
    }
    CHECK_EQ_INT(block_is_chest(ITEM_STICK) || block_is_chest(-1), 0);
    CHECK_EQ_INT(block_holds(ITEM_CHARCOAL) || block_holds(-1), 0);
    CHECK_EQ_INT(others, 0); /* only the chest, the furnace, the door and the bed (5-10) turn, and the sign (7-10) */
    CHECK_EQ_INT(block_turned(BLOCK_CHEST_WEST, 0.0f), BLOCK_CHEST_WEST); /* a turned one stays */
    for (b = BLOCK_CHEST; b <= BLOCK_CHEST_NORTH; b++) {
        CHECK_EQ_INT(block_solid(b), 1);
        CHECK_EQ_INT(block_is_plant(b), 0);
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_Y), TILE_CHEST_TOP);
        CHECK_EQ_INT(block_face_tile(b, FACE_NEG_Y), TILE_CHEST_TOP);
        CHECK_EQ_INT(front_of(b) >= 0, 1); /* one front, on a side */
        CHECK_EQ_INT(front_of(b) != FACE_POS_Y && front_of(b) != FACE_NEG_Y, 1);
        for (f = 0; f < FACE_COUNT; f++)
            if (f != front_of(b) && f != FACE_POS_Y && f != FACE_NEG_Y)
                CHECK_EQ_INT(block_face_tile(b, f), TILE_CHEST_SIDE);
        /* Dug like the table: 3.75 s, an axe quicker, the hand gets it. */
        CHECK_NEAR(mine_time(b), 3.75, 1e-6);
        CHECK_EQ_INT(tool_wants(b), TOOL_AXE);
        CHECK_EQ_INT(tool_needed(b), 0);
        CHECK_EQ_INT(mine_time_with(b, ITEM_STONE_AXE) < 3.75f, 1);
        CHECK_EQ_INT(tool_harvests(b, BLOCK_AIR), 1);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_CHEST); /* any way round, the plain chest */
    }
    /* Each turned id has its own front; the plain one's is +x, the side
     * the hotbar's icon shows. */
    CHECK_EQ_INT(front_of(BLOCK_CHEST), FACE_POS_X);
    CHECK_EQ_INT(front_of(BLOCK_CHEST_SOUTH), FACE_POS_Z);
    CHECK_EQ_INT(front_of(BLOCK_CHEST_WEST), FACE_NEG_X);
    CHECK_EQ_INT(front_of(BLOCK_CHEST_NORTH), FACE_NEG_Z);
    CHECK_EQ_INT(item_slot_ok(BLOCK_CHEST), 1);
}

/* Placed, the front faces the player: back along the way they look. */
static void test_turned(void)
{
    static const float yaws[] = { 0.0f, 0.3f, 0.78f, 0.79f, 1.5708f, 2.0f, 3.1416f, 3.9f,
                                  4.7124f, 5.4f, 5.6f, 6.2f, 6.28f };
    unsigned i;
    int seen[4] = { 0 };

    for (i = 0; i < sizeof yaws / sizeof yaws[0]; i++) {
        float y = yaws[i], fx = sinf(y), fz = -cosf(y); /* camera.h: 0 north, more east */
        int b = block_turned(BLOCK_CHEST, y), dx, dz;

        CHECK_EQ_INT(block_is_chest(b), 1);
        face_dir(front_of(b), &dx, &dz);
        /* Facing back at the eye: the nearest quarter, within 45 degrees. */
        CHECK_EQ_INT(dx * fx + dz * fz < -0.7f, 1);
        if (b >= BLOCK_CHEST && b <= BLOCK_CHEST_NORTH)
            seen[b - BLOCK_CHEST] = 1;
    }
    CHECK_EQ_INT(seen[0] && seen[1] && seen[2] && seen[3], 1);
    CHECK_EQ_INT(block_turned(BLOCK_CHEST, 0.0f), BLOCK_CHEST_SOUTH); /* looking north */
    CHECK_EQ_INT(block_turned(BLOCK_CHEST, 1.5708f), BLOCK_CHEST_WEST); /* east */
    CHECK_EQ_INT(block_turned(BLOCK_CHEST, 3.1416f), BLOCK_CHEST_NORTH); /* south */
    CHECK_EQ_INT(block_turned(BLOCK_CHEST, 4.7124f), BLOCK_CHEST); /* west */
}

static void test_tiles(void)
{
    static const int tiles[3] = { TILE_CHEST_TOP, TILE_CHEST_SIDE, TILE_CHEST_FRONT };
    int i, j, x, y, steel_front = 0, steel_side = 0;

    blocktex_build(s_atlas);
    for (i = 0; i < 3; i++) {
        int bad = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = texel(tiles[i], x, y);

                bad += (c & 0xFF) != 0xFF; /* a whole cube */
                bad += red(c) == 255 && green(c) == 0 && blue(c) == 255; /* not the magenta check */
            }
        CHECK_EQ_INT(bad, 0);
        for (j = 0; j < i; j++) {
            int unlike = 0;

            for (y = 0; y < BLOCKTEX_TILE; y++)
                for (x = 0; x < BLOCKTEX_TILE; x++)
                    unlike += texel(tiles[i], x, y) != texel(tiles[j], x, y);
            CHECK_EQ_INT(unlike > 20, 1);
        }
        /* Not the table's, nor the planks'. */
        CHECK_EQ_INT(texel(tiles[i], 3, 2) != texel(TILE_TABLE_SIDE, 3, 2) ||
                         texel(tiles[i], 12, 12) != texel(TILE_TABLE_SIDE, 12, 12), 1);
        CHECK_EQ_INT(texel(tiles[i], 3, 2) != texel(TILE_PLANKS, 3, 2), 1);
    }
    /* The latch: steel in the front's middle, none on a side. */
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            steel_front += is_steel(texel(TILE_CHEST_FRONT, x, y));
            steel_side += is_steel(texel(TILE_CHEST_SIDE, x, y));
        }
    CHECK_EQ_INT(steel_front, 8); /* columns 7 and 8, rows 4 to 7 */
    CHECK_EQ_INT(is_steel(texel(TILE_CHEST_FRONT, 7, 5)), 1);
    CHECK_EQ_INT(steel_side, 0);
    /* The gap under the lid across row 5 of a side, darker than the boards. */
    for (x = 1; x < 15; x++)
        CHECK_EQ_INT(red(texel(TILE_CHEST_SIDE, x, 5)) + 40 < red(texel(TILE_CHEST_SIDE, x, 9)), 1);
    /* Warm wood: more red than blue. */
    CHECK_EQ_INT(red(texel(TILE_CHEST_TOP, 6, 6)) > blue(texel(TILE_CHEST_TOP, 6, 6)) + 60, 1);
    /* The lines between boards: down column 3 of the lid (its boards run
     * across), along row 7 of a side. */
    for (i = 1; i < 15; i++) {
        CHECK_EQ_INT(red(texel(TILE_CHEST_TOP, 3, i)) < red(texel(TILE_CHEST_TOP, 2, i)), 1);
        CHECK_EQ_INT(red(texel(TILE_CHEST_SIDE, i, 7)) < red(texel(TILE_CHEST_SIDE, i, 6)), 1);
    }
}

static void test_chest_recipe(void)
{
    int g[CRAFT_CELLS], i;
    const Recipe *r;
    Hotbar hb;
    Bag bag;
    const Recipe *out[CRAFT_LIST_MAX];
    int n, k, listed;

    for (i = 0; i < CRAFT_CELLS; i++)
        g[i] = i == 4 ? BLOCK_AIR : BLOCK_PLANKS; /* a ring of planks */
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_CHEST && r->n == 1 && r->w == 3 && r->h == 3, 1);
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 13) /* row 6-07's 16 upgrades come last */ == r, 1); /* the furnace's, charcoal's torches, the ladder's, the door's, the bed's, the hoes' and bread's after it (and row 7-10's sign) */
    g[4] = BLOCK_PLANKS; /* full: not a chest */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_CHEST, 1);
    g[4] = BLOCK_AIR;
    g[8] = BLOCK_AIR; /* a plank short */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_CHEST, 1);
    g[8] = BLOCK_LOG; /* logs are not planks */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_CHEST, 1);
    /* The list offers it only on the table's 3 by 3, with 8 planks held. */
    hotbar_init(&hb);
    for (i = 0; i < HOTBAR_SLOTS; i++) {
        hb.block[i] = BLOCK_AIR;
        hb.count[i] = 0;
    }
    bag_init(&bag);
    hb.block[0] = BLOCK_PLANKS;
    for (k = 7; k <= 8; k++) {
        hb.count[0] = k;
        n = craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_MAX);
        for (i = 0, listed = 0; i < n; i++)
            listed += out[i]->out == BLOCK_CHEST;
        CHECK_EQ_INT(listed, k == 8);
        n = craft_list(&hb, &bag, 2, out, CRAFT_LIST_MAX);
        for (i = 0, listed = 0; i < n; i++)
            listed += out[i]->out == BLOCK_CHEST;
        CHECK_EQ_INT(listed, 0);
    }
}

/* In full ground it hides as stone does, any way round; in the picker
 * only the plain chest shows. */
static void test_ground_and_picker(void)
{
    static Chunk full;
    const Chunk *nb[NB_COUNT];
    int i, x, y, z, base, chests = 0;

    chunk_clear(&full);
    for (y = 0; y <= 30; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                chunk_set(&full, x, y, z, BLOCK_STONE);
    for (i = 0; i < NB_COUNT; i++)
        nb[i] = &full;
    base = chunk_mesh_count(&full, nb);
    for (i = 0; i < 4; i++)
        chunk_set(&full, 3 + 2 * i, 15, 7, BLOCK_CHEST + i);
    CHECK_EQ_INT(chunk_mesh_count(&full, nb), base);
    for (i = 0; i < picker_count(); i++)
        chests += block_is_chest(picker_block(i));
    CHECK_EQ_INT(chests, 1);
}

void test_chest(void)
{
    test_ids();
    test_turned();
    test_tiles();
    test_chest_recipe();
    test_ground_and_picker();
}
