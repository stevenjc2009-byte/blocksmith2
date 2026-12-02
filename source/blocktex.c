#include "blocktex_internal.h"
#include "skin.h"
#include "mine.h"
#include "water_anim.h"

/* Grass round the colour (r, g, b), with lighter and darker blades. */
static uint32_t grass_blades(int x, int y, int r, int g, int b)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 1);
    int d = wobble(h, 16);

    if ((h >> 12) % 7 == 0)
        d -= 22; /* a darker blade */
    return rgb(r + d * 6 / 10, g + d, b + d * 4 / 10);
}

/* Grass seen from above: light green. Light on purpose: the mesh multiplies
 * it by the biome's tint (biome.h), which can only darken a colour, and the
 * plains tint brings it back to the green it was before row 4-02 (about
 * 88, 150, 50). */
static uint32_t grass_texel(int x, int y)
{
    return grass_blades(x, y, 118, 178, 84);
}

/* Dirt: brown with darker crumbs and the odd pale pebble. */
static uint32_t dirt_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 2);
    int d = wobble(h, 12);

    if ((h >> 12) % 9 == 0)
        d -= 26; /* crumb */
    else if ((h >> 12) % 13 == 1)
        return rgb(152 + d / 2, 122 + d / 2, 96 + d / 2); /* pebble */
    return rgb(132 + d, 94 + d * 8 / 10, 64 + d * 6 / 10);
}

/* Stone: grey, with darker patches a few texels across. */
static uint32_t stone_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 3);
    uint32_t patch = hash3((uint32_t)(x / 4), (uint32_t)(y / 3), 4);
    int v = 124 + wobble(h, 12);

    if (patch % 4 == 0)
        v -= 22;
    return rgb(v, v, v + 2);
}

/* Grass side: dirt with a ragged strip of grass hanging from the top edge. */
static uint32_t grass_side_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, 0, 5);
    int depth = 2 + (int)(h % 3);   /* 2..4 texels of grass */

    if ((h >> 8) % 5 == 0)
        depth += 2;                 /* a longer tuft now and then */
    /* The side is not tinted (that would darken its dirt too), so its
     * fringe keeps the plains green the grass always had. */
    return y < depth ? grass_blades(x, y, 88, 150, 50) : dirt_texel(x, y + 7);
}

/* How far a texel is from the tile's nearest edge: 0 .. 7. */
static int edge_distance(int x, int y)
{
    int a = x < BLOCKTEX_TILE - 1 - x ? x : BLOCKTEX_TILE - 1 - x;
    int b = y < BLOCKTEX_TILE - 1 - y ? y : BLOCKTEX_TILE - 1 - y;

    return a < b ? a : b;
}

/* The sun: a pale yellow-white middle in a warmer ring and a gold rim. */
static uint32_t sun_texel(int x, int y)
{
    int e = edge_distance(x, y);
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 6), 5);

    if (e < 2)
        return rgb(255, 214 + d, 90 + d);
    if (e < 5)
        return rgb(255, 240 + d, 170 + d);
    return rgb(255, 250 + d, 222 + d);
}

/* The moon: pale blue-grey with four darker craters (middle x, y and the
 * square of the radius), each with a lighter rim. */
static uint32_t moon_texel(int x, int y)
{
    static const int k_craters[4][3] = { { 5, 5, 5 }, { 11, 9, 6 }, { 5, 12, 2 }, { 12, 3, 1 } };
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 7), 4);
    int i, rim = 0;

    for (i = 0; i < 4; i++) {
        int dx = x - k_craters[i][0], dy = y - k_craters[i][1];

        if (dx * dx + dy * dy <= k_craters[i][2])
            return rgb(160 + d, 168 + d, 184 + d);
        if (dx * dx + dy * dy <= k_craters[i][2] + 3)
            rim = 1;
    }
    return rim ? rgb(194 + d, 200 + d, 212 + d) : rgb(214 + d, 220 + d, 232 + d);
}

/* The torch (row 3-03): a stick two texels wide in columns 7 and 8, rows 6
 * to 15 (BLOCKTEX_TORCH_*): a yellow-white flame (rows 6 and 7), an orange
 * ember (row 8) and brown wood with a little grain (rows 9 to 15). The rest
 * is the hotbar's empty-slot grey, so the torch's icon is a torch standing
 * in a slot; the torch in the world only shows the stick. */
static uint32_t torch_texel(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 8), 6);

    if (x < BLOCKTEX_TORCH_X0 || x >= BLOCKTEX_TORCH_X1 || y < BLOCKTEX_TORCH_Y0)
        return rgb(60, 60, 60);
    if (y == BLOCKTEX_TORCH_Y0)
        return rgb(255, 244, 170 + d);
    if (y < BLOCKTEX_TORCH_FLAME_Y1)
        return rgb(255, 204 + d, 64);
    if (y == BLOCKTEX_TORCH_FLAME_Y1)
        return rgb(240, 128 + d, 36);
    return rgb(124 + d, 86 + d, 48 + d / 2);
}

