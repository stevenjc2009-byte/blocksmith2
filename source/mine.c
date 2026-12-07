#include "mine.h"

#include "blk.h"
#include "more_blk.h"
#include "build_blk.h"
#include "under_blk.h"
#include "block.h"
#include "blocktex.h"
#include "circ.h"
#include "shape.h"
#include "tool.h"

float mine_time(int block)
{
    if (block <= BLOCK_AIR || block >= BLOCK_COUNT || block_is_water(block) ||
        block_is_lava(block)) /* cav- group: lava, like water, is never dug (fxi-: any) */
        return -1.0f;
    if (block == BLOCK_TORCH || block_is_plant(block))
        return 0.0f;
    if (block_is_door(block)) /* row 5-10 */
        return 4.5f; /* 3 */
    if (block_is_bed(block))
        return 0.3f; /* 0.2 */
    if (block_is_rail(block)) /* row 6-06 */
        return 1.05f; /* 0.7 */
    if (block_is_circ(block)) /* circ- group: its table (circ.c) */
        return circ_mine_time(block);
    if (shape_kind(block) != SHAPE_NONE && shape_base(block) != block) /* shp-: as long as what it is cut from (BUILD-4: not a banner, a frame: their own) */
        return mine_time(shape_base(block));
    if (blk_is(block)) /* the blk- group: its table (blk.c) */
        return blk_mine_time(block);
    if (und_is(block)) /* und- group: its table (under_blk.c) */
        return und_mine_time(block);
    if (mor_is(block)) /* the v0.4.0 blocks: their table (more_blk.c) */
        return mor_mine_time(block);
    if (bld_is(block)) /* BUILD-5 and on: their table (build_blk.c) */
        return bld_mine_time(block);
    switch (block) { /* Minecraft's hardness, times 1.5 seconds by hand */
    case BLOCK_COBWEB: /* itm-: 4, times 5 by hand; a sword is quick (swd-: mine_time_with()) */
        return 20.0f;
    case BLOCK_SNOW:
        return 0.3f; /* 0.2 */
    case BLOCK_OAK_LEAVES:
    case BLOCK_BIRCH_LEAVES:
    case BLOCK_SPRUCE_LEAVES:
    case BLOCK_DARK_OAK_LEAVES:
    case BLOCK_JUNGLE_LEAVES:
    case BLOCK_ACACIA_LEAVES:
        return 0.3f; /* 0.2 */
    case BLOCK_GLASS: /* row 5-10 */
        return 0.45f; /* 0.3 */
    case BLOCK_CACTUS:
    case BLOCK_LADDER: /* row 5-10 */
    case BLOCK_LADDER_SOUTH:
    case BLOCK_LADDER_WEST:
    case BLOCK_LADDER_NORTH:
        return 0.6f; /* 0.4 */
    case BLOCK_DIRT:
    case BLOCK_SAND:
    case BLOCK_RED_SAND:
    case BLOCK_ICE:
        return 0.75f; /* 0.5 */
    case BLOCK_GRASS:
    case BLOCK_SNOWY_GRASS:
    case BLOCK_GRAVEL:
        return 0.9f; /* 0.6 */
    case BLOCK_SANDSTONE:
        return 1.2f; /* 0.8 */
    case BLOCK_TERRACOTTA:
    case BLOCK_TERRACOTTA_WHITE:
    case BLOCK_TERRACOTTA_YELLOW:
    case BLOCK_TERRACOTTA_RED:
    case BLOCK_TERRACOTTA_BROWN:
        return 1.875f; /* 1.25 */
    case BLOCK_STONE:
        return 2.25f; /* 1.5 */
    case BLOCK_CRAFTING_TABLE:
    case BLOCK_CHEST:
    case BLOCK_CHEST_SOUTH:
    case BLOCK_CHEST_WEST:
    case BLOCK_CHEST_NORTH:
    case BLOCK_BARREL: /* sto- */
        return 3.75f; /* 2.5 */
    case BLOCK_SIGN: /* row 7-10 */
    case BLOCK_SIGN_SOUTH:
    case BLOCK_SIGN_WEST:
    case BLOCK_SIGN_NORTH:
        return 1.5f; /* 1.0 */
    case BLOCK_FURNACE:
    case BLOCK_FURNACE_SOUTH:
    case BLOCK_FURNACE_WEST:
    case BLOCK_FURNACE_NORTH:
    case BLOCK_ENCHANT_TABLE: /* sto-: as long as a furnace, the longest there is */
        return 5.25f; /* 3.5 */
    case BLOCK_COAL_ORE: /* cav- group */
    case BLOCK_IRON_ORE:
    case BLOCK_GOLD_ORE:
    case BLOCK_DIAMOND_ORE:
    case BLOCK_LAPIS_ORE: /* dye- group */
    case BLOCK_EMERALD_ORE: /* vil- */
        return 4.5f; /* 3 */
    case BLOCK_COCOA: /* dye- group: a pod */
    case BLOCK_COCOA_SOUTH:
    case BLOCK_COCOA_WEST:
    case BLOCK_COCOA_NORTH:
    case BLOCK_COCOA_SMALL:
    case BLOCK_COCOA_SMALL_SOUTH:
    case BLOCK_COCOA_SMALL_WEST:
    case BLOCK_COCOA_SMALL_NORTH:
    case BLOCK_COCOA_MID:
    case BLOCK_COCOA_MID_SOUTH:
    case BLOCK_COCOA_MID_WEST:
    case BLOCK_COCOA_MID_NORTH:
        return 0.3f; /* 0.2 */
    default: /* planks, logs, cobblestone: 2 */
        return 3.0f;
    }
}

