#include <string.h>

#include "blk.h"
#include "block.h"
#include "chunk.h"
#include "chunk_layers.h"
#include "chunk_mesh.h"
#include "light.h"
#include "mesh.h"
#include "test.h"
#include "world.h"

/* blk- group: the jack o'lantern and the lantern give light as a torch
 * does; the lantern is a small glowing box that stands on a block. */

#define L 64

static World s_w;

/* blk_find_light() finds each of the seven (lava: cav- group; circ-: the lit lamp; und-: the rift; BLK-24: the glow crystal) at every place and alignment,
 * and nothing else, against a byte-by-byte scan. */
static void find(void)
{
    static const uint8_t k_near[] = { 0, 1, 3, 5, 0x14, 0x84, 0x90, 0x93, 0x96, 0x97, 0xD5, 0x15, 0x05 };
    uint8_t buf[64];
    int lit, at, from, len, bad = 0, i, n = 0;

    for (i = 0; i < 256; i++)
        n += block_emits_light(i);
    CHECK_EQ_INT(n, 7); /* circ-: the lit lamp; und-: the rift; BLK-24: the glow crystal */
    for (lit = 0; lit < 7; lit++)
        for (at = 0; at < 40; at++)
            for (from = 0; from < 5; from++)
                for (len = 0; from + len <= 48; len += 7) {
                    const uint8_t *want = NULL, *got;

                    for (i = 0; i < 64; i++)
                        buf[i] = k_near[(i * 7 + at) % sizeof k_near];
                    buf[at] = lit == 0 ? BLOCK_TORCH : lit == 1 ? BLOCK_JACK_O_LANTERN : lit == 2 ? BLOCK_LANTERN : lit == 3 ? BLOCK_LAVA : lit == 4 ? BLOCK_LAMP_LIT : lit == 5 ? BLOCK_RIFT : BLOCK_GLOW_CRYSTAL;
                    for (i = from; i < from + len && want == NULL; i++)
                        if (block_emits_light(buf[i]))
                            want = &buf[i];
                    got = blk_find_light(buf + from, buf + from + len);
                    bad += got != want;
                }
    CHECK_EQ_INT(bad, 0);
    memset(buf, BLOCK_STONE, sizeof buf);
    CHECK_EQ_INT(blk_find_light(buf, buf + sizeof buf) == NULL, 1);
    buf[63] = BLOCK_LANTERN;
    CHECK_EQ_INT(blk_find_light(buf, buf + sizeof buf) == &buf[63], 1);
    CHECK_EQ_INT(blk_find_light(buf, buf + 63) == NULL, 1);
    /* Several: the first, whichever kind it is. */
    buf[10] = BLOCK_TORCH, buf[20] = BLOCK_LANTERN, buf[30] = BLOCK_JACK_O_LANTERN;
    CHECK_EQ_INT((int)(blk_find_light(buf, buf + 64) - buf), 10);
    CHECK_EQ_INT((int)(blk_find_light(buf + 11, buf + 64) - buf), 20);
    buf[5] = BLOCK_JACK_O_LANTERN, buf[8] = BLOCK_LANTERN;
    CHECK_EQ_INT((int)(blk_find_light(buf, buf + 64) - buf), 5);
    CHECK_EQ_INT((int)(blk_find_light(buf + 6, buf + 64) - buf), 8);
    buf[2] = BLOCK_LAVA; /* cav- group */
    CHECK_EQ_INT((int)(blk_find_light(buf, buf + 64) - buf), 2);
    CHECK_EQ_INT((int)(blk_find_light(buf + 3, buf + 64) - buf), 5);
}

/* fxp- (12-01): blk_light_scan_next() gives every light in order, each once,
 * as a byte-by-byte scan does: random mixes, long runs of lava (the case
 * that was slow), lights at both ends, and none at all. */
