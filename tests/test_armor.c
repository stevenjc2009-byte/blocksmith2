#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "armor.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "dropped.h"
#include "framebuffer.h"
#include "hud.h"
#include "item.h"
#include "recipe.h"
#include "save.h"
#include "save_armor.h"
#include "save_internal.h"
#include "test.h"

/* PLAY-1: armor. Twelve items, Minecraft's defence points, 4 hundredths
 * of a monster's hit off per point, worn by using one in a survival world,
 * a row of shields over the hearts, kept in armor.dat, spilled by a death
 * under DEATH_NORMAL. */

#define BW 320
#define BH 240
#define ROOT "build-host/armortest"

static const GameRules k_surv = { .mode = GAMEMODE_SURVIVAL, .death = DEATH_NORMAL };
static const GameRules k_keep = { .mode = GAMEMODE_SURVIVAL, .death = DEATH_KEEP_ITEMS };
static const GameRules k_crea = { .mode = GAMEMODE_CREATIVE, .death = DEATH_NORMAL };

static unsigned char s_pic[BW * BH * 3];
static Dropped s_drop;
static SaveWorld s_sw;
static SaveJob s_job;
static uint8_t s_buf[SAVE_ARMOR_SIZE];

static void armor_t_items(void)
{
    static const int pts[3][4] = { { 1, 3, 2, 1 }, { 2, 6, 5, 2 }, { 3, 8, 6, 3 } };
    Armor a;
    int k, p, sum;

    CHECK_EQ_INT(ITEM_ARMOR_END - ITEM_ARMOR, 12);
    CHECK_EQ_INT(armor_is(ITEM_ARMOR - 1) + armor_is(ITEM_ARMOR_END) + armor_is(ITEM_MELON_SLICE) +
                     armor_is(BLOCK_STONE),
                 0);
    for (k = 0; k < ARMOR_KINDS; k++) {
        armor_init(&a);
        for (p = 0; p < ARMOR_PLACES; p++) {
            int id = armor_item(k, p);

            CHECK_EQ_INT(armor_is(id) && item_is(id) && item_slot_ok(id), 1);
            CHECK_EQ_INT(armor_place(id), p);
            CHECK_EQ_INT(armor_kind(id), k);
            CHECK_EQ_INT(armor_points(id), pts[k][p]);
            CHECK_EQ_INT(item_count_max(id), 1); /* one to a slot */
            CHECK_EQ_INT(item_tile(id), TILE_ARMOR_FIRST + k * 4 + p);
            CHECK_EQ_INT(item_food(id), 0);
            a.worn[p] = id;
        }
        sum = k == 0 ? 7 : k == 1 ? 15 : 20; /* Minecraft's full sets */
        CHECK_EQ_INT(armor_total(&a), sum);
    }
    CHECK_EQ_INT(armor_place(ITEM_BONE) + armor_kind(ITEM_BONE) + armor_points(ITEM_BONE), -2);
}

static void armor_t_reduce(void)
{
    Armor a;
    int k, p;

    armor_init(&a);
    CHECK_EQ_INT(armor_reduce(&a, 3), 3); /* bare: all of it */
    CHECK_EQ_INT(armor_reduce(&a, 0), 0);
    CHECK_EQ_INT(armor_reduce(&a, -2), 0);
    a.worn[ARMOR_CHEST] = armor_item(ARMOR_IRON, ARMOR_CHEST); /* 6 points: 24 percent off */
    CHECK_EQ_INT(armor_reduce(&a, 10), 8);
    CHECK_EQ_INT(armor_reduce(&a, 3), 2);
    CHECK_EQ_INT(armor_reduce(&a, 1), 1);
    for (p = 0; p < ARMOR_PLACES; p++)
        a.worn[p] = armor_item(ARMOR_LEATHER, p); /* 7 points: 28 percent off */
    CHECK_EQ_INT(armor_reduce(&a, 3), 2);
    CHECK_EQ_INT(armor_reduce(&a, 10), 7);
    for (p = 0; p < ARMOR_PLACES; p++)
        a.worn[p] = armor_item(ARMOR_IRON, p); /* 15: 60 percent off */
    CHECK_EQ_INT(armor_reduce(&a, 10), 4);
    CHECK_EQ_INT(armor_reduce(&a, 3), 1);
    for (p = 0; p < ARMOR_PLACES; p++)
        a.worn[p] = armor_item(ARMOR_DIAMOND, p); /* 20: 80 percent off, never to nothing */
    CHECK_EQ_INT(armor_reduce(&a, 10), 2);
    CHECK_EQ_INT(armor_reduce(&a, 2), 1);
    CHECK_EQ_INT(armor_reduce(&a, 1), 1);
    for (k = 1; k < 60; k++) /* never more than the hit, never under 1 */
        CHECK_EQ_INT(armor_reduce(&a, k) >= 1 && armor_reduce(&a, k) <= k, 1);
    armor_init(armor_live());
    CHECK_EQ_INT(armor_hit(3), 3);
    armor_live()->worn[ARMOR_HEAD] = armor_item(ARMOR_DIAMOND, ARMOR_HEAD);
    armor_live()->worn[ARMOR_CHEST] = armor_item(ARMOR_DIAMOND, ARMOR_CHEST);
    armor_live()->worn[ARMOR_LEGS] = armor_item(ARMOR_DIAMOND, ARMOR_LEGS);
    armor_live()->worn[ARMOR_FEET] = armor_item(ARMOR_DIAMOND, ARMOR_FEET);
    CHECK_EQ_INT(armor_hit(10), 2);
    armor_init(armor_live());
}

