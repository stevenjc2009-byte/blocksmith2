#include <string.h>

#include "block.h"
#include "chunk_state.h"
#include "dropped.h"
#include "item.h"
#include "loot.h"
#include "shape_world.h"
#include "survival.h"
#include "test.h"
#include "under.h"
#include "use.h"
#include "test_world1.h"

/* WORLD-4: the underworld's lava lakes with a treasure chest in each
 * (under_gen.c), and made chests (loot.h): filled once, as they first
 * open or break, never a chest the player put down. */

static Chunk s_c, s_c2;
static World s_w;
static Chest s_ch;
static Craft s_craft;
static Hotbar s_hb;
static Bag s_bag;
static GameRules s_rules;
static Dropped s_d;
static Survival s_s;

static bool lava_ok(const Chunk *c, int x, int y, int z)
{
    if (x <= 0 || x >= CHUNK_SIZE - 1 || z <= 0 || z >= CHUNK_SIZE - 1)
        return false; /* the lakes stay off the chunk's sides */
    return c->blocks[y - 1][z][x] != BLOCK_AIR && c->blocks[y][z][x + 1] != BLOCK_AIR &&
           c->blocks[y][z][x - 1] != BLOCK_AIR && c->blocks[y][z + 1][x] != BLOCK_AIR &&
           c->blocks[y][z - 1][x] != BLOCK_AIR;
}

/* Chests in about one chunk in UNDER_VAULT_ONE_IN, each on obsidian, marked,
 * in lava held in; the same twice; no state but the marks. */
static void vaults(void)
{
    int cx, cz, x, y, z, chests = 0, lakes = 0, spill = 0, bad = 0, states = 0;

    for (cz = -6; cz < 6; cz++)
        for (cx = -6; cx < 6; cx++) {
            under_gen_chunk(&s_c, 2026u, cx, cz);
            states += s_c.state_n;
            for (y = UNDER_LAVA_Y + 1; y < UNDER_CEIL_BOTTOM; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++) {
                        int b = s_c.blocks[y][z][x];

                        if (b == BLOCK_LAVA) {
                            lakes++;
                            spill += !lava_ok(&s_c, x, y, z);
                        }
                        if (block_is_chest(b)) {
                            chests++;
                            bad += s_c.blocks[y - 1][z][x] != BLOCK_OBSIDIAN ||
                                   chunk_state(&s_c, x, y, z) != (LOOT_MARK | LOOT_UNDER);
                        }
                    }
        }
    CHECK_EQ_INT(chests >= 144 / UNDER_VAULT_ONE_IN / 2 && chests <= 144 / UNDER_VAULT_ONE_IN * 2, 1);
    CHECK_EQ_INT(states, chests); /* one mark a chest, nothing else */
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(lakes > chests * 4, 1); /* a lake round each, mostly */
    CHECK_EQ_INT(spill, 0);
    /* The same twice, whatever the chunk held before. */
    under_gen_chunk(&s_c, 2026u, 1, 2);
    memset(&s_c2, 0x11, sizeof s_c2);
    s_c2.state_n = 3;
    under_gen_chunk(&s_c2, 2026u, 1, 2);
    CHECK_EQ_INT(memcmp(s_c.blocks, s_c2.blocks, sizeof s_c.blocks), 0);
    CHECK_EQ_INT(s_c.state_n, s_c2.state_n);
    CHECK_EQ_INT(memcmp(s_c.state_at, s_c2.state_at, sizeof s_c.state_at), 0);
}

static int box_things(const Box *b)
{
    int s, n = 0;

    for (s = 0; s < BOX_SLOTS; s++)
        if (b->block[s] != BLOCK_AIR) {
            n++;
            if (b->count[s] < 1 || b->count[s] > item_count_max(b->block[s]) || !item_slot_ok(b->block[s]))
                return -100;
        }
    return n;
}

/* Every table fills something, the same each time; another place differs. */
static void tables(void)
{
    static Box a, b;
    int t, i, same = 0;

    for (t = 0; t < LOOT_TABLES; t++)
        for (i = 0; i < 40; i++) {
            loot_fill(&a, t, 2026u, i * 7, 30, -i * 3);
            loot_fill(&b, t, 2026u, i * 7, 30, -i * 3);
            CHECK_EQ_INT(box_things(&a) >= 1, 1);
            CHECK_EQ_INT(memcmp(a.block, b.block, sizeof a.block) == 0 && memcmp(a.count, b.count, sizeof a.count) == 0, 1);
            loot_fill(&b, t, 2026u, i * 7 + 1, 30, -i * 3);
            same += memcmp(a.block, b.block, sizeof a.block) == 0 && memcmp(a.count, b.count, sizeof a.count) == 0;
        }
    CHECK_EQ_INT(same < 10, 1);
    loot_fill(&a, LOOT_TABLES, 2026u, 0, 0, 0);
    CHECK_EQ_INT(box_things(&a), 0); /* no such table: empty */
}

static void setup(void)
{
    int k;

    test_world_cleared(&s_w);
    chest_init(&s_ch);
    craft_init(&s_craft);
    hotbar_init(&s_hb);
    for (k = 0; k < HOTBAR_SLOTS; k++) {
        s_hb.block[k] = BLOCK_AIR;
        s_hb.count[k] = 0;
    }
    bag_init(&s_bag);
    s_rules.mode = GAMEMODE_SURVIVAL;
    s_rules.death = DEATH_NORMAL;
    dropped_init(&s_d);
    survival_init(&s_s, 64.0f);
}

