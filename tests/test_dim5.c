#include <stdio.h>
#include <string.h>

#include "block.h"
#include "chunk_mesh.h"
#include "dim.h"
#include "gamemode.h"
#include "glass_gen.h"
#include "item.h"
#include "save.h"
#include "save_io.h"
#include "survive_world.h"
#include "test.h"
#include "test_backup_files.h"
#include "test_dim1.h"
#include "under.h"
#include "under_link.h"
#include "use.h"
#include "weather.h"

/* DIM-5: the Glasswild, a third world behind a frame of emberglow. Rolling
 * sand with glass spires tipped by glow crystals, a clear sky, no animals;
 * its own folder, its own drops; old saves (one pair) still read. */

#define ROOT "build-host/saveglass"
#define W1 ROOT "/worlds/1"
#define B1 ROOT "/backups/1"

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };

/* under.dat v2 as written before the Glasswild: one pair (the underworld's),
 * frozen bytes, so a save from 546bd97 opens as it was. */
static const uint8_t k_v2_one[56] = {
    0x42, 0x53, 0x32, 0x55, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xD4, 0xFE, 0xFF, 0xFF, 0x46, 0x00, 0x00, 0x00,
    0x29, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xDB, 0xFF, 0xFF, 0xFF, 0x21, 0x00,
    0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x35, 0x8B, 0xE1, 0xB0,
};

static void old_save(void)
{
    UnderLink l, back;
    uint8_t buf[UNDER_DAT_SIZE];
    const UnderPair *p;

    memset(&l, 0, sizeof l);
    CHECK_EQ_INT(under_link_unpack(k_v2_one, sizeof k_v2_one, &l), 1);
    p = &l.pair[DIM_UNDER];
    CHECK_EQ_INT(l.dim, DIM_UNDER);
    CHECK_EQ_INT(p->linked, 1);
    CHECK_EQ_INT(p->over.at[0] == -300 && p->over.at[1] == 70 && p->over.at[2] == 41 && p->over.axis == 1, 1);
    CHECK_EQ_INT(p->below.at[0] == -37 && p->below.at[1] == 33 && p->below.at[2] == 5 && p->below.axis == 0, 1);
    CHECK_EQ_INT(l.pair[DIM_GLASS].linked, 0); /* no Glasswild yet */
    under_link_pack(&l, buf); /* saved again: every pair, read back the same */
    memset(&back, 0, sizeof back);
    CHECK_EQ_INT(under_link_unpack(buf, UNDER_DAT_SIZE, &back), 1);
    CHECK_EQ_INT(back.pair[DIM_UNDER].linked && back.pair[DIM_UNDER].below.at[1] == 33, 1);
    CHECK_EQ_INT(back.pair[DIM_GLASS].linked, 0);
    CHECK_EQ_INT(UNDER_DAT_SIZE, 20 + UNDER_DAT_PAIR * 2);
}

