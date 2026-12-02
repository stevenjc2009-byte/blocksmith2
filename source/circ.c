#include "circ.h"

#include "sfx.h"
#include "tool.h"

/* circ-: the circuit group's looks and table (circ.h). Break times are
 * Minecraft's hardness times 1.5 seconds by hand, as mine.c's. */
typedef struct {
    float mine;           /* seconds by hand */
    signed char tool;     /* TOOL_* */
    signed char needs;    /* drops only to that tool */
    signed char sfx;      /* SFX_STONE, SFX_WOOD or SFX_SOFT */
    unsigned char rgb[3]; /* on the map */
} CircLook;

#define K(b) [(b) - BLOCK_CIRC_FIRST]

static const CircLook k_look[BLOCK_CIRC_LAST - BLOCK_CIRC_FIRST + 1] = {
    K(BLOCK_RED_ORE) = { 4.5f, TOOL_PICKAXE, 1, SFX_STONE, { 140, 70, 70 } },
    K(BLOCK_RED_DUST) = { 0.0f, TOOL_NONE, 0, SFX_SOFT, { 170, 20, 20 } },
    K(BLOCK_RED_TORCH) = { 0.0f, TOOL_NONE, 0, SFX_WOOD, { 190, 30, 20 } },
    K(BLOCK_LEVER) = { 0.75f, TOOL_NONE, 0, SFX_WOOD, { 120, 110, 100 } },
    K(BLOCK_BUTTON) = { 0.75f, TOOL_NONE, 0, SFX_STONE, { 125, 125, 125 } },
    K(BLOCK_LAMP) = { 0.45f, TOOL_NONE, 0, SFX_STONE, { 120, 80, 50 } },
    K(BLOCK_LAMP_LIT) = { 0.45f, TOOL_NONE, 0, SFX_STONE, { 240, 200, 120 } },
    K(BLOCK_REPEATER) = { 0.0f, TOOL_NONE, 0, SFX_STONE, { 160, 150, 150 } },
};

#undef K

static const CircLook *look(int block)
{
    return &k_look[block - BLOCK_CIRC_FIRST];
}

int circ_face_tile(int block, int face)
{
    if (!block_is_circ(block) || face < 0 || face >= FACE_COUNT)
        return -1;
    switch (block) {
    case BLOCK_RED_ORE:   return TILE_RED_ORE;
    case BLOCK_RED_DUST:  return TILE_RED_DUST;
    case BLOCK_RED_TORCH: return face == FACE_POS_Y ? TILE_RED_DUST : TILE_RED_TORCH; /* its head's top */
    case BLOCK_LEVER:     return face == FACE_POS_Y || face == FACE_NEG_Y ? TILE_COBBLE : TILE_LEVER;
    case BLOCK_BUTTON:    return TILE_STONE;
    case BLOCK_LAMP:      return TILE_LAMP;
    case BLOCK_LAMP_LIT:  return TILE_LAMP_LIT;
    default:              return face == FACE_POS_Y ? TILE_REPEATER : face == FACE_NEG_Y ? TILE_SMOOTH_STONE : TILE_REPEATER_SIDE;
    }
}

float circ_mine_time(int block)
{
    return block_is_circ(block) ? look(block)->mine : -1.0f;
}

int circ_tool(int block)
{
    return block_is_circ(block) ? look(block)->tool : TOOL_NONE;
}

bool circ_tool_needed(int block)
{
    return block_is_circ(block) && look(block)->needs;
}

int circ_sfx(int block)
{
    return block_is_circ(block) ? look(block)->sfx : SFX_STONE;
}

void circ_map_rgb(int block, int rgb[3])
{
    int i;

    for (i = 0; i < 3; i++)
        rgb[i] = block_is_circ(block) ? look(block)->rgb[i] : 150;
}

int circ_ore_drops(uint32_t seed, int x, int y, int z)
{
    uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
                 (uint32_t)z * 0x27D4EB2Fu ^ 0xC12Cu;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    return 4 + (int)(h % 2);
}

#define SIDE(f) (1 << (f))
#define XS (SIDE(FACE_POS_X) | SIDE(FACE_NEG_X))
#define ZS (SIDE(FACE_POS_Z) | SIDE(FACE_NEG_Z))

