/* v0.4.0 world generation, the surface part: the new plants in plant_for(),
 * vines on jungle trunks, podzol under spruces, mud on river banks and lily
 * pads on swamp rivers (trees_plants.c, trees_more.c, trees_wet.c). Each is
 * run on a canvas made by hand. test_gen_more2.c has what lies underground. */
#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk.h"
#include "terrain.h"
#include "test.h"
#include "test_v040.h"
#include "trees_internal.h"

#define FAR_Z 9000 /* far from any spawn, village or ruin: nothing blocks a plant there */

typedef struct {
    int biome, ground, lo, n, plant; /* roll lo .. lo + n - 1 gives plant */
} Row;

static const Row k_rows[] = {
    { BIOME_PLAINS, BLOCK_GRASS, 33, 1, BLOCK_TULIP },         { BIOME_PLAINS, BLOCK_GRASS, 34, 1, BLOCK_CORNFLOWER },
    { BIOME_PLAINS, BLOCK_GRASS, 35, 1, BLOCK_SUNFLOWER },     { BIOME_PLAINS, BLOCK_GRASS, 36, 3, BLOCK_TALL_GRASS },
    { BIOME_PLAINS, BLOCK_GRASS, 39, 1, BLOCK_AIR },           { BIOME_FOREST, BLOCK_GRASS, 24, 1, BLOCK_ALLIUM },
    { BIOME_FOREST, BLOCK_GRASS, 25, 3, BLOCK_TALL_GRASS },    { BIOME_FOREST, BLOCK_GRASS, 28, 1, BLOCK_AIR },
    { BIOME_BIRCH_FOREST, BLOCK_GRASS, 21, 1, BLOCK_CORNFLOWER }, { BIOME_BIRCH_FOREST, BLOCK_GRASS, 22, 2, BLOCK_TALL_GRASS },
    { BIOME_BIRCH_FOREST, BLOCK_GRASS, 24, 1, BLOCK_AIR },     { BIOME_DARK_FOREST, BLOCK_GRASS, 17, 2, BLOCK_LARGE_FERN },
    { BIOME_DARK_FOREST, BLOCK_GRASS, 19, 1, BLOCK_AIR },      { BIOME_TAIGA, BLOCK_GRASS, 30, 3, BLOCK_LARGE_FERN },
    { BIOME_TAIGA, BLOCK_GRASS, 33, 1, BLOCK_AIR },            { BIOME_SWAMP, BLOCK_GRASS, 24, 2, BLOCK_TALL_GRASS },
    { BIOME_SWAMP, BLOCK_GRASS, 26, 1, BLOCK_AIR },            { BIOME_SAVANNA, BLOCK_GRASS, 36, 4, BLOCK_TALL_GRASS },
    { BIOME_SAVANNA, BLOCK_GRASS, 40, 1, BLOCK_AIR },          { BIOME_JUNGLE, BLOCK_GRASS, 24, 4, BLOCK_LARGE_FERN },
    { BIOME_JUNGLE, BLOCK_GRASS, 28, 2, BLOCK_TALL_GRASS },    { BIOME_JUNGLE, BLOCK_GRASS, 30, 1, BLOCK_AIR },
    { BIOME_TAIGA, BLOCK_PODZOL, 10, 1, BLOCK_FERN },          { BIOME_PLAINS, BLOCK_PODZOL, 0, 1, BLOCK_SHORT_GRASS },
    { BIOME_TAIGA, BLOCK_MUD, 10, 1, BLOCK_AIR },              { BIOME_TAIGA, BLOCK_DIRT, 10, 1, BLOCK_AIR },
};

static void check_plant_for(void)
{
    int i, r, bad = 0;

    for (i = 0; i < (int)(sizeof k_rows / sizeof k_rows[0]); i++)
        for (r = k_rows[i].lo; r < k_rows[i].lo + k_rows[i].n; r++)
            bad += plant_for(k_rows[i].biome, k_rows[i].ground, (unsigned)r) != k_rows[i].plant;
    CHECK_EQ_INT(bad, 0);
}

static void ground(Chunk *c, int h, int top)
{
    int y, x, z;

    memset(c->blocks, 0, sizeof c->blocks);
    for (y = 0; y < h; y++)
        memset(c->blocks[y], BLOCK_STONE, sizeof c->blocks[y]);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            c->blocks[h][z][x] = (uint8_t)top;
}

static void flat(TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE], int h, int kind, int surface, int biome)
{
    int x, z;

    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            col[z][x].height = h;
            col[z][x].kind = (TerrainKind)kind;
            col[z][x].surface = (uint8_t)surface;
            col[z][x].biome = (uint8_t)biome;
        }
}

static int count(const Chunk *c, int block)
{
    int n = 0, y, x, z;

    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                n += c->blocks[y][z][x] == block;
    return n;
}