static void row(void)
{
    const DimInfo *d = dim_info(DIM_GLASS);
    UnderSky dry, wet;

    CHECK_EQ_INT(dim_ok(DIM_GLASS), 1);
    CHECK_EQ_INT(strcmp(d->folder, "glass"), 0);
    CHECK_EQ_INT(d->gen == glass_gen_chunk, 1);
    CHECK_EQ_INT(dim_of_key(BLOCK_EMBERGLOW), DIM_GLASS);
    CHECK_EQ_INT(d->key_from, DIM_UNDER); /* the key is found below (DIM-12) */
    CHECK_EQ_INT(dim_spawns(DIM_GLASS, DIM_SPAWN_WILD), 0);
    CHECK_EQ_INT(dim_spawns(DIM_GLASS, DIM_SPAWN_WATER), 0);
    CHECK_EQ_INT(dim_spawns(DIM_GLASS, DIM_SPAWN_MONSTERS), 1);
    /* DIM-9: the day's sky, never rain, whatever the weather. */
    under_sky(DIM_GLASS, 0.5f, 0.0f, &dry);
    under_sky(DIM_GLASS, 0.5f, 1.0f, &wet);
    CHECK_EQ_INT(dry.sky && dry.clouds, 1);
    CHECK_EQ_INT(wet.rain, 0);
    CHECK_EQ_INT(memcmp(&dry.look, &wet.look, sizeof dry.look), 0);
    under_sky(DIM_GLASS, 0.0f, 0.0f, &wet); /* and it has a day: midnight differs */
    CHECK_EQ_INT(memcmp(&dry.look, &wet.look, sizeof dry.look) != 0, 1);
}

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n)
{
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

/* The chunks hold what glass_ground() and glass_spire_top() say, either
 * side of the origin (seams), with spires tipped by crystals. */
static void land(void)
{
    static Chunk c;
    int cx, cz, x, z, tips = 0, bad = 0;

    for (cz = -3; cz <= 2; cz++)
        for (cx = -3; cx <= 2; cx++) {
            glass_gen_chunk(&c, 2026u, cx, cz);
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++) {
                    int wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z, g, top;
                    bool tip;

                    g = glass_ground(2026u, wx, wz);
                    top = glass_spire_top(2026u, wx, wz, &tip);
                    bad += g < GLASS_GROUND_LO || g >= GLASS_GROUND_LO + GLASS_GROUND_SPAN;
                    bad += c.blocks[g][z][x] != BLOCK_SAND || c.blocks[g - 1][z][x] != BLOCK_SANDSTONE;
                    bad += c.blocks[0][z][x] != BLOCK_STONE;
                    if (top < 0) {
                        bad += c.blocks[g + 1][z][x] != BLOCK_AIR;
                        continue;
                    }
                    bad += top < g + 2 || c.blocks[top + 1][z][x] != BLOCK_AIR || c.blocks[g + 1][z][x] != BLOCK_GLASS;
                    bad += c.blocks[top][z][x] != (tip ? BLOCK_GLOW_CRYSTAL : BLOCK_GLASS);
                    tips += tip;
                }
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(tips >= 4, 1);
}

/* Walkable: next-door sand never more than a step apart. */
static void walkable(void)
{
    int x, z, steep = 0;

    for (z = -300; z < 300; z++)
        for (x = -300; x < 300; x++) {
            int g = glass_ground(7u, x, z);
            int dx = glass_ground(7u, x + 1, z) - g, dz = glass_ground(7u, x, z + 1) - g;

            steep += dx > 1 || dx < -1 || dz > 1 || dz < -1;
        }
    CHECK_EQ_INT(steep, 0);
}

/* Golden: seed 2026's first Glasswild chunks, so a change shows. And its
 * meshes are lighter than the underworld's over the same chunks (both
 * most and in all), which already fit the pool at 30 FPS. */
static void golden(void)
{
    static Chunk c;
    static const Chunk *const none[NB_COUNT] = { NULL, NULL, NULL, NULL };
    uint32_t h = 2166136261u;
    long glass_all = 0, under_all = 0;
    int i, j, glass = 0, under = 0, n;

    for (j = -2; j < 2; j++)
        for (i = -2; i < 2; i++) {
            glass_gen_chunk(&c, 2026u, i, j);
            h = fnv(h, &c.blocks[0][0][0], sizeof c.blocks);
            h = fnv(h, &c.biome[0][0], sizeof c.biome);
            n = chunk_mesh_count(&c, none);
            glass = n > glass ? n : glass;
            glass_all += n;
            chunk_clear(&c);
            under_gen_chunk(&c, 2026u, i, j);
            n = chunk_mesh_count(&c, none);
            under = n > under ? n : under;
            under_all += n;
        }
#ifdef DIM5_GOLD_PRINT
    printf("DIM5GOLD 0x%08xu glass %d/%ld under %d/%ld\n", h, glass, glass_all, under, under_all);
#endif
    CHECK_EQ_INT(h == 0x2f4a5891u, 1);
    CHECK_EQ_INT(glass > 0 && glass <= under && glass_all <= under_all, 1);
}

/* bugs-1 for three worlds: each keeps its own drops while away. */
static void drops(void)
{
    SurviveWorld *sw = &g_survive_world;

    survive_world_reset();
    survive_world_move_drops(DIM_HOME, DIM_UNDER);
    dropped_pop(&sw->dropped, 4.5f, 20.0f, 4.5f, BLOCK_STONE, 2); /* below */
    survive_world_move_drops(DIM_UNDER, DIM_HOME);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 0);
    survive_world_move_drops(DIM_HOME, DIM_GLASS);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 0); /* the Glasswild's own: none */
    dropped_pop(&sw->dropped, 9.5f, 60.0f, 9.5f, BLOCK_SAND, 4);
    survive_world_move_drops(DIM_GLASS, DIM_HOME);
    survive_world_move_drops(DIM_HOME, DIM_UNDER);
    CHECK_EQ_INT(dropped_live(&sw->dropped), 1); /* the underworld's back */
    CHECK_EQ_INT(sw->dropped.d[0].id == BLOCK_STONE && sw->dropped.d[0].count == 2, 1);
    survive_world_move_drops(DIM_UNDER, DIM_HOME);
    survive_world_move_drops(DIM_HOME, DIM_GLASS);
    CHECK_EQ_INT(dropped_live(&sw->dropped) == 1 && sw->dropped.d[0].id == BLOCK_SAND, 1);
    survive_world_reset();
}

