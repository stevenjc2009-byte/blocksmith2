#include <string.h>

#include "block.h"
#include "build.h"
#include "test.h"

/* BUILD-3: the sphere, hollow sphere, circle, replace and mirror tools
 * (creative only): each one's exact cells, a hollow sphere and a circle
 * with no gaps, replace touching only the one block, mirror flipping the
 * clipboard along the way the player faces, and every one undone. */

#define C 0 /* the centre (C, CY, C) */
#define CY 20

static World s_w;
static Build s_b;
static int s_edit[BUILD_BATCH][3];

static void fresh(void)
{
    test_world_cleared(&s_w);
    build_init(&s_b);
}

static void act_axis(BuildReq req, int held, const int at[3], int axis)
{
    BuildAim aim = { at != NULL, at ? at[0] : 0, at ? at[1] : 0, at ? at[2] : 0, axis };

    s_b.req = req;
    build_act(&s_b, &s_w, GAMEMODE_CREATIVE, aim, held);
}

static void act(BuildReq req, int held, const int at[3])
{
    act_axis(req, held, at, 0);
}

static int run(void)
{
    int total = 0;

    while (build_busy(&s_b))
        total += build_step(&s_b, &s_w, s_edit);
    return total;
}

static void mark(int ax, int ay, int az, int bx, int by, int bz)
{
    const int a[3] = { ax, ay, az }, b[3] = { bx, by, bz };

    act(BREQ_MARK_A, BLOCK_STONE, a);
    act(BREQ_MARK_B, BLOCK_STONE, b);
}

static int count_of(int block)
{
    int x, y, z, n = 0;

    for (z = -24; z <= 24; z++)
        for (x = -24; x <= 24; x++)
            for (y = 0; y <= 50; y++)
                n += world_get(&s_w, x, y, z) == block;
    return n;
}

static bool in_ball(int x, int y, int z, int r)
{
    return 4 * (x * x + y * y + z * z) <= (2 * r + 1) * (2 * r + 1);
}

/* Air cells reached from the centre through faces without passing stone,
 * staying in the box of half-size lim round the centre; *escaped when one
 * reaches the box's edge (the shell has a gap). */
static int flood(int lim, bool flat, bool *escaped)
{
    static int q[20000][3];
    static unsigned char seen[41][41][41];
    static const int d[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, 1, 0 }, { 0, -1, 0 } };
    int h = 0, t = 0, k;

    memset(seen, 0, sizeof seen);
    *escaped = false;
    q[t][0] = q[t][1] = q[t][2] = 0;
    t++;
    seen[20][20][20] = 1;
    while (h < t) {
        int *p = q[h++];

        for (k = 0; k < (flat ? 4 : 6); k++) {
            int x = p[0] + d[k][0], y = p[1] + d[k][1], z = p[2] + d[k][2];

            if (x < -lim || x > lim || y < -lim || y > lim || z < -lim || z > lim) {
                *escaped = true;
                continue;
            }
            if (seen[x + 20][y + 20][z + 20] || world_get(&s_w, C + x, CY + y, C + z) != BLOCK_AIR)
                continue;
            seen[x + 20][y + 20][z + 20] = 1;
            q[t][0] = x;
            q[t][1] = y;
            q[t][2] = z;
            t++;
        }
    }
    return t;
}