/* The clouds (row 3-04): plain white; their faces are shaded by brightness. */
static uint32_t cloud_texel(int x, int y)
{
    (void)x;
    (void)y;
    return rgb(255, 255, 255);
}

/* Sand (row 4-01): pale yellow, with darker grains and the odd bright
 * one. */
static uint32_t sand_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 9);
    int d = wobble(h, 7);

    if ((h >> 12) % 8 == 0)
        return rgb(192 + d, 176 + d, 128 + d); /* a darker grain */
    if ((h >> 12) % 11 == 1)
        return rgb(236 + d, 228 + d, 192 + d); /* a bright one */
    return rgb(219 + d, 207 + d, 163 + d);
}

/* Snow: white with pale blue-grey shading and the odd bluer speck. */
static uint32_t snow_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 11);
    int d = wobble(h, 5);

    if ((h >> 12) % 9 == 0)
        return rgb(212 + d, 224 + d, 240 + d / 2);
    return rgb(244 + d, 248 + d, 252);
}

/* Snowy grass side: dirt with a ragged fringe of snow along the top. */
static uint32_t snowy_side_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, 0, 12);
    int depth = 3 + (int)(h % 3);

    if ((h >> 8) % 4 == 0)
        depth += 2;
    return y < depth ? snow_texel(x, y) : dirt_texel(x, y + 7);
}

/* Ice: pale blue, with lighter streaks running one way and faint cracks.
 * It is see-through like glass (block_opaque()): only the streaks and
 * the cracks are solid, and between them the texels have alpha 0 (the alpha
 * test drops them) in the same blue. No frame round the edge: a frozen sea
 * would show a line at every block. The streaks are short, eight to a tile,
 * spread evenly and wrapping at its sides: none runs on into a long line. */
static uint32_t ice_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 13);
    int d = wobble(h, 5);
    uint32_t line = (uint32_t)(x + y) & 15u;
    int at = (int)((uint32_t)x - line / 2 * 7) & 15; /* along the line, from its streak's start: spread evenly */
    int streak = (line & 1u) == 0 && at < 4 + (int)(hash3(line, 0, 14) % 3) ? 18 : 0;
    int crack = (h >> 12) % 17 == 0;
    uint32_t c;

    if (crack)
        d -= 18;
    c = rgb(150 + d + streak, 196 + d + streak * 3 / 4, 238 + d / 2 + streak / 3);
    if (streak || crack)
        return c;
    return c & 0xFFFFFF00u;
}

/* Sandstone: sand-coloured. The top is smooth; the side has layers. */
static uint32_t sandstone_top_texel(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 14), 4);

    return rgb(214 + d, 198 + d, 148 + d);
}

static uint32_t sandstone_side_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 15);
    int d = wobble(h, 4);

    if (y == 3 || y == 9 || y == 10)
        d -= 22; /* a groove between layers */
    else if (y == 2 || y == 8)
        d += 8;
    return rgb(212 + d, 195 + d, 144 + d);
}

static uint32_t red_sand_texel(int x, int y)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 16);
    int d = wobble(h, 7);

    if ((h >> 12) % 8 == 0)
        return rgb(160 + d, 78 + d, 32 + d); /* a darker grain */
    if ((h >> 12) % 11 == 1)
        return rgb(212 + d, 128 + d, 62 + d);
    return rgb(190 + d, 102 + d, 44 + d);
}

/* Terracotta: a flat colour (r, g, b) with a faint grain; id keeps each
 * colour's grain different. */
static uint32_t terracotta_texel(int x, int y, int r, int g, int b, uint32_t id)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, id);
    int d = wobble(h, 4);

    if ((h >> 12) % 10 == 0)
        d -= 6;
    return rgb(r + d, g + d * 8 / 10, b + d * 7 / 10);
}

/* Gravel: grey and brown stones two or three texels across. */
static uint32_t gravel_texel(int x, int y)
{
    uint32_t stone = hash3((uint32_t)(x + y / 3) / 3, (uint32_t)(y + x / 4) / 3, 17);
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 18);
    int v = 110 + (int)(stone % 56) - 28 + wobble(h, 7);

    if (stone % 5 == 0)
        return rgb(v + 14, v + 4, v - 12); /* a brownish stone */
    return rgb(v, v, v + 2);
}

/* Row 5-05: the cracks on a block being mined (mine.h), stage 0 to 3, each
 * with the lines of the stages before it and more: dark lines about a
 * texel wide spreading from the middle, see-through between (alpha 0, as
 * a plant's, so the block shows). */