static void armor_t_wear(void)
{
    Armor a;
    Hotbar hb;
    int iron = armor_item(ARMOR_IRON, ARMOR_LEGS), dia = armor_item(ARMOR_DIAMOND, ARMOR_LEGS);

    armor_init(&a);
    hotbar_init(&hb);
    hb.chosen = 4;
    hb.block[4] = BLOCK_STONE; /* not armor: not used */
    hb.count[4] = 5;
    CHECK_EQ_INT(armor_wear(&a, &hb, &k_surv), 0);
    CHECK_EQ_INT(hb.block[4], BLOCK_STONE);
    hb.block[4] = BLOCK_AIR; /* an empty hand: not used */
    hb.count[4] = 0;
    CHECK_EQ_INT(armor_wear(&a, &hb, &k_surv), 0);
    hb.block[4] = iron;
    hb.count[4] = 1;
    CHECK_EQ_INT(armor_wear(&a, &hb, &k_crea), 1); /* a creative world: nothing wears out, nothing changes */
    CHECK_EQ_INT(a.worn[ARMOR_LEGS] + (hb.block[4] != iron), 0);
    CHECK_EQ_INT(armor_wear(&a, &hb, &k_surv), 1); /* on: the hand is empty */
    CHECK_EQ_INT(a.worn[ARMOR_LEGS], iron);
    CHECK_EQ_INT(hb.block[4] + hb.count[4], 0);
    CHECK_EQ_INT(armor_total(&a), 5);
    hb.block[4] = dia; /* a better pair: the iron comes into the hand */
    hb.count[4] = 1;
    CHECK_EQ_INT(armor_wear(&a, &hb, &k_surv), 1);
    CHECK_EQ_INT(a.worn[ARMOR_LEGS], dia);
    CHECK_EQ_INT(hb.block[4] == iron && hb.count[4] == 1, 1);
    CHECK_EQ_INT(armor_total(&a), 6);
    CHECK_EQ_INT(a.worn[ARMOR_HEAD] + a.worn[ARMOR_CHEST] + a.worn[ARMOR_FEET], 0); /* only its own place */
}

static void armor_t_spill(void)
{
    Armor a;
    int p;

    for (p = 0; p < ARMOR_PLACES; p++)
        a.worn[p] = armor_item(ARMOR_IRON, p);
    dropped_init(&s_drop);
    armor_spill(&a, &s_drop, &k_keep, 1.0f, 2.0f, 3.0f); /* keep inventory: it stays on */
    CHECK_EQ_INT(dropped_live(&s_drop) + (armor_total(&a) != 15), 0);
    armor_spill(&a, &s_drop, &k_crea, 1.0f, 2.0f, 3.0f);
    CHECK_EQ_INT(dropped_live(&s_drop) + (armor_total(&a) != 15), 0);
    armor_spill(&a, &s_drop, &k_surv, 1.0f, 2.0f, 3.0f); /* a normal death: four pieces fall, none left on */
    CHECK_EQ_INT(dropped_live(&s_drop), 4);
    CHECK_EQ_INT(armor_total(&a), 0);
    armor_spill(&a, &s_drop, &k_surv, 1.0f, 2.0f, 3.0f); /* nothing worn, nothing falls */
    CHECK_EQ_INT(dropped_live(&s_drop), 4);
}