/* Its folder goes in backups and with the dimensions' delete. */
static void folders(void)
{
    static SaveWorld sw;
    static Chunk c;
    static uint8_t file[SAVE_CHUNK_FILE_MAX], got[SAVE_CHUNK_FILE_MAX];
    SaveInfo info;
    size_t n;

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&sw, ROOT, 1, true), 1);
    memset(&info, 0, sizeof info);
    gamerules_new(&info.rules);
    info.health = 20;
    info.food = 20;
    weather_init(&info.weather, 1);
    CHECK_EQ_INT(save_world_write(&sw, &info), 1);
    save_world_close(&sw);
    glass_gen_chunk(&c, 2026u, 0, -1);
    n = save_chunk_pack(&c, 0, -1, file);
    CHECK_EQ_INT(n > 0 && save_make_dirs(W1 "/glass"), 1);
    CHECK_EQ_INT(save_write_file(W1 "/glass/x0z-1.chk", file, n), 1);
    CHECK_EQ_INT(save_backup_make(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(B1 "/glass/x0z-1.chk", got, sizeof got), (long)n);
    CHECK_EQ_INT(save_under_delete(W1), 1);
    CHECK_EQ_INT(is_dir(W1 "/glass"), 0);
    CHECK_EQ_INT(save_backup_restore(ROOT, 1), 1);
    CHECK_EQ_INT(file_read(W1 "/glass/x0z-1.chk", got, sizeof got), (long)n);
    CHECK_EQ_INT(memcmp(got, file, n), 0);
    wipe(ROOT);
}

/* The keys can be carried: emberglow by hand, a glow crystal by pickaxe. */
static void keys(void)
{
    static Dropped d;

    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 3u, 0, 40, 0, BLOCK_EMBERGLOW, BLOCK_AIR, BLOCK_AIR), 1);
    CHECK_EQ_INT(d.d[0].id, BLOCK_EMBERGLOW);
    dropped_init(&d);
    CHECK_EQ_INT(use_broke(&d, &k_survival, 3u, 0, 40, 0, BLOCK_GLOW_CRYSTAL, BLOCK_AIR, ITEM_STONE_PICKAXE), 1);
    CHECK_EQ_INT(d.d[0].id, BLOCK_GLOW_CRYSTAL);
}

void test_dim_glass(void)
{
    old_save();
    row();
    land();
    walkable();
    golden();
    drops();
    folders();
    keys();
}
