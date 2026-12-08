#include <stdlib.h>
#include <string.h>

#include "blocktex.h"
#include "test.h"

#define TOL 1e-6

static uint32_t s_atlas[BLOCKTEX_TEXELS];

/* Texel (x, y) of a tile, y from the top of the tile. */
static uint32_t texel(int tile, int x, int y)
{
    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    return s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
}

static int red(uint32_t c) { return (int)(c >> 24); }
static int green(uint32_t c) { return (int)((c >> 16) & 0xFF); }
static int blue(uint32_t c) { return (int)((c >> 8) & 0xFF); }

static int is_green(uint32_t c) { return green(c) > red(c) && green(c) > blue(c); }
static int is_brown(uint32_t c) { return red(c) > green(c) && green(c) > blue(c); }
static int is_white(uint32_t c) { return c == 0xFFFFFFFFu; }

/* Row 4-01: pale yellow sand; water mostly blue, see-through. */
static int is_sand(uint32_t c) { return red(c) >= green(c) && green(c) > blue(c) && red(c) > 180; }
static int is_water(uint32_t c)
{
    return blue(c) > green(c) && green(c) > red(c) && (c & 0xFF) == BLOCKTEX_WATER_ALPHA;
}

/* Which tile a texel of the picture is in. */
static int tile_of(int i)
{
    return (i / BLOCKTEX_SIZE / BLOCKTEX_TILE) * BLOCKTEX_PER_ROW +
           (i % BLOCKTEX_SIZE) / BLOCKTEX_TILE;
}

/* Row 4-02 tiles. */
static int is_snow(uint32_t c) { return red(c) >= 200 && green(c) >= 215 && blue(c) >= 232 && blue(c) >= red(c); }
static int is_ice(uint32_t c) { return blue(c) > red(c) && blue(c) >= green(c) && red(c) >= 100 && green(c) >= 150; }
static int is_red_sand(uint32_t c) { return red(c) > green(c) + 40 && green(c) > blue(c) && red(c) > 150; }
static int is_sand_stone(uint32_t c) { return red(c) >= green(c) && green(c) > blue(c) && red(c) > 160; }
static int is_gravel(uint32_t c)
{
    return abs(red(c) - green(c)) <= 16 && abs(green(c) - blue(c)) <= 16 && red(c) >= 70 && red(c) <= 200;
}
static int is_warm(uint32_t c) { return red(c) > green(c) && green(c) >= blue(c); }

static int is_grey(uint32_t c)
{
    return abs(red(c) - green(c)) <= 8 && abs(green(c) - blue(c)) <= 8 &&
           red(c) >= 70 && red(c) <= 180;
}

/* How many different colours a tile uses: a flat tile would be 1. */
static int colours_in(int tile)
{
    uint32_t seen[BLOCKTEX_TILE * BLOCKTEX_TILE];
    int n = 0, x, y, i;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = texel(tile, x, y);
            for (i = 0; i < n && seen[i] != c; i++)
                ;
            if (i == n)
                seen[n++] = c;
        }
    return n;
}

static void check_tile_all(int tile, int (*test)(uint32_t), const char *what)
{
    int x, y, bad = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            if (!test(texel(tile, x, y)))
                bad++;
    if (bad)
        printf("     (tile %d: %d texels not %s)\n", tile, bad, what);
    CHECK_EQ_INT(bad, 0);
}

/* Mean colour of a tile as 0xRRGGBB00 (row 4-05 structure tiles). */
static uint32_t mean_colour(int tile)
{
    int x, y, r = 0, g = 0, b = 0, n = BLOCKTEX_TILE * BLOCKTEX_TILE;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = texel(tile, x, y);
            r += red(c);
            g += green(c);
            b += blue(c);
        }
    return ((uint32_t)(r / n) << 24) | ((uint32_t)(g / n) << 16) | ((uint32_t)(b / n) << 8) | 0xFF;
}

static void check_structure_tiles(void)
{
    int tile;

    for (tile = TILE_PLANKS; tile <= TILE_LOG_TOP; tile++)
        CHECK_EQ_INT(is_brown(mean_colour(tile)), 1); /* planks and both log tiles: brown */
    CHECK_EQ_INT(is_grey(mean_colour(TILE_COBBLE)), 1);
    /* moss makes the mossy tile greener than plain cobble, but still stone */
    CHECK_EQ_INT(green(mean_colour(TILE_MOSSY_COBBLE)) - red(mean_colour(TILE_MOSSY_COBBLE)) >
                     green(mean_colour(TILE_COBBLE)) - red(mean_colour(TILE_COBBLE)) + 5, 1);
    CHECK_EQ_INT(mean_colour(TILE_PLANKS) != mean_colour(TILE_LOG_TOP), 1);
}