/* Savanna ground: tall grass is on the top rolls (36 to 39), past the first 36. */
static void check_plants_run(void)
{
    static Chunk c;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    int k, tall = 0, grass = 0;

    flat(col, 64, TERRAIN_PLAINS, BLOCK_GRASS, BIOME_SAVANNA);
    for (k = 0; k < 40; k++) {
        StructCanvas cv = { &c.blocks[0][0][0], k * CHUNK_SIZE, FAR_Z, CHUNK_SIZE, CHUNK_SIZE };
        TreeCols s = { 2026u, &col[0][0], k * CHUNK_SIZE, FAR_Z, NULL };

        ground(&c, 64, BLOCK_GRASS);
        trees_plants(&cv, &s);
        tall += count(&c, BLOCK_TALL_GRASS);
        grass += count(&c, BLOCK_SHORT_GRASS);
    }
    CHECK_EQ_INT(grass > 600, 1); /* 36 in 256 of 10240 columns: about 1440 */
    CHECK_EQ_INT(tall > 50, 1);   /* 4 in 256: about 160 */
}

/* A jungle trunk of logs from y 61 up, vines beside it, over many salts. */
static void check_vines(void)
{
    static uint8_t cells[32 * CHUNK_SIZE * 128];
    StructCanvas cv = { cells, 0, 0, 32, CHUNK_SIZE };
    int kinds[3] = { TREE_JUNGLE, TREE_OAK, TREE_JUNGLE_GIANT }, ki, salt, y, bad = 0, found = 0, wrong_kind = 0, over = 0;

    CHECK_EQ_INT(WORLD_HEIGHT <= 128, 1);
    for (ki = 0; ki < 3; ki++)
        for (salt = 0; salt < 120; salt++) {
            Tree t = { kinds[ki], 15, 8, 60, { 60, 60, 60, 60 }, (uint32_t)salt * 2654435761u, 0 };
            int vines = 0, x, z, top = salt & 1 ? 63 : 72, side;

            memset(cells, 0, sizeof cells);
            for (y = 61; y <= 72; y++) /* odd salts: a short trunk, leaves over it */
                structure_canvas_set(&cv, 15, y, 8, y <= top ? BLOCK_JUNGLE_LOG : BLOCK_JUNGLE_LEAVES);
            structure_canvas_set(&cv, 14, 62, 8, BLOCK_STONE); /* a solid cell beside the trunk: kept */
            trees_vines(&cv, &t, 1);
            for (y = 0; y < WORLD_HEIGHT; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < 32; x++)
                        if (structure_canvas_get(&cv, x, y, z) == BLOCK_VINE) {
                            vines++;
                            bad += !(x == 14 || x == 16 || z == 7 || z == 9); /* beside the trunk */
                            bad += y < 61 || y > 66 || structure_canvas_get(&cv, 15, y, 8) != BLOCK_JUNGLE_LOG;
                            over += x == 16; /* past the trunk's chunk (x 16 on) */
                            bad += x == 14 && y == 62;
                        }
            bad += structure_canvas_get(&cv, 14, 62, 8) != BLOCK_STONE;
            for (side = 0; side < 3; side++) { /* a strip is 3 to 6 long, or not there (the stone side is cut short) */
                int sx = side == 0 ? 16 : 15, sz = side == 0 ? 8 : side == 1 ? 7 : 9, n = 0;

                for (y = 61; y <= 72; y++)
                    n += structure_canvas_get(&cv, sx, y, sz) == BLOCK_VINE;
                bad += n != 0 && n < 3;
            }
            if (kinds[ki] == TREE_JUNGLE)
                found += vines > 0;
            else
                wrong_kind += vines;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(found > 15, 1); /* one tree in 3, then one side in 2: most salts' trees */
    CHECK_EQ_INT(wrong_kind, 0);
    CHECK_EQ_INT(over, 0);
}

/* Podzol under a spruce: its column and most of the 21 round it, grass only. */
static void check_podzol(void)
{
    static Chunk c;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    TreeCols s = { 2026u, &col[0][0], 0, FAR_Z, NULL };
    StructCanvas cv = { &c.blocks[0][0][0], 0, FAR_Z, CHUNK_SIZE, CHUNK_SIZE };
    Tree t = { TREE_SPRUCE, 8, FAR_Z + 8, 64, { 64, 64, 64, 64 }, 12345u, 0 };
    int dx, dz, near = 0, far = 0;

    flat(col, 64, TERRAIN_PLAINS, BLOCK_GRASS, BIOME_TAIGA);
    ground(&c, 64, BLOCK_GRASS);
    c.blocks[64][8][9] = BLOCK_DIRT; /* not grass: stays */
    trees_podzol(&cv, &s, &t, 1);
    CHECK_EQ_INT(c.blocks[64][8][8], BLOCK_PODZOL);
    CHECK_EQ_INT(c.blocks[64][8][9], BLOCK_DIRT);
    for (dz = -4; dz <= 4; dz++)
        for (dx = -4; dx <= 4; dx++) {
            int is = c.blocks[64][8 + dz][8 + dx] == BLOCK_PODZOL;

            if (dx * dx + dz * dz <= 5)
                near += is;
            else
                far += is;
        }
    CHECK_EQ_INT(near >= 10 && near <= 20, 1);
    CHECK_EQ_INT(far, 0);
    ground(&c, 64, BLOCK_GRASS);
    t.kind = TREE_OAK; /* only a spruce does it */
    trees_podzol(&cv, &s, &t, 1);
    CHECK_EQ_INT(count(&c, BLOCK_PODZOL), 0);
}

/* A strip of river: water at x 0 to 3, a sand bank at the water's level at x 4, land beyond. */
static void river(Chunk *c, TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE], int kind, int biome)
{
    int x, z, y;

    flat(col, 70, TERRAIN_PLAINS, BLOCK_GRASS, biome);
    ground(c, 70, BLOCK_GRASS);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < 5; x++) {
            col[z][x].height = x < 4 ? 55 : TERRAIN_SEA;
            col[z][x].kind = (TerrainKind)kind;
            col[z][x].surface = BLOCK_SAND;
            for (y = 55; y <= 70; y++)
                c->blocks[y][z][x] = (uint8_t)(x < 4 ? (y == 55 ? BLOCK_SAND : y <= TERRAIN_SEA ? BLOCK_WATER : BLOCK_AIR)
                                              : (y < TERRAIN_SEA ? BLOCK_STONE : y == TERRAIN_SEA ? BLOCK_SAND : BLOCK_AIR));
        }
}