static bool open_at(int x, int y, int z)
{
    bool ok = loot_open_chest(&s_w, &s_ch, &s_craft, &s_hb, &s_bag, &s_rules, world_get(&s_w, x, y, z), x, y, z);

    chest_close(&s_ch, &s_w.boxes);
    return ok;
}

static int dropped_n(void)
{
    int i, n = 0;

    for (i = 0; i < DROPPED_MAX; i++)
        n += s_d.d[i].live ? s_d.d[i].count : 0;
    return n;
}

/* Opened: filled once and its mark gone (the chunk to be saved); emptied
 * and opened again: nothing. Put down by the player: never filled. Broken
 * unopened: what it held drops. Creative: left as it is. */
static void opening(void)
{
    Chunk *c;
    Box *b;
    int s, before = 0;

    setup();
    c = test_slot_chunk(&s_w, 0, 0);
    CHECK_EQ_INT(loot_put(c, 3, 40, 4, BLOCK_CHEST_WEST, LOOT_DUNGEON), 1);
    s_w.slots[world_slot(0)][world_slot(0)].changed = false;
    CHECK_EQ_INT(open_at(3, 40, 4), 1);
    b = box_at(&s_w.boxes, 3, 40, 4);
    CHECK_EQ_INT(b != NULL && box_things(b) >= 1, 1);
    CHECK_EQ_INT(world_shape_state(&s_w, 3, 40, 4), 0);
    CHECK_EQ_INT(s_w.slots[world_slot(0)][world_slot(0)].changed, 1);
    CHECK_EQ_INT(world_get(&s_w, 3, 40, 4), BLOCK_CHEST_WEST);
    if (b != NULL) {
        for (s = 0; s < BOX_SLOTS; s++)
            before += b->block[s] != BLOCK_AIR;
        box_free(b); /* taken out and shut: its Box goes */
    }
    CHECK_EQ_INT(before >= 1, 1);
    CHECK_EQ_INT(open_at(3, 40, 4), 1);
    b = box_at(&s_w.boxes, 3, 40, 4);
    CHECK_EQ_INT(b == NULL, 1); /* not filled again: shut empty, its Box went */
    /* The player's own chest. */
    world_set(&s_w, 5, 40, 5, BLOCK_CHEST);
    CHECK_EQ_INT(open_at(5, 40, 5), 1);
    b = box_at(&s_w.boxes, 5, 40, 5);
    CHECK_EQ_INT(b == NULL, 1); /* empty, so freed on shutting */
    /* A mark left on a cell the player later puts a chest in goes with the cell's change. */
    chunk_state_set(c, 6, 40, 6, LOOT_MARK | LOOT_MINE);
    world_set(&s_w, 6, 40, 6, BLOCK_CHEST);
    CHECK_EQ_INT(world_shape_state(&s_w, 6, 40, 6), 0);
    /* Creative: not filled, still marked. */
    CHECK_EQ_INT(loot_put(c, 8, 40, 8, BLOCK_CHEST, LOOT_MINE), 1);
    s_rules.mode = GAMEMODE_CREATIVE;
    open_at(8, 40, 8);
    CHECK_EQ_INT(box_at(&s_w.boxes, 8, 40, 8) == NULL, 1);
    CHECK_EQ_INT(world_shape_state(&s_w, 8, 40, 8), LOOT_MARK | LOOT_MINE);
    s_rules.mode = GAMEMODE_SURVIVAL;
    /* Broken unopened in survival: its treasure drops. */
    {
        HandBroke br;

        memset(&br, 0, sizeof br);
        CHECK_EQ_INT(break_cell(&s_w, 8, 40, 8, &br), 1);
        CHECK_EQ_INT(br.state, LOOT_MARK | LOOT_MINE);
        use_mined(&s_d, &s_w, &s_rules, &s_s, &s_hb, &br, BLOCK_AIR);
        CHECK_EQ_INT(dropped_n() >= 2, 1); /* the chest itself and at least one thing */
        CHECK_EQ_INT(box_at(&s_w.boxes, 8, 40, 8) == NULL, 1);
    }
    /* A full chunk of states: no chest made, the cell as it was. */
    chunk_clear(&s_c);
    for (s = 0; s < CHUNK_STATE_MAX; s++)
        chunk_state_set(&s_c, s % CHUNK_SIZE, 1 + s / CHUNK_SIZE, 0, 5);
    chunk_set(&s_c, 9, 90, 9, BLOCK_ASHSAND);
    CHECK_EQ_INT(loot_put(&s_c, 9, 90, 9, BLOCK_CHEST, LOOT_UNDER), 0);
    CHECK_EQ_INT(chunk_get(&s_c, 9, 90, 9), BLOCK_ASHSAND);
    CHECK_EQ_INT(loot_put(&s_c, 9, 90, 9, BLOCK_STONE, LOOT_UNDER), 0); /* only chests */
}

void test_loot(void)
{
    vaults();
    tables();
    opening();
}