static void bs_sphere(void)
{
    int x, y, z, bad = 0;
    bool esc;

    fresh();
    mark(C, CY, C, C + 2, CY + 2, C + 1); /* distance 3: radius 3 */
    act(BREQ_SPHERE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(run(), 179); /* every cell within 3.5 of the centre */
    CHECK_EQ_INT(count_of(BLOCK_STONE), 179);
    for (z = -4; z <= 4; z++)
        for (x = -4; x <= 4; x++)
            for (y = -4; y <= 4; y++)
                bad += (world_get(&s_w, C + x, CY + y, C + z) == BLOCK_STONE) != in_ball(x, y, z, 3);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(world_get(&s_w, C + 3, CY, C) == BLOCK_STONE && world_get(&s_w, C + 2, CY + 2, C + 2) == BLOCK_STONE &&
                 world_get(&s_w, C + 3, CY + 2, C) == BLOCK_AIR, 1);
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(count_of(BLOCK_STONE), 0);
    /* Hollow: only the shell, no gap a face can pass. */
    act(BREQ_HOLLOW, BLOCK_GLASS, NULL);
    CHECK_EQ_INT(run(), 98);
    CHECK_EQ_INT(world_get(&s_w, C, CY, C), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, C + 3, CY, C), BLOCK_GLASS);
    bad = 0;
    for (z = -4; z <= 4; z++)
        for (x = -4; x <= 4; x++)
            for (y = -4; y <= 4; y++)
                bad += world_get(&s_w, C + x, CY + y, C + z) == BLOCK_GLASS && !in_ball(x, y, z, 3);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(flood(6, false, &esc) > 1, 1);
    CHECK_EQ_INT(esc, 0); /* sealed */
    /* Radius 0: one block. Too big: refused. */
    fresh();
    mark(C, CY, C, C, CY, C);
    act(BREQ_SPHERE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(run(), 1);
    mark(C, CY, C, C + 16, CY, C); /* 33 cubed > 32768 */
    act(BREQ_SPHERE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(build_busy(&s_b), 0);
    CHECK_EQ_INT(s_b.note, BNOTE_TOO_BIG);
    mark(C, CY, C, C + 15, CY, C); /* 31 cubed fits */
    act(BREQ_SPHERE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(build_busy(&s_b), 1);
    run();
    /* No marks, or an item held. */
    fresh();
    act(BREQ_SPHERE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_NEED_MARKS);
    mark(C, CY, C, C + 1, CY, C);
    act(BREQ_HOLLOW, ITEM_FIRST, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_NEED_BLOCK);
    CHECK_EQ_INT(build_busy(&s_b), 0);
}

static void bs_circle(void)
{
    int x, z, bad = 0;
    bool esc;

    fresh();
    mark(C, CY, C, C + 3, CY + 9, C + 4); /* across 5 (B's height left out): radius 5 */
    act(BREQ_CIRCLE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(run(), 28);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 28); /* flat: nothing above or below */
    for (z = -6; z <= 6; z++)
        for (x = -6; x <= 6; x++)
            bad += world_get(&s_w, C + x, CY, C + z) == BLOCK_STONE && !in_ball(x, 0, z, 5);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(world_get(&s_w, C + 5, CY, C) == BLOCK_STONE && world_get(&s_w, C, CY, C - 5) == BLOCK_STONE &&
                 world_get(&s_w, C, CY, C) == BLOCK_AIR, 1);
    CHECK_EQ_INT(flood(8, true, &esc) > 1, 1);
    CHECK_EQ_INT(esc, 0); /* a ring with no gap */
    act(BREQ_UNDO, 0, NULL);
    run();
    CHECK_EQ_INT(count_of(BLOCK_STONE), 0);
}

static void bs_replace(void)
{
    const int dirt_at[3] = { 2, 10, 2 };
    int x, z, n = 0;

    fresh();
    for (z = 0; z < 6; z++)
        for (x = 0; x < 6; x++)
            world_set(&s_w, x, 10, z, (x + z) % 2 ? BLOCK_DIRT : BLOCK_GLASS);
    world_set(&s_w, 9, 10, 9, BLOCK_DIRT); /* outside the box */
    mark(0, 10, 0, 4, 10, 4);
    act(BREQ_REPLACE, BLOCK_STONE, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_NO_AIM); /* which block to replace: the one aimed at */
    act(BREQ_REPLACE, BLOCK_STONE, dirt_at);
    CHECK_EQ_INT(world_get(&s_w, 2, 10, 2), BLOCK_GLASS); /* (2+2) even: glass, the aim's block */
    CHECK_EQ_INT(run(), 13); /* the glass in the 5 by 5: 13 cells */
    for (z = 0; z <= 4; z++)
        for (x = 0; x <= 4; x++)
            n += world_get(&s_w, x, 10, z) == ((x + z) % 2 ? BLOCK_DIRT : BLOCK_STONE);
    CHECK_EQ_INT(n, 25); /* dirt untouched, glass now stone */
    CHECK_EQ_INT(world_get(&s_w, 5, 10, 1), BLOCK_GLASS); /* outside the box: untouched */
    CHECK_EQ_INT(world_get(&s_w, 9, 10, 9), BLOCK_DIRT);
    act(BREQ_UNDO, 0, NULL);
    CHECK_EQ_INT(run(), 13);
    CHECK_EQ_INT(world_get(&s_w, 2, 10, 2), BLOCK_GLASS);
}

static void bs_mirror(void)
{
    const int at[3] = { 10, 9, 10 };

    fresh();
    act(BREQ_MIRROR, 0, NULL);
    CHECK_EQ_INT(s_b.note, BNOTE_EMPTY_CLIP);
    world_set(&s_w, 0, 10, 0, BLOCK_STONE); /* the low-x, low-z corner */
    world_set(&s_w, 2, 10, 0, BLOCK_DIRT);  /* the high-x end */
    world_set(&s_w, 0, 11, 1, BLOCK_GLASS); /* high z, up one */
    mark(0, 10, 0, 2, 11, 1);
    act(BREQ_COPY, 0, NULL);
    act_axis(BREQ_MIRROR, 0, NULL, 0); /* facing along x: flipped along x */
    CHECK_EQ_INT(s_b.note, BNOTE_MIRRORED);
    act(BREQ_PASTE, 0, at);
    run();
    CHECK_EQ_INT(world_get(&s_w, 12, 10, 10), BLOCK_STONE);
    CHECK_EQ_INT(world_get(&s_w, 10, 10, 10), BLOCK_DIRT);
    CHECK_EQ_INT(world_get(&s_w, 12, 11, 11), BLOCK_GLASS);
    CHECK_EQ_INT(world_get(&s_w, 10, 11, 11), BLOCK_AIR);
    act_axis(BREQ_MIRROR, 0, NULL, 0); /* twice: as it was */
    act_axis(BREQ_MIRROR, 0, NULL, 2); /* facing along z: flipped along z */
    act(BREQ_PASTE, 0, at);
    run();
    CHECK_EQ_INT(world_get(&s_w, 10, 10, 11), BLOCK_STONE);
    CHECK_EQ_INT(world_get(&s_w, 12, 10, 11), BLOCK_DIRT);
    CHECK_EQ_INT(world_get(&s_w, 10, 11, 10), BLOCK_GLASS);
    CHECK_EQ_INT(world_get(&s_w, 10, 10, 10), BLOCK_AIR);
    { char t[32]; build_note_text(&s_b, t); CHECK_EQ_INT(strcmp(t, "MIRRORED FRONT TO BACK"), 0); }
}

static void bs_survival(void)
{
    const int at[3] = { 2, 10, 2 };
    BuildReq r;
    int busy = 0;

    fresh();
    mark(C, CY, C, C + 3, CY, C);
    s_b.has_clip = true;
    s_b.clip_dim[0] = s_b.clip_dim[1] = s_b.clip_dim[2] = 1;
    s_b.clip[0] = BLOCK_STONE;
    s_b.note = BNOTE_NONE;
    for (r = BREQ_UNDO + 1; r < BREQ_COUNT; r++) {
        s_b.req = r;
        build_act(&s_b, &s_w, GAMEMODE_SURVIVAL, (BuildAim){ true, at[0], at[1], at[2], 0 }, BLOCK_STONE);
        busy += build_busy(&s_b);
    }
    CHECK_EQ_INT(busy, 0); /* only in creative */
    CHECK_EQ_INT(s_b.note, BNOTE_NONE);
    CHECK_EQ_INT(count_of(BLOCK_STONE), 0);
}

void test_build_shapes(void)
{
    bs_sphere();
    bs_circle();
    bs_replace();
    bs_mirror();
    bs_survival();
}