static const signed char k_crack[][5] = { /* stage, x0, y0, x1, y1 (texel corners) */
    { 0, 8, 8, 4, 5 },  { 0, 8, 8, 12, 11 }, { 0, 8, 8, 9, 4 },
    { 1, 4, 5, 1, 3 },  { 1, 12, 11, 15, 14 }, { 1, 9, 4, 12, 1 }, { 1, 8, 8, 4, 12 },
    { 2, 1, 3, 0, 7 },  { 2, 4, 12, 1, 14 }, { 2, 4, 5, 5, 0 }, { 2, 12, 11, 15, 7 },
    { 2, 9, 4, 7, 1 },
    { 3, 4, 12, 6, 16 }, { 3, 15, 7, 16, 4 }, { 3, 12, 1, 14, 0 }, { 3, 15, 14, 12, 16 },
    { 3, 1, 14, 0, 10 }, { 3, 8, 8, 11, 7 }, { 3, 11, 7, 13, 5 },
};

static uint32_t crack_texel(int stage, int x, int y)
{
    float px = (float)x + 0.5f, py = (float)y + 0.5f;
    unsigned i;

    for (i = 0; i < sizeof k_crack / sizeof k_crack[0]; i++) {
        const signed char *s = k_crack[i];
        float ax = s[1], ay = s[2], dx = (float)(s[3] - s[1]), dy = (float)(s[4] - s[2]);
        float t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy), ex, ey;

        if (s[0] > stage)
            continue;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        ex = ax + t * dx - px;
        ey = ay + t * dy - py;
        if (ex * ex + ey * ey <= 0.55f * 0.55f) {
            int d = wobble(hash3((uint32_t)x, (uint32_t)y, 90), 12);

            return rgb(40 + d, 36 + d, 34 + d);
        }
    }
    return 0u; /* see-through */
}

/* A loud check for tiles nothing uses yet. */
static uint32_t missing_texel(int x, int y)
{
    return ((x / 8) + (y / 8)) % 2 ? 0x000000FFu : 0xFF00FFFFu;
}

