#include "loot.h"

#include "block.h"
#include "chunk_state.h"
#include "item.h"
#include "shape_world.h"

/* WORLD-4, WORLD-2: made chests and what is in them (loot.h). */

typedef struct {
    int id, lo, hi; /* lo to hi of it ... */
    int odds;       /* ... in one chest in this many (1: every one) */
} LootLine;

#define LINES 8
static const LootLine k_tables[LOOT_TABLES][LINES] = {
    { /* LOOT_UNDER: a lava lake's chest in the underworld */
      { ITEM_GOLD_INGOT, 2, 6, 1 },
      { ITEM_GOLD_NUGGET, 4, 12, 2 },
      { ITEM_DIAMOND, 1, 3, 2 },
      { BLOCK_OBSIDIAN, 2, 4, 2 },
      { ITEM_EMERALD, 1, 3, 3 },
      { ITEM_GOLDEN_APPLE, 1, 1, 3 },
      { ITEM_POTION_HEAL, 1, 1, 3 },
      { ITEM_ARROW, 4, 12, 2 } },
    { /* LOOT_DUNGEON: a stone room's */
      { ITEM_BONE, 2, 6, 1 },
      { ITEM_STRING, 1, 4, 2 },
      { ITEM_SADDLE, 1, 1, 3 }, /* WORLD-5: the horse's, as Minecraft's dungeons */
      { ITEM_IRON_INGOT, 1, 4, 2 },
      { ITEM_GOLD_INGOT, 1, 3, 3 },
      { ITEM_DIAMOND, 1, 1, 6 },
      { ITEM_GOLDEN_APPLE, 1, 1, 5 },
      { ITEM_ARROW, 4, 10, 2 } },
    { /* LOOT_MINE: a mineshaft's */
      { ITEM_COAL, 3, 9, 1 },
      { ITEM_IRON_INGOT, 1, 4, 2 },
      { ITEM_GOLD_NUGGET, 2, 8, 2 },
      { ITEM_BREAD, 1, 3, 2 },
      { BLOCK_TORCH, 4, 12, 2 },
      { BLOCK_RAIL, 4, 12, 2 },
      { ITEM_LAPIS_LAZULI, 2, 6, 3 },
      { ITEM_DIAMOND, 1, 2, 6 } },
};

static uint32_t step(uint32_t h)
{
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

bool loot_put(Chunk *c, int x, int y, int z, int block, int table)
{
    int was = chunk_get(c, x, y, z);

    if (!block_is_chest(block) || table < 0 || table >= LOOT_TABLES)
        return false;
    chunk_set(c, x, y, z, block);
    if (chunk_get(c, x, y, z) != block)
        return false; /* outside the chunk */
    if (chunk_state_set(c, x, y, z, LOOT_MARK | table))
        return true;
    chunk_set(c, x, y, z, was); /* no room for the mark: no chest, rather than an empty one */
    return false;
}

void loot_fill(Box *b, int table, uint32_t seed, int x, int y, int z)
{
    uint32_t h = step(seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
                      (uint32_t)z * 0x27D4EB2Fu ^ (uint32_t)table * 0x165667B1u);
    int i, s;
    bool any = false;

    for (s = 0; s < BOX_SLOTS; s++) {
        b->block[s] = BLOCK_AIR;
        b->count[s] = 0;
    }
    b->burn = b->burn_max = b->cook = 0;
    if (table < 0 || table >= LOOT_TABLES)
        return;
    for (i = 0; i < LINES; i++) {
        const LootLine *l = &k_tables[table][i];

        h = step(h + (uint32_t)i);
        if (h % (uint32_t)l->odds != 0u && (any || i < LINES - 1))
            continue;
        for (s = (int)((h >> 8) % BOX_SLOTS); b->block[s] != BLOCK_AIR; s = (s + 1) % BOX_SLOTS)
            ;
        b->block[s] = l->id;
        b->count[s] = l->lo + (int)((h >> 16) % (uint32_t)(l->hi - l->lo + 1));
        any = true;
    }
}

bool loot_take(World *w, int x, int y, int z)
{
    int block = world_get(w, x, y, z), state = world_shape_state(w, x, y, z);
    Box *b;

    if (!block_is_chest(block) || !loot_marked(state) || box_at(&w->boxes, x, y, z) != NULL)
        return false;
    if ((b = box_get(&w->boxes, x, y, z)) == NULL)
        return false; /* BOX_MAX: stays marked, to be filled when there is room */
    if (!world_set_shape(w, x, y, z, block, 0)) { /* the mark gone, the chunk changed */
        box_free(b);
        return false;
    }
    loot_fill(b, state & LOOT_TABLE_MASK, w->seed, x, y, z);
    return true;
}

bool loot_open_chest(World *w, Chest *ch, Craft *c, Hotbar *hb, Bag *bag, const GameRules *r, int block, int x,
                     int y, int z)
{
    if (r->mode == GAMEMODE_SURVIVAL && block_is_chest(block))
        loot_take(w, x, y, z);
    return use_open_chest(ch, &w->boxes, c, hb, bag, r, block, x, y, z);
}

bool loot_broke(Boxes *bs, uint32_t seed, int x, int y, int z, int block, int state)
{
    Box *b;

    if (!block_is_chest(block) || !loot_marked(state) || box_at(bs, x, y, z) != NULL)
        return false;
    if ((b = box_get(bs, x, y, z)) == NULL)
        return false;
    loot_fill(b, state & LOOT_TABLE_MASK, seed, x, y, z);
    return true;
}