static void check_grass_side(void)
{
    int x, y, bad_run = 0, bad_below = 0, min_run = 99, max_run = 0;

    for (x = 0; x < BLOCKTEX_TILE; x++) {
        int run = 0;
        /* Green from the top edge down, then only brown. */
        while (run < BLOCKTEX_TILE && is_green(texel(TILE_GRASS_SIDE, x, run)))
            run++;
        if (run < 1 || run > 6)
            bad_run++;
        if (run < min_run)
            min_run = run;
        if (run > max_run)
            max_run = run;
        for (y = run; y < BLOCKTEX_TILE; y++)
            if (!is_brown(texel(TILE_GRASS_SIDE, x, y)))
                bad_below++;
    }
    CHECK_EQ_INT(bad_run, 0);
    CHECK_EQ_INT(bad_below, 0);
    /* The grass edge is ragged, not a straight line. */
    CHECK_EQ_INT(max_run > min_run, 1);
}

/* Row 3-03: the torch tile is a two-texel stick on the slot grey, columns
 * 7 and 8: flame and ember in rows 6 to 8, wood in rows 9 to 15. */
static void check_torch(void)
{
    const float t = 1.0f / BLOCKTEX_SIZE, tv = 1.0f / BLOCKTEX_HEIGHT;
    float uv[4];
    int x, y, grey = 0, flame = 0, wood = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = texel(TILE_TORCH, x, y);
            int stick = x >= 7 && x <= 8 && y >= 6;

            if (!stick && red(c) == 60 && green(c) == 60 && blue(c) == 60)
                grey++;
            else if (stick && y <= 8 && red(c) >= 240 && green(c) > blue(c))
                flame++;
            else if (stick && y >= 9 && is_brown(c) && red(c) < 140)
                wood++;
        }
    CHECK_EQ_INT(grey, 256 - 20);
    CHECK_EQ_INT(flame, 6);
    CHECK_EQ_INT(wood, 14);
    CHECK_EQ_INT(TILE_TORCH, 6); /* column 6, row 0 of the 16 by 16 atlas: left at texel 96 */
    blocktex_sub_uv(TILE_TORCH, 7, 6, 9, 16, uv);
    CHECK_NEAR(uv[0], 0.375f + 7 * t + BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[2], 0.375f + 9 * t - BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[3], 1.0f - 6 * tv - BLOCKTEX_INSET_V, TOL);
    CHECK_NEAR(uv[1], 1.0f - 16 * tv + BLOCKTEX_INSET_V, TOL);
}

/* Row 5-05: each crack picture keeps the last one's cracks and adds more,
 * so digging looks like it spreads; nothing but the cracks is drawn. */
static void check_cracks(void)
{
    int k, x, y, bad = 0, n[4] = { 0, 0, 0, 0 };

    for (k = 0; k < 4; k++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = texel(TILE_CRACK_0 + k, x, y);

                n[k] += c != 0u;
                bad += c != 0u && (c & 0xFF) != 0xFF;
                bad += k > 0 && texel(TILE_CRACK_0 + k - 1, x, y) != 0u && c == 0u;
            }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(n[0] > 0, 1);
    CHECK_EQ_INT(n[0] < n[1] && n[1] < n[2] && n[2] < n[3], 1);
    CHECK_EQ_INT(n[3] < BLOCKTEX_TILE * BLOCKTEX_TILE / 2, 1);
}