static void armor_t_recipes(void)
{
    static const int shape[4][9] = { /* 1 = the stuff, 0 empty */
        { 1, 1, 1, 1, 0, 1, 0, 0, 0 },
        { 1, 0, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 1, 1, 1, 0, 1, 1, 0, 1 },
        { 1, 0, 1, 1, 0, 1, 0, 0, 0 },
    };
    static const int stuff[3] = { ITEM_LEATHER, ITEM_IRON_INGOT, ITEM_DIAMOND };
    int grid[9], k, p, i, made = 0;

    for (k = 0; k < ARMOR_KINDS; k++)
        for (p = 0; p < ARMOR_PLACES; p++) {
            const Recipe *r;

            for (i = 0; i < 9; i++)
                grid[i] = shape[p][i] ? stuff[k] : BLOCK_AIR;
            r = recipe_match(grid);
            made += r != NULL && r->out == armor_item(k, p) && r->n == 1;
            grid[0] = BLOCK_AIR; /* one short: nothing */
            grid[1] = BLOCK_AIR;
            grid[2] = BLOCK_AIR;
            grid[3] = BLOCK_AIR;
            grid[4] = BLOCK_AIR;
            CHECK_EQ_INT(recipe_match(grid) == NULL || recipe_match(grid)->out != armor_item(k, p), 1);
        }
    CHECK_EQ_INT(made, 12);
    CHECK_EQ_INT(recipe_play_count() >= 12, 1);
}

static int at(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

static int lit(int x, int y)
{
    return !at(x, y, 80, 150, 60);
}

/* Shield k's cell (0, 0) is drawn for a half or a whole; its cell (4, 0) is
 * lit for a whole, grey for a half, not drawn for none. */
static int shield_wrong(int points)
{
    int k, bad = 0;

    fb_fill_bgr8(s_pic, BW * BH, 80, 150, 60);
    hud_armor_draw_bgr8(s_pic, BW, BH, points);
    for (k = 0; k < HUD_ARMOR_ICONS; k++) {
        int have = points - 2 * k, x = hud_armor_x(k), y = HUD_ARMOR_Y + 1;

        bad += !(have >= 1 ? at(x + 1, y, 236, 238, 242) : at(x + 1, y, 80, 150, 60));
        bad += !(have >= 2 ? at(x + 9, y, 236, 238, 242)
                           : have == 1 ? at(x + 9, y, 45, 45, 45) : at(x + 9, y, 80, 150, 60));
    }
    return bad;
}

static void armor_t_hud(void)
{
    int x, y, n = 0, p;

    CHECK_EQ_INT(HUD_ARMOR_ICONS, 10);
    CHECK_EQ_INT(HUD_ARMOR_Y + 10 <= HUD_Y, 1); /* over the hearts, not on them */
    CHECK_EQ_INT(hud_armor_x(HUD_ARMOR_ICONS - 1) + 10 < hud_bubble_x(HUD_BUBBLES - 1), 1); /* and clear of the air */
    fb_fill_bgr8(s_pic, BW * BH, 80, 150, 60);
    hud_armor_draw_bgr8(s_pic, BW, BH, 0); /* bare: nothing at all */
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++)
            n += lit(x, y);
    CHECK_EQ_INT(n, 0);
    for (p = 0; p <= 20; p++)
        CHECK_EQ_INT(shield_wrong(p), 0);
    shield_wrong(20);
    n = 0;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++)
            n += lit(x, y) && (y < HUD_ARMOR_Y || y >= HUD_ARMOR_Y + 10 || x < HUD_HEART_X0);
    CHECK_EQ_INT(n, 0); /* nothing outside the row */
}

static void armor_t_tiles(void)
{
    int t, solid, kinds_differ = 0;

    for (t = 0; t < 12; t++) {
        int x, y;

        solid = 0;
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                solid += (blocktex_armor_texel(TILE_ARMOR_FIRST + t, x, y) >> 24) != 0 ||
                         (blocktex_armor_texel(TILE_ARMOR_FIRST + t, x, y) & 0xFFu) != 0;
        CHECK_EQ_INT(solid >= 30 && solid <= 200, 1);
        if (t >= 4)
            for (y = 0; y < 16; y++)
                for (x = 0; x < 16; x++)
                    kinds_differ += blocktex_armor_texel(TILE_ARMOR_FIRST + t, x, y) !=
                                    blocktex_armor_texel(TILE_ARMOR_FIRST + t - 4, x, y); /* the colours differ */
    }
    CHECK_EQ_INT(kinds_differ >= 8 * 30, 1); /* each of the 8 upper-kind pieces differs from the one below in 30 texels at least */
    CHECK_EQ_INT(blocktex_armor_texel(TILE_ARMOR_FIRST - 1, 5, 5), 0u); /* nothing outside its twelve */
    CHECK_EQ_INT(blocktex_armor_texel(TILE_ARMOR_FIRST + 12, 5, 5), 0u);
}