static uint32_t tile_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_GRASS_TOP:  return grass_texel(x, y);
    case TILE_GRASS_SIDE: return grass_side_texel(x, y);
    case TILE_DIRT:       return dirt_texel(x, y);
    case TILE_STONE:      return stone_texel(x, y);
    case TILE_SUN:        return sun_texel(x, y);
    case TILE_MOON:       return moon_texel(x, y);
    case TILE_TORCH:      return torch_texel(x, y);
    case TILE_CLOUD:      return cloud_texel(x, y);
    case TILE_SAND:       return sand_texel(x, y);
    case TILE_WATER:      return blocktex_water_still_texel(0, x, y); /* overnight 11-30: water */
    case TILE_WATER_FLOW: return blocktex_water_flow_texel(0, x, y);
    case TILE_SNOW:       return snow_texel(x, y);
    case TILE_SNOWY_GRASS_SIDE: return snowy_side_texel(x, y);
    case TILE_ICE:        return ice_texel(x, y);
    case TILE_SANDSTONE_TOP:  return sandstone_top_texel(x, y);
    case TILE_SANDSTONE_SIDE: return sandstone_side_texel(x, y);
    case TILE_RED_SAND:   return red_sand_texel(x, y);
    case TILE_TERRACOTTA: return terracotta_texel(x, y, 152, 94, 67, 19);
    case TILE_TERRACOTTA_WHITE:  return terracotta_texel(x, y, 209, 178, 161, 20);
    case TILE_TERRACOTTA_YELLOW: return terracotta_texel(x, y, 186, 133, 36, 21);
    case TILE_TERRACOTTA_RED:    return terracotta_texel(x, y, 143, 61, 46, 22);
    case TILE_TERRACOTTA_BROWN:  return terracotta_texel(x, y, 77, 51, 36, 23);
    case TILE_GRAVEL:     return gravel_texel(x, y);
    case TILE_PLANKS:     return blocktex_planks_texel(x, y);
    case TILE_LOG_SIDE:   return blocktex_log_side_texel(x, y);
    case TILE_LOG_TOP:    return blocktex_log_top_texel(x, y);
    case TILE_COBBLE:     return blocktex_cobble_texel(x, y);
    case TILE_MOSSY_COBBLE: return blocktex_mossy_cobble_texel(x, y);
    default:
        if (tile >= TILE_CRACK_0 && tile < TILE_CRACK_0 + MINE_STAGES)
            return crack_texel(tile - TILE_CRACK_0, x, y);
        if (tile >= TILE_BIRCH_LOG_SIDE && tile <= TILE_APPLE)
            return blocktex_tree_texel(tile, x, y);
        if ((tile >= TILE_STICK && tile <= TILE_STONE_SHOVEL) || tile == TILE_CHARCOAL ||
            tile == TILE_WOOD_HOE || tile == TILE_STONE_HOE) /* the hoes: row 6-03 */
            return blocktex_item_texel(tile, x, y);
        if (tile >= TILE_TABLE_TOP && tile <= TILE_FURNACE_FRONT)
            return blocktex_box_texel(tile, x, y);
        if (tile >= TILE_GLASS && tile <= TILE_BED_ICON)
            return blocktex_house_texel(tile, x, y);
        if (tile >= TILE_PIG_SKIN && tile < TILE_RAW_PORK) /* the animals' tiles */
            return blocktex_animal_texel(tile, x, y);
        if (tile >= TILE_RAW_PORK && tile <= TILE_COOKED_CHICKEN)
            return blocktex_food_texel(tile, x, y);
        if (tile >= TILE_GHOUL_SKIN && tile <= TILE_CRAWLER_LEG) /* row 6-02 */
            return blocktex_monster_texel(tile, x, y);
        if (tile >= TILE_FARMLAND && tile <= TILE_BREAD) /* row 6-03 */
            return blocktex_farm_texel(tile, x, y);
        if (tile >= TILE_RAIL && tile <= TILE_CART_SIDE) /* row 6-06 */
            return blocktex_ride_texel(tile, x, y);
        if (tile >= TILE_SIGN && tile <= TILE_GLYPHS_END) /* row 7-10 */
            return blocktex_sign_texel(tile, x, y);
        if (tile >= TILE_BARREL_SIDE && tile <= TILE_BOBBER) /* sto- */
            return blocktex_sto_texel(tile, x, y);
        if (tile >= TILE_COAL_ORE && tile <= TILE_IRON_PICKAXE) /* cav- group */
            return blocktex_ore_texel(tile, x, y);
        if (tile >= TILE_SKIN_HEAD && tile <= TILE_SKIN_LIMBS) /* row 7-08 */
            return skin_texel(&skin_default, tile, x, y);
        if (tile == TILE_TRAPDOOR) /* shp- */
            return blocktex_shape_texel(tile, x, y);
        if (tile >= TILE_EMPTY_BUCKET && tile <= TILE_LAVA_BUCKET) /* bkt- group */
            return blocktex_bucket_texel(tile, x, y);
        if (tile >= TILE_BIRCH_PLANKS && tile <= TILE_LANTERN) /* the blk- group */
            return blocktex_blk_texel(tile, x, y);
        if (tile >= TILE_ITM_FIRST && tile < TILE_ITM_END) /* itm- group */
            return blocktex_itm_texel(tile, x, y);
        if (tile >= TILE_DYE_FIRST && tile < TILE_DYE_END) /* dye- group */
            return blocktex_dye_texel(tile, x, y);
        return missing_texel(x, y);
    }
}

void blocktex_build(uint32_t *atlas)
{
    int x, y;

    for (y = 0; y < BLOCKTEX_HEIGHT; y++)
        for (x = 0; x < BLOCKTEX_SIZE; x++) {
            int tile = (y / BLOCKTEX_TILE) * BLOCKTEX_PER_ROW + x / BLOCKTEX_TILE;

            if (tile >= TILE_SPARE_FIRST) /* page 2's groups, or the slate square (blocktex_spare.c) */
                atlas[y * BLOCKTEX_SIZE + x] = blocktex_spare_texel(tile, x % BLOCKTEX_TILE, y % BLOCKTEX_TILE);
            else if (!blocktex_sky_texel(x, y, &atlas[y * BLOCKTEX_SIZE + x])) /* overnight 11-30 */
                atlas[y * BLOCKTEX_SIZE + x] =
                    tile_texel(tile, x % BLOCKTEX_TILE, y % BLOCKTEX_TILE);
        }
}

void blocktex_sub_uv(int tile, int x0, int y0, int x1, int y1, float uv[4])
{
    const float texel = 1.0f / BLOCKTEX_SIZE;
    const float texel_v = 1.0f / BLOCKTEX_HEIGHT;
    int left = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int top = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE; /* texels from the top */

    uv[0] = (left + x0) * texel + BLOCKTEX_INSET;
    uv[2] = (left + x1) * texel - BLOCKTEX_INSET;
    uv[3] = 1.0f - (top + y0) * texel_v - BLOCKTEX_INSET_V;
    uv[1] = 1.0f - (top + y1) * texel_v + BLOCKTEX_INSET_V;
}

void blocktex_tile_uv(int tile, float uv[4])
{
    blocktex_sub_uv(tile, 0, 0, BLOCKTEX_TILE, BLOCKTEX_TILE, uv);
}