void test_blocktex(void)
{
    static uint32_t again[BLOCKTEX_TEXELS];
    float uv[4];
    int i, bad_alpha = 0, t;

    blocktex_build(s_atlas);
    blocktex_build(again);
    CHECK_EQ_INT(memcmp(s_atlas, again, sizeof again), 0); /* same every time */

    for (i = 0; i < BLOCKTEX_TEXELS; i++)
        if (tile_of(i) != TILE_WATER && tile_of(i) != TILE_WATER_FLOW && /* overnight 11-30: water */
            !(tile_of(i) >= TILE_SHORT_GRASS && tile_of(i) <= TILE_STONE_SHOVEL) &&
            tile_of(i) != TILE_CHARCOAL && tile_of(i) != TILE_GLASS && tile_of(i) != TILE_LADDER &&
            tile_of(i) != TILE_DOOR_TOP && tile_of(i) != TILE_DOOR_ICON && tile_of(i) != TILE_BED_SIDE &&
            tile_of(i) != TILE_BED_ICON && tile_of(i) != TILE_RAW_PORK &&
            tile_of(i) != TILE_COOKED_PORK && tile_of(i) != TILE_RAW_BEEF && tile_of(i) != TILE_COOKED_BEEF &&
            tile_of(i) != TILE_RAW_MUTTON && tile_of(i) != TILE_COOKED_MUTTON &&
            tile_of(i) != TILE_RAW_CHICKEN && tile_of(i) != TILE_COOKED_CHICKEN &&
            !(tile_of(i) >= TILE_WHEAT_0 && tile_of(i) <= TILE_MINECART) &&
            !(tile_of(i) >= TILE_GLYPHS && tile_of(i) <= TILE_GLYPHS_END) && /* row 7-10: the letters */
            !blocktex_sky_texel(i % BLOCKTEX_SIZE, i / BLOCKTEX_SIZE, &(uint32_t){ 0 }) && /* the sun and moon (overnight 11-30) */
            tile_of(i) != TILE_ICE && /* ice: see-through like glass */
            tile_of(i) != TILE_FRAMED_GLASS && /* BLK-13: so are its panes */
            !(tile_of(i) >= TILE_TULIP && tile_of(i) < TILE_MORE_END) && /* BLK-18 on: the v0.4.0 plants, cut out */
            !(tile_of(i) >= TILE_FISHING_ROD && tile_of(i) <= TILE_BOBBER) && /* sto-: its items */
            !(tile_of(i) >= TILE_COAL && tile_of(i) <= TILE_IRON_PICKAXE) && /* cav- group: its items */
            !(tile_of(i) >= TILE_OAK_SAPLING && tile_of(i) <= TILE_ACACIA_SAPLING) && tile_of(i) != TILE_LANTERN && /* blk- */
            !(tile_of(i) >= TILE_IRON_SWORD && tile_of(i) < TILE_SWORDS_END) && /* 9-08: the new swords */
            !(tile_of(i) >= TILE_EMPTY_BUCKET && tile_of(i) <= TILE_LAVA_BUCKET) && /* bkt- group: the buckets */
            !(tile_of(i) >= TILE_ITM_FIRST && tile_of(i) < TILE_ITM_END) && /* itm- group: cane, web and the items */
            !(tile_of(i) >= TILE_DYE_FIRST && tile_of(i) <= TILE_LILY_OF_THE_VALLEY) && /* dye- group: all but the ore */
            tile_of(i) != TILE_COCOA_SMALL && tile_of(i) != TILE_COCOA_MID && /* cocoa-: the young pods, cut out */
            tile_of(i) != TILE_BLOB_SHADOW && /* LIGHT-12: the blob shadow is a soft disc */
            tile_of(i) != TILE_BONE && /* pets-: the bone is cut out */
            tile_of(i) != TILE_EMERALD && /* vil-: the emerald is cut out */
            !(tile_of(i) >= TILE_ARMOR_FIRST && tile_of(i) < TILE_BOW_END) && /* PLAY-1, PLAY-2: the armor, bow and arrow pictures are cut out */
            !(tile_of(i) >= TILE_FIRE_FIRST && tile_of(i) < TILE_KIT_END) && /* PLAY-3: flint and steel, the flames; PLAY-7: the crops and their items; ITM-1: the shears: cut out */
            !(tile_of(i) >= TILE_STEM_0 && tile_of(i) < TILE_MELON_END) && /* mel-: stems, seeds, slice: cut out */
            !(tile_of(i) >= TILE_IM_FIRST && tile_of(i) < TILE_IM_END) && /* the v0.4.0 item picks: cut out */
            !(tile_of(i) >= TILE_POTION_HEAL && tile_of(i) < TILE_BREW_END) && /* PLAY-8: the potions: cut out */
            !(tile_of(i) >= TILE_W1_FIRST && tile_of(i) < TILE_W1_END) && /* WORLD-3: the snowball: cut out */
            !(tile_of(i) >= TILE_DIM_FIRST && tile_of(i) < TILE_DIM_END) && /* DIM-17: ember seeds, ember wheat: cut out */
            (s_atlas[i] & 0xFF) != 0xFF)
            bad_alpha++; /* only water, the plants (row 4-03), the apple (5-04), the cracks (5-05) and the items (5-06, charcoal 5-09), glass, the ladder, the door's windows and its icon, the bed's side above it and its icon (5-10), raw pork (6-01d) and cooked (6-01e), beef (6-01f), wheat and the farm items (6-03) let the world show through: not row 5-09's blocks */
    CHECK_EQ_INT(bad_alpha, 0);
    CHECK_EQ_INT(BLOCKTEX_WATER_ALPHA > 0x60 && BLOCKTEX_WATER_ALPHA < 0xE0, 1);

    check_tile_all(TILE_GRASS_TOP, is_green, "green");
    check_tile_all(TILE_DIRT, is_brown, "brown");
    check_tile_all(TILE_STONE, is_grey, "grey");
    check_grass_side();
    check_torch();
    check_structure_tiles();
    check_cracks();
    check_tile_all(TILE_SAND, is_sand, "sand"); /* row 4-01 */
    check_tile_all(TILE_WATER, is_water, "water");
    CHECK_EQ_INT(TILE_SAND, 8);
    CHECK_EQ_INT(TILE_WATER, 9);

    for (t = 0; t < TILE_COUNT; t++)
        if (t != TILE_CLOUD && !(t >= TILE_GLYPHS && t <= TILE_GLYPHS_END)) /* row 3-04: the clouds are flat white; row 7-10: a letter is ink or nothing */
            CHECK_EQ_INT(colours_in(t) >= 8, 1);
    check_tile_all(TILE_CLOUD, is_white, "white");
    blocktex_tile_uv(TILE_CLOUD, uv); /* tile 7: first row, eighth column */
    CHECK_NEAR(uv[0], 0.4375 + BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[1], 0.96875 + BLOCKTEX_INSET_V, TOL);

    /* An unused tile is the magenta and black check. bkt- group: the
     * buckets took 203..205, so TILE_COUNT is the sky's 206; itm- took
     * 208..213 and swd-'s swords 214 and 215, so 216 was the first tile
     * left unused. dye- took 216..221, up to the sun's lower half (222):
     * the atlas is full, no tile shows the check now. */
    CHECK_EQ_INT(TILE_COUNT, 206);
    CHECK_EQ_INT(TILE_ITM_END, 216);
    CHECK_EQ_INT(TILE_DYE_FIRST, 216);
    CHECK_EQ_INT(TILE_DYE_END, 222);
    CHECK_EQ_INT((int)texel(216, 0, 0) != (int)0xFF00FFFFu, 1);
    for (t = TILE_DYE_FIRST; t < TILE_DYE_END; t++)
        CHECK_EQ_INT(colours_in(t) >= 8, 1);

    /* Tile 0 is the top-left of the picture: u 0..0.0625, v 0.9375..1
     * (row 5-09: 16 tiles a row). */
    blocktex_tile_uv(TILE_GRASS_TOP, uv);
    CHECK_NEAR(uv[0], 0.0 + BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[1], 0.96875 + BLOCKTEX_INSET_V, TOL);
    CHECK_NEAR(uv[2], 0.0625 - BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[3], 1.0 - BLOCKTEX_INSET_V, TOL);
    /* Tile 3 is the fourth column of the top row. */
    blocktex_tile_uv(TILE_STONE, uv);
    CHECK_NEAR(uv[0], 0.1875 + BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[2], 0.25 - BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[1], 0.96875 + BLOCKTEX_INSET_V, TOL);
    /* Tile 17 is the second row, second column. */
    blocktex_tile_uv(17, uv);
    CHECK_NEAR(uv[0], 0.0625 + BLOCKTEX_INSET, TOL);
    CHECK_NEAR(uv[1], 0.9375 + BLOCKTEX_INSET_V, TOL);
    CHECK_NEAR(uv[3], 0.96875 - BLOCKTEX_INSET_V, TOL);

    /* Row 4-02: the picture grew to 128 pixels (8 by 8 tiles) for the new
     * blocks; each new tile is drawn (not the magenta check) and its own
     * colour, snow white-blue, ice light blue, terracotta bands warm. */
    CHECK_EQ_INT(BLOCKTEX_SIZE, 256); /* row 5-09: 16 by 16 tiles; row 9-02: a second page under it */
    CHECK_EQ_INT(BLOCKTEX_HEIGHT, 512);
    CHECK_EQ_INT(BLOCKTEX_PER_ROW, 16);
    CHECK_EQ_INT(TILE_COUNT > TILE_WATER_FLOW, 1); /* shp-: more tiles come after these */
    CHECK_EQ_INT(TILE_WATER_FLOW + 1, 138); /* 27 after row 4-05, 21 more for row 4-03, the apple (5-04), 4 cracks (5-05), the stick (5-06), 6 tools (5-08), 3 table, 3 chest, 3 furnace and charcoal (5-09), glass, the ladder, door low/top/icon, bed foot/head/side/icon (5-10), pig skin/face/snout/leg (6-01), raw pork (6-01d), cooked pork (6-01e), cow skin/face/leg/horn and raw/cooked beef (6-01f), sheep wool/face/leg and raw/cooked mutton (6-01g), chicken feather/face/beak/wattle and raw/cooked chicken (6-01h), ghoul skin/face/cloth and crawler shell/face/leg (6-02), farmland, wheat in 4 stages, seeds, wheat, bread and 2 hoes (6-03), rail, rail corner, boat, minecart and cart side (6-06), the sign's board and 10 of letters (7-10), 3 skin tiles (7-08), flowing water (overnight 11-30: water) */
    CHECK_EQ_INT(TILE_COUNT >= 138 + 1 + 9 + 10 + 45, 1); /* blk-: 45 (blk.h); shp-: the trapdoor; cav- group: 4 ores, lava and 5 items; sto-: the barrel's 2, the enchanting table's 2, the rod, string, 2 fish and the bobber; 27 after row 4-05, 21 more for row 4-03, the apple (5-04), 4 cracks (5-05), the stick (5-06), 6 tools (5-08), 3 table, 3 chest, 3 furnace and charcoal (5-09), glass, the ladder, door low/top/icon, bed foot/head/side/icon (5-10), pig skin/face/snout/leg (6-01), raw pork (6-01d), cooked pork (6-01e), cow skin/face/leg/horn and raw/cooked beef (6-01f), sheep wool/face/leg and raw/cooked mutton (6-01g), chicken feather/face/beak/wattle and raw/cooked chicken (6-01h), ghoul skin/face/cloth and crawler shell/face/leg (6-02), farmland, wheat in 4 stages, seeds, wheat, bread and 2 hoes (6-03), rail, rail corner, boat, minecart and cart side (6-06), the sign's board and 10 of letters (7-10), 3 skin tiles (7-08), flowing water (overnight 11-30: water) */
    for (t = TILE_SNOW; t < TILE_COUNT; t++) {
        int x, y, check = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                check += texel(t, x, y) == 0xFF00FFFFu;
        CHECK_EQ_INT(check, 0);
    }
    check_tile_all(TILE_SNOW, is_snow, "snow");
    check_tile_all(TILE_ICE, is_ice, "ice");
    check_tile_all(TILE_RED_SAND, is_red_sand, "red sand");
    check_tile_all(TILE_GRAVEL, is_gravel, "gravel grey");
    check_tile_all(TILE_SANDSTONE_TOP, is_sand_stone, "sandstone");
    check_tile_all(TILE_SANDSTONE_SIDE, is_sand_stone, "sandstone");
    check_tile_all(TILE_TERRACOTTA, is_warm, "warm");
    check_tile_all(TILE_TERRACOTTA_WHITE, is_warm, "warm");
    check_tile_all(TILE_TERRACOTTA_YELLOW, is_warm, "warm");
    check_tile_all(TILE_TERRACOTTA_RED, is_warm, "warm");
    check_tile_all(TILE_TERRACOTTA_BROWN, is_warm, "warm");
    /* The snowy grass side is white at the top and dirt below. */
    CHECK_EQ_INT(is_snow(texel(TILE_SNOWY_GRASS_SIDE, 3, 0)), 1);
    CHECK_EQ_INT(is_brown(texel(TILE_SNOWY_GRASS_SIDE, 3, 15)), 1);
    /* The grass top is light enough for every biome tint to only darken. */
    CHECK_EQ_INT(green(texel(TILE_GRASS_TOP, 4, 4)) > 160, 1);
    /* The grass side is never tinted, so its fringe is the green of a
     * plains-tinted top (about 150), not the light untinted top. */
    {
        int x, side = 0, top = 0;

        for (x = 0; x < BLOCKTEX_TILE; x++) {
            side += green(texel(TILE_GRASS_SIDE, x, 0));
            top += green(texel(TILE_GRASS_TOP, x, 0));
        }
        CHECK_NEAR((double)side / BLOCKTEX_TILE, (double)top / BLOCKTEX_TILE * 150.0 / 178.0, 4.0);
    }
}