int circ_links(int block, const int nb[6])
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int links = 0, i;

    if (block != BLOCK_RED_DUST)
        return 0;
    for (i = 0; i < 4; i++)
        if (block_is_circ_part(nb[k_sides[i]]))
            links |= SIDE(k_sides[i]);
    return links;
}

/* Dust: a bar along x and one along z, each out to the sides it runs to. A
 * lone dot is a cross; a line ending here runs on through. */
int circ_dust_dirs(int links)
{
    links &= XS | ZS;
    if (links == 0)
        return XS | ZS;
    if (!(links & ZS) || !(links & XS)) /* a straight line: through both sides */
        links |= links & XS ? XS : ZS;
    return links;
}

static int dust(int links, ShapeBox *out)
{
    int n = 0;

    links = circ_dust_dirs(links);
    if (links & XS)
        shape_box16(&out[n++], 0, links & SIDE(FACE_NEG_X) ? 0 : 5, 0, 5,
                    links & SIDE(FACE_POS_X) ? 16 : 11, 1, 11);
    if (links & ZS)
        shape_box16(&out[n++], 0, 5, 0, links & SIDE(FACE_NEG_Z) ? 0 : 5, 11, 1,
                    links & SIDE(FACE_POS_Z) ? 16 : 11);
    return n;
}

int circ_boxes(int block, int state, int links, bool item, ShapeBox *out)
{
    int k = item ? 0 : state & SHAPE_TURN, on = (state & CIRC_ON) != 0, x0;

    switch (block) {
    case BLOCK_RED_DUST:
        return dust(item ? XS | ZS : links, out);
    case BLOCK_RED_TORCH: /* a stick and its head */
        shape_box16(&out[0], 0, 7, 0, 7, 9, 10, 9);
        shape_box16(&out[1], 0, 6, 9, 6, 10, 12, 10);
        return 2;
    case BLOCK_LEVER: /* a base, its handle thrown to the front when on */
        shape_box16(&out[0], k, 4, 0, 5, 12, 3, 11);
        shape_box16(&out[1], k, on ? 9 : 5, 3, 7, on ? 11 : 7, 11, 9);
        return 2;
    case BLOCK_BUTTON: /* pressed in half way */
        shape_box16(&out[0], k, 5, 0, 6, 11, on && !item ? 1 : 2, 10);
        return 1;
    case BLOCK_REPEATER: /* a slab, a torch at the back, one further out the longer the delay */
        x0 = 7 - 2 * (circ_delay(item ? 0 : state) - 1);
        shape_box16(&out[0], k, 0, 0, 0, 16, 2, 16);
        shape_box16(&out[1], k, 11, 2, 7, 13, 7, 9);
        shape_box16(&out[2], k, x0, 2, 7, x0 + 2, 6, 9);
        return 3;
    default:
        return 0;
    }
}

float circ_tint(int block, int state)
{
    float f = 1.0f;

    if (block == BLOCK_RED_DUST) /* dark red with none, bright at full */
        f = 0.4f + 0.6f * (float)(state > CIRC_POWER_MAX ? CIRC_POWER_MAX : state) / CIRC_POWER_MAX;
    else if (block == BLOCK_RED_TORCH && (state & CIRC_ON)) /* out */
        f = 0.45f;
    else if (block == BLOCK_REPEATER && !(state & CIRC_ON))
        f = 0.8f;
    return f;
}

int circ_place_state(int block, int turn)
{
    return block == BLOCK_LEVER || block == BLOCK_REPEATER ? turn & SHAPE_TURN : 0;
}

bool circ_icon_texel(int block, int x, int y)
{
    switch (block) {
    case BLOCK_RED_DUST:
        return (x >= 5 && x <= 10) || (y >= 5 && y <= 10);
    case BLOCK_RED_TORCH:
        return (x >= 6 && x <= 9 && y >= 2 && y <= 5) || (x >= 7 && x <= 8 && y >= 2);
    case BLOCK_LEVER:
        return y >= 11 || (x >= 7 && x <= 8 && y >= 2);
    case BLOCK_BUTTON:
        return x >= 4 && x <= 11 && y >= 9 && y <= 14;
    case BLOCK_REPEATER:
        return y >= 14 || (y >= 7 && ((x >= 3 && x <= 4) || (x >= 11 && x <= 12)));
    default:
        return true;
    }
}