static void fill(Armor *a)
{
    int p;

    for (p = 0; p < ARMOR_PLACES; p++)
        a->worn[p] = armor_item(p % 3, p);
}

static void armor_t_save(void)
{
    char path[SAVE_PATH_MAX + 16];
    Armor a, b;
    FILE *f;

    fill(&a);
    CHECK_EQ_INT(SAVE_ARMOR_SIZE, 32);
    save_armor_pack(&a, s_buf);
    CHECK_EQ_INT(memcmp(s_buf, "BS2A", 4), 0);
    CHECK_EQ_INT(save_armor_ok(s_buf, SAVE_ARMOR_SIZE), 1);
    fill(&b);
    b.worn[2] = 0;
    CHECK_EQ_INT(save_armor_unpack(s_buf, SAVE_ARMOR_SIZE, &b), 1);
    CHECK_EQ_INT(memcmp(&a, &b, sizeof a), 0);
    CHECK_EQ_INT(save_armor_ok(s_buf, SAVE_ARMOR_SIZE - 1), 0);
    s_buf[14] ^= 1; /* damaged */
    CHECK_EQ_INT(save_armor_ok(s_buf, SAVE_ARMOR_SIZE), 0);
    CHECK_EQ_INT(save_armor_unpack(s_buf, SAVE_ARMOR_SIZE, &b), 0);
    CHECK_EQ_INT(armor_total(&b), 0); /* bare */
    save_armor_pack(&a, s_buf); /* a boot in the helmet's place, sealed */
    put32(s_buf + 12, (uint32_t)armor_item(ARMOR_IRON, ARMOR_FEET));
    seal_as(s_buf, SAVE_ARMOR_SIZE, "BS2A", 1);
    CHECK_EQ_INT(save_armor_ok(s_buf, SAVE_ARMOR_SIZE), 0);
    save_armor_pack(&a, s_buf); /* a block id in a place, sealed */
    put32(s_buf + 12, BLOCK_STONE);
    seal_as(s_buf, SAVE_ARMOR_SIZE, "BS2A", 1);
    CHECK_EQ_INT(save_armor_ok(s_buf, SAVE_ARMOR_SIZE), 0);
    save_armor_pack(&a, s_buf);
    seal_as(s_buf, SAVE_ARMOR_SIZE, "BS2A", 2); /* another version */
    CHECK_EQ_INT(save_armor_ok(s_buf, SAVE_ARMOR_SIZE), 0);
    /* A world folder: none (an old world) is bare; a job writes it, the read brings it back. */
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    snprintf(path, sizeof path, "%s/armor.dat", s_sw.dir);
    remove(path);
    fill(&b);
    CHECK_EQ_INT(save_armor_read(&s_sw, &b), 0);
    CHECK_EQ_INT(armor_total(&b), 0);
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_armor_job_add(&s_job, &a, &s_sw), 1);
    CHECK_EQ_INT(s_job.n, 1);
    CHECK_EQ_INT(save_job_run(&s_job), 1);
    CHECK_EQ_INT(save_job_end(&s_job, NULL), 1);
    armor_init(&b);
    CHECK_EQ_INT(save_armor_read(&s_sw, &b), 1);
    CHECK_EQ_INT(memcmp(&a, &b, sizeof a), 0);
    f = fopen(path, "wb"); /* garbage on disk: bare, the world still opens */
    CHECK_EQ_INT(f != NULL, 1);
    if (f != NULL) {
        fwrite("junkjunkjunkjunkjunkjunkjunkjunk", 1, 32, f);
        fclose(f);
    }
    fill(&b);
    CHECK_EQ_INT(save_armor_read(&s_sw, &b), 0);
    CHECK_EQ_INT(armor_total(&b), 0);
    memset(&s_job, 0, sizeof s_job);
    CHECK_EQ_INT(save_armor_job_add(&s_job, NULL, &s_sw) + save_armor_job_add(&s_job, &a, NULL), 2);
    CHECK_EQ_INT(s_job.n + s_job.failed, 0);
    save_world_close(&s_sw);
    remove(path);
}

void test_armor(void)
{
    armor_t_items();
    armor_t_reduce();
    armor_t_wear();
    armor_t_spill();
    armor_t_recipes();
    armor_t_hud();
    armor_t_tiles();
    armor_t_save();
}