static void check_wet(void)
{
    static Chunk c;
    static TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    int variant, k, x, z, mud[5] = { 0, 0, 0, 0, 0 }, pads[5] = { 0, 0, 0, 0, 0 }, bad = 0, y;

    for (variant = 0; variant < 5; variant++) /* a swamp river, a plain river, a beach by a swamp, a river with a pier, a dry river bed */
        for (k = 0; k < 40; k++) {
            StructCanvas cv = { &c.blocks[0][0][0], k * CHUNK_SIZE, FAR_Z, CHUNK_SIZE, CHUNK_SIZE };
            TreeCols s = { 2026u, &col[0][0], k * CHUNK_SIZE, FAR_Z, NULL };

            river(&c, col, variant == 2 ? TERRAIN_BEACH : TERRAIN_RIVER, variant == 1 ? BIOME_RIVER : BIOME_SWAMP);
            for (z = 0; variant == 3 && z < CHUNK_SIZE; z++) { /* a plank over the water, a post over the water */
                c.blocks[TERRAIN_SEA][z][1] = BLOCK_PLANKS;
                c.blocks[TERRAIN_SEA + 1][z][2] = BLOCK_PLANKS;
            }
            for (z = 0; variant == 4 && z < CHUNK_SIZE; z++) /* no water: sand banks at the sea's level with nothing wet by them */
                for (x = 0; x < 4; x++) {
                    col[z][x].height = TERRAIN_SEA;
                    for (y = 55; y <= TERRAIN_SEA + 1; y++)
                        c.blocks[y][z][x] = (uint8_t)(y < TERRAIN_SEA ? BLOCK_STONE : y == TERRAIN_SEA ? BLOCK_SAND : BLOCK_AIR);
                }
            trees_wet(&cv, &s);
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++) {
                    int on = c.blocks[TERRAIN_SEA][z][x], above = c.blocks[TERRAIN_SEA + 1][z][x];

                    mud[variant] += on == BLOCK_MUD;
                    pads[variant] += above == BLOCK_LILY_PAD;
                    bad += on == BLOCK_MUD && x != 4;                                /* only on the bank */
                    bad += above == BLOCK_LILY_PAD && (x > 3 || on != BLOCK_WATER);  /* only on the river's water */
                    bad += x == 4 && above != BLOCK_AIR;                             /* nothing on the bank's top */
                    bad += variant == 4 && on == BLOCK_MUD && x >= 1 && x <= 14 && z >= 1 && z <= 14; /* dry: no mud */
                    bad += variant == 3 && x == 2 && above != BLOCK_PLANKS;          /* a pad never takes a built cell */
                }
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(mud[0] > 50 && pads[0] > 50, 1); /* 1 in 2 of 16 banks, 1 in 6 of 64 river columns, by 40 */
    CHECK_EQ_INT(mud[1] > 50, 1); /* a plain river: mud, but its pads need a swamp */
    CHECK_EQ_INT(pads[1], 0);
    CHECK_EQ_INT(mud[2], 0); /* a beach is not a river bank */
    CHECK_EQ_INT(pads[3] > 50, 1); /* the pier leaves the rest of the swamp river its pads */
}

void test_gen_more(void)
{
    check_plant_for();
    check_plants_run();
    check_vines();
    check_podzol();
    check_wet();
}