float mine_time_with(int block, int tool)
{
    float t = mine_time(block);

    if (t <= 0.0f)
        return t;
    if (tool_sword_web(block, tool)) /* swd-: 4 times 1.5, a sword's 15 times faster */
        return TOOL_SWORD_WEB_TIME;
    if (tool_kind(tool) != TOOL_NONE && tool_kind(tool) == tool_wants(block)) {
        if (!tool_harvests(block, tool)) /* cav- group: a pickaxe too weak for an ore */
            return t / (float)tool_speed(tool) * 10.0f / 3.0f;
        return t / (float)tool_speed(tool);
    }
    if (tool_needed(block))
        return t * 10.0f / 3.0f; /* Minecraft's 1/30 a tick when it may, 1/100 when not */
    return t;
}

void mine_init(Mine *m)
{
    m->active = false;
    m->x = m->y = m->z = 0;
    m->block = 0;
    m->tool = BLOCK_AIR;
    m->done = 0.0f;
    m->gap = 0.0f;
}

bool mine_step(Mine *m, bool held, bool hit, int x, int y, int z, int block, int tool,
               float dt)
{
    float need = mine_time_with(block, tool);

    m->gap = m->gap > dt ? m->gap - dt : 0.0f;
    if (!held || !hit || need < 0.0f) {
        m->active = false;
        m->done = 0.0f;
        return false;
    }
    if (!m->active || m->x != x || m->y != y || m->z != z || m->block != block ||
        m->tool != tool) {
        m->active = true; /* a new block or tool: start from nothing */
        m->x = x;
        m->y = y;
        m->z = z;
        m->block = block;
        m->tool = tool;
        m->done = 0.0f;
    }
    if (m->gap > 0.0f)
        return false;
    m->done += dt;
    if (m->done < need)
        return false;
    m->active = false;
    m->done = 0.0f;
    m->gap = MINE_GAP;
    return true;
}

int mine_stage(const Mine *m)
{
    float need;
    int s;

    if (!m->active || m->done <= 0.0f) /* not dug yet: in the gap after a break */
        return -1;
    need = mine_time_with(m->block, m->tool);
    if (need <= 0.0f)
        return -1;
    s = (int)(m->done / need * MINE_STAGES);
    return s < 0 ? 0 : s >= MINE_STAGES ? MINE_STAGES - 1 : s;
}

int mine_crack_build(const Mine *m, float t, MeshVertex out[MESH_BLOCK_VERTS])
{
    const float k = 1.0f + 2.0f * MINE_CRACK_GROW;
    int stage = mine_stage(m), face, i;

    if (stage < 0)
        return 0;
    for (face = 0; face < FACE_COUNT; face++)
        mesh_face(out + face * MESH_FACE_VERTS, 0.0f, 0.0f, 0.0f, face, TILE_CRACK_0 + stage);
    for (i = 0; i < MESH_BLOCK_VERTS; i++) { /* grown round the block's middle */
        out[i].x = (float)m->x + 0.5f + (out[i].x - 0.5f) * k;
        out[i].y = (float)m->y + 0.5f + (out[i].y - 0.5f) * k;
        out[i].z = (float)m->z + 0.5f + (out[i].z - 0.5f) * k;
        out[i].t = t;
    }
    return MESH_BLOCK_VERTS;
}