static void scan(void)
{
    static uint8_t buf[600];
    static const uint8_t k_kind[5] = { BLOCK_TORCH, BLOCK_LAVA, BLOCK_JACK_O_LANTERN, BLOCK_LANTERN, BLOCK_STONE };
    uint32_t seed = 99u;
    int round, i, bad = 0, finds = 0;

    for (round = 0; round < 300; round++) {
        BlkLightScan s;
        const uint8_t *p;
        int len = round % 7 == 0 ? 0 : 1 + round * 37 % (int)sizeof buf, want = 0;

        for (i = 0; i < (int)sizeof buf; i++) {
            seed = seed * 1103515245u + 12345u;
            /* every 4th round: lava runs; else mostly stone with some of each */
            buf[i] = round % 4 == 1 && (i / 50) % 2 ? BLOCK_LAVA
                     : (seed >> 16) % 9 < (unsigned)(round % 5) ? k_kind[(seed >> 8) % 4] : BLOCK_STONE;
        }
        if (len > 0 && round % 3 == 0)
            buf[0] = buf[len - 1] = k_kind[round % 4];
        blk_light_scan_start(&s, buf, buf + len);
        for (i = 0; i < len; i++)
            if (block_emits_light(buf[i])) {
                p = blk_light_scan_next(&s);
                bad += p != &buf[i];
                want++;
            }
        bad += blk_light_scan_next(&s) != NULL;
        finds += want;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(finds > 5000, 1);
}

/* Light round each: the same as round a torch, in a mesh's light and in
 * light_world_level(); putting or taking one counts as a torch edit. */
static void glow(void)
{
    static const int k_lit[4] = { BLOCK_TORCH, BLOCK_JACK_O_LANTERN, BLOCK_LANTERN, BLOCK_GLOW_CRYSTAL };
    const Chunk *nb[NB_COUNT];
    int k;

    for (k = 0; k < 4; k++) {
        unsigned before;

        test_world_cleared(&s_w);
        before = s_w.torch_edits;
        world_set(&s_w, 8, L, 8, k_lit[k]);
        CHECK_EQ_INT(s_w.torch_edits, before + 1);
        CHECK_EQ_INT(light_world_level(&s_w, 8, L, 8), LIGHT_TORCH);
        CHECK_EQ_INT(light_world_level(&s_w, 9, L, 8), LIGHT_TORCH - 1);
        CHECK_EQ_INT(light_world_level(&s_w, 8 + 5, L + 3, 8 - 2), LIGHT_TORCH - 10);
        CHECK_EQ_INT(light_world_level(&s_w, 8, L + 14, 8), 0);
        world_neighbours(&s_w, 0, 0, nb);
        CHECK_EQ_INT(light_build(world_chunk(&s_w, 0, 0), nb, 0, WORLD_HEIGHT - 1), 1);
        CHECK_EQ_INT(light_level(9, L, 8), LIGHT_TORCH - 1);
        CHECK_EQ_INT(light_level(-1, L, 8), LIGHT_TORCH - 9);
        world_set(&s_w, 8, L, 8, BLOCK_AIR);
        CHECK_EQ_INT(s_w.torch_edits, before + 2);
        CHECK_EQ_INT(light_world_level(&s_w, 9, L, 8), 0);
    }
    /* A lantern in the chunk to the west lights this one's edge. */
    test_world_cleared(&s_w);
    world_set(&s_w, -2, L, 3, BLOCK_LANTERN);
    world_neighbours(&s_w, 0, 0, nb);
    CHECK_EQ_INT(light_build(world_chunk(&s_w, 0, 0), nb, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(0, L, 3), LIGHT_TORCH - 2);
}

/* A lantern's light reaches 13 steps, so a block put near one changes
 * meshes round it (light_touched_box()); one in a layer stops a mesh
 * skipping that layer as buried, as a torch does (chunk_face_layers()). */
static void near(void)
{
    static const int k_ring[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    const Chunk *nb[NB_COUNT];
    int box[4], lo, hi, i, y, b, k, bad = 0;

    test_world_cleared(&s_w);
    CHECK_EQ_INT(light_touched_box(&s_w, 8 + 5, L, 8, false, box), 0);
    world_set(&s_w, 8, L, 8, BLOCK_LANTERN);
    CHECK_EQ_INT(light_touched_box(&s_w, 8 + 5, L, 8, false, box), 1);
    CHECK_EQ_INT(box[0] == -1 && box[2] == 1, 1);
    test_world_cleared(&s_w);
    for (i = 0; i < 5; i++)
        for (y = 0; y < 10; y++)
            memset(test_slot_chunk(&s_w, k_ring[i][0], k_ring[i][1])->blocks[y], BLOCK_STONE,
                   sizeof test_slot_chunk(&s_w, 0, 0)->blocks[y]);
    world_neighbours(&s_w, 0, 0, nb);
    chunk_face_layers(world_chunk(&s_w, 0, 0), nb, &lo, &hi);
    CHECK_EQ_INT(lo * 100 + hi, 9 * 100 + 10);
    test_slot_chunk(&s_w, 0, 0)->blocks[5][3][3] = BLOCK_LANTERN;
    chunk_face_layers(world_chunk(&s_w, 0, 0), nb, &lo, &hi);
    CHECK_EQ_INT(lo, 4);
    /* Every id, at each place in a word: a layer stops the skipping exactly
     * when a block in it is not opaque, so an ore, lava, a barrel or wool
     * (opaque, after the plants) does not (the four block trees' merge). */
    test_slot_chunk(&s_w, 0, 0)->blocks[5][3][3] = BLOCK_STONE;
    for (b = 0; b < BLOCK_COUNT; b++)
        for (k = 0; k < 4; k++) {
            test_slot_chunk(&s_w, 0, 0)->blocks[5][3][k] = (uint8_t)b;
            chunk_face_layers(world_chunk(&s_w, 0, 0), nb, &lo, &hi);
            bad += lo != (block_opaque(b) ? 9 : 4);
            test_slot_chunk(&s_w, 0, 0)->blocks[5][3][k] = BLOCK_STONE;
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(block_opaque(BLOCK_COAL_ORE) && block_opaque(BLOCK_LAVA) && block_opaque(BLOCK_BARREL) &&
                     block_opaque(BLOCK_WOOL_RED), 1);
    CHECK_EQ_INT(block_opaque(BLOCK_OAK_STAIRS) || block_opaque(BLOCK_ACACIA_SAPLING), 0);
}

/* The lantern's shape: ten glowing faces inside its cell, on its floor,
 * no taller than 12/16; a chunk counts and builds them; it falls with the
 * block under it. */
static void shape(void)
{
    MeshVertex v[MESH_BLOCK_VERTS * 2];
    const Chunk *nb[NB_COUNT];
    float lo[3] = { 9, 9, 9 }, hi[3] = { -9, -9, -9 };
    int i, n, faces, bare;

    CHECK_EQ_INT(mesh_block(v, 0.0f, 0.0f, 0.0f, BLOCK_LANTERN), MESH_LANTERN_VERTS);
    CHECK_EQ_INT(MESH_LANTERN_VERTS <= MESH_BLOCK_VERTS * 2, 1);
    for (i = 0, n = 0; i < MESH_LANTERN_VERTS; i++) {
        const float p[3] = { v[i].x, v[i].y, v[i].z };
        int a;

        for (a = 0; a < 3; a++) {
            lo[a] = p[a] < lo[a] ? p[a] : lo[a];
            hi[a] = p[a] > hi[a] ? p[a] : hi[a];
        }
        n += v[i].t == 1.0f;
    }
    CHECK_EQ_INT(n, MESH_LANTERN_VERTS);
    CHECK_EQ_INT(lo[0] == 0.25f && hi[0] == 0.75f && lo[2] == 0.25f && hi[2] == 0.75f, 1);
    CHECK_EQ_INT(lo[1] == 0.0f && hi[1] == 0.75f, 1);
    test_world_cleared(&s_w);
    world_set(&s_w, 3, L - 1, 3, BLOCK_STONE);
    world_neighbours(&s_w, 0, 0, nb);
    bare = chunk_mesh_count(world_chunk(&s_w, 0, 0), nb);
    world_set(&s_w, 3, L, 3, BLOCK_LANTERN);
    faces = chunk_mesh_count(world_chunk(&s_w, 0, 0), nb);
    CHECK_EQ_INT(faces, bare + MESH_LANTERN_FACES);
    {
        static MeshVertex s_out[64 * MESH_FACE_VERTS];

        CHECK_EQ_INT(chunk_mesh_build(world_chunk(&s_w, 0, 0), nb, 0.0f, 0.0f, s_out,
                                      faces * MESH_FACE_VERTS), faces * MESH_FACE_VERTS);
        CHECK_EQ_INT(chunk_mesh_build(world_chunk(&s_w, 0, 0), nb, 0.0f, 0.0f, s_out,
                                      faces * MESH_FACE_VERTS - 1), -1);
    }
    CHECK_EQ_INT(world_break(&s_w, 3, L - 1, 3), 1);
    CHECK_EQ_INT(world_get(&s_w, 3, L, 3), BLOCK_AIR);
    /* The jack o'lantern is a whole block; the lantern is not. */
    CHECK_EQ_INT(block_solid(BLOCK_JACK_O_LANTERN) && block_opaque(BLOCK_JACK_O_LANTERN), 1);
    CHECK_EQ_INT(block_solid(BLOCK_LANTERN) || block_opaque(BLOCK_LANTERN), 0);
}

void test_blk_light(void)
{
    find();
    scan();
    glow();
    near();
    shape();
}
