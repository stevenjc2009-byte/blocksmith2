#include <math.h>
#include <string.h>

#include "block.h"
#include "block_door.h"
#include "save_creatures.h"
#include "save_internal.h"
#include "structure_templates.h"
#include "test.h"
#include "test_pet.h"
#include "trade.h"
#include "vill.h"
#include "vill_work.h"

/* vil- group: a villager's job comes from a work block near its home
 * (vill_work.h): the nearest free one, one villager to a block, none near
 * means jobless (no trades), placing or breaking one re-assigns, and
 * village generation puts one in each house. */

#define FRAME (1.0f / 30.0f)
#define FLOOR_Y 11 /* feet; the test world's grass is at 10 */

static Creature *vill_at(int i, float x, float z, int job, int house)
{
    Creature *c = vill_make(&pt_cs, &pt_w, (int)floorf(x), (int)floorf(z), job, house, 100u + (uint32_t)i);

    return c;
}

static void put(int x, int y, int z, int block)
{
    world_set(&pt_w, x, y, z, block);
}

static void work_blocks(void)
{
    int b, n_wool = 0, other_ok = 0;

    CHECK_EQ_INT(vill_work_job(BLOCK_HAY_BALE), VILL_GROWER);
    CHECK_EQ_INT(vill_work_job(BLOCK_BOOKSHELF), VILL_SCRIBE);
    for (b = BLOCK_FURNACE; b <= BLOCK_FURNACE_NORTH; b++)
        CHECK_EQ_INT(vill_work_job(b), VILL_FORGER); /* whichever way it faces */
    for (b = BLOCK_WOOL_WHITE; b <= BLOCK_WOOL_BLACK; b++)
        n_wool += vill_work_job(b) == VILL_HERDER;
    CHECK_EQ_INT(n_wool, BLOCK_WOOL_BLACK - BLOCK_WOOL_WHITE + 1);
    for (b = BLOCK_AIR; b < BLOCK_COUNT; b++) { /* nothing else is one */
        bool is = b == BLOCK_HAY_BALE || b == BLOCK_BOOKSHELF || block_is_furnace(b) ||
                  (b >= BLOCK_WOOL_WHITE && b <= BLOCK_WOOL_BLACK);

        other_ok += (vill_work_job(b) >= 0) == is;
    }
    CHECK_EQ_INT(other_ok, BLOCK_COUNT);
    for (b = 0; b < VILL_JOBS; b++)
        CHECK_EQ_INT(vill_work_job(vill_work_block(b)), b); /* each job's block asks for that job */
}

/* The job from the block, the nearest of two, reach, and re-assigning. */
static void jobs_from_blocks(void)
{
    Creature *c;
    int k, x = 8, z = 8;

    pt_world(0x7121u);
    c = vill_at(0, (float)x, (float)z, VILL_JOBLESS, 0);
    CHECK_EQ_INT(c != NULL, 1);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_JOBLESS); /* no work block: jobless */
    put(x + 1, FLOOR_Y, z, BLOCK_HAY_BALE);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_GROWER);
    /* Two in reach: the nearer. */
    put(x + 3, FLOOR_Y, z, BLOCK_BOOKSHELF);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_GROWER);
    put(x + 1, FLOOR_Y, z, BLOCK_AIR); /* broken: the other, as it is the only one left */
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_SCRIBE);
    put(x - 2, FLOOR_Y, z, BLOCK_FURNACE_WEST); /* a nearer one placed: its job */
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_FORGER);
    put(x - 2, FLOOR_Y, z, BLOCK_AIR);
    put(x + 3, FLOOR_Y, z, BLOCK_AIR); /* none left: jobless again */
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_JOBLESS);
    put(x, FLOOR_Y, z + 2, BLOCK_WOOL_RED);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_HERDER);
    put(x, FLOOR_Y, z + 2, BLOCK_AIR);
    /* Reach: VILL_WORK_REACH across, down one, up VILL_WORK_UP; not farther. */
    for (k = 0; k < 6; k++) {
        static const int dx[6] = { VILL_WORK_REACH, VILL_WORK_REACH + 1, 0, 0, 0, 0 };
        static const int dy[6] = { 0, 0, VILL_WORK_UP, VILL_WORK_UP + 1, -VILL_WORK_DOWN, -VILL_WORK_DOWN - 1 };
        static const int want[6] = { 1, 0, 1, 0, 1, 0 };

        put(x + dx[k], FLOOR_Y + dy[k], z, BLOCK_HAY_BALE);
        vills_assign(&pt_cs, &pt_w);
        CHECK_EQ_INT(c->collar == VILL_GROWER, want[k]);
        put(x + dx[k], FLOOR_Y + dy[k], z, k == 4 ? BLOCK_GRASS : BLOCK_AIR);
        if (k == 5)
            put(x, FLOOR_Y - 2, z, BLOCK_STONE);
    }
    put(x, FLOOR_Y - 1, z, BLOCK_GRASS);
    /* A non-work block does nothing. */
    put(x + 1, FLOOR_Y, z, BLOCK_CRAFTING_TABLE);
    put(x - 1, FLOOR_Y, z, BLOCK_CHEST);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_JOBLESS);
}

/* One villager to a work block, the nearer taking it whichever comes first. */
static void one_to_a_block(void)
{
    Creature *far_one, *near_one, *a, *b, *d;

    pt_world(0x7122u);
    far_one = vill_at(0, 5.0f, 8.0f, VILL_JOBLESS, 0); /* lower index, farther */
    near_one = vill_at(1, 8.0f, 8.0f, VILL_JOBLESS, 1);
    put(9, FLOOR_Y, 8, BLOCK_HAY_BALE);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(near_one->collar, VILL_GROWER);
    CHECK_EQ_INT(far_one->collar, VILL_JOBLESS); /* the same block never twice */
    /* A second block: the other takes it. */
    put(4, FLOOR_Y, 8, BLOCK_BOOKSHELF);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(near_one->collar, VILL_GROWER);
    CHECK_EQ_INT(far_one->collar, VILL_SCRIBE);
    /* The hay bale broken: the near one takes the bookshelf only if it is nearer
     * to it than the farther one (4 blocks and 1). */
    put(9, FLOOR_Y, 8, BLOCK_AIR);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(far_one->collar, VILL_SCRIBE);
    CHECK_EQ_INT(near_one->collar, VILL_JOBLESS);
    /* Three villagers, one block: exactly one has the job. */
    pt_world(0x7123u);
    a = vill_at(0, 8.0f, 8.0f, VILL_JOBLESS, 0);
    b = vill_at(1, 9.0f, 8.0f, VILL_JOBLESS, 1);
    d = vill_at(2, 10.0f, 8.0f, VILL_JOBLESS, 2);
    put(11, FLOOR_Y, 8, BLOCK_FURNACE);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(d->collar, VILL_FORGER); /* the nearest */
    CHECK_EQ_INT(a->collar == VILL_JOBLESS && b->collar == VILL_JOBLESS, 1);
    /* Nearest pair first overall: A at 8, B at 11; hay at 9 (A 1, B 2), books at 12 (A 4, B 1). */
    pt_world(0x7124u);
    a = vill_at(0, 8.0f, 8.0f, VILL_JOBLESS, 0);
    b = vill_at(1, 11.0f, 8.0f, VILL_JOBLESS, 1);
    put(9, FLOOR_Y, 8, BLOCK_HAY_BALE);
    put(12, FLOOR_Y, 8, BLOCK_BOOKSHELF);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(a->collar, VILL_GROWER);
    CHECK_EQ_INT(b->collar, VILL_SCRIBE);
    /* The same however they are numbered. */
    pt_world(0x7125u);
    b = vill_at(0, 11.0f, 8.0f, VILL_JOBLESS, 1);
    a = vill_at(1, 8.0f, 8.0f, VILL_JOBLESS, 0);
    put(9, FLOOR_Y, 8, BLOCK_HAY_BALE);
    put(12, FLOOR_Y, 8, BLOCK_BOOKSHELF);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(a->collar, VILL_GROWER);
    CHECK_EQ_INT(b->collar, VILL_SCRIBE);
}

/* The home point is the cell inside the doorway when the village is known,
 * not where the villager stands; a villager whose land is not all loaded
 * keeps its job. */
static void home_and_land(void)
{
    static VillagePlan p;
    uint32_t seed = 0x7126u;
    float ox, oz, ix, iz;
    Creature *c, *e, *edge;

    pt_world(seed);
    memset(&p, 0, sizeof p);
    p.valid = true;
    p.cx = 8;
    p.cz = 8;
    p.b[0].tmpl = TMPL_WELL;
    p.b[1].tmpl = TMPL_HOUSE_SMALL;
    p.b[1].width = p.b[1].depth = 5;
    p.b[1].fy = FLOOR_Y - 1;
    p.b[2].tmpl = TMPL_HUT;
    p.b[2].rot = 2;
    p.b[2].x0 = 14;
    p.b[2].z0 = 2;
    p.b[2].width = p.b[2].depth = 4;
    p.b[2].fy = FLOOR_Y - 1;
    p.nbuild = 3;
    village_cache_put(seed, 0, 0, &p);
    CHECK_EQ_INT(vill_home(&p, 1, &ox, &oz, &ix, &iz), 1);
    c = vill_at(0, 8.0f, 8.0f, VILL_JOBLESS, 1); /* stands in the middle, home at (ix, iz) */
    e = vill_at(1, 8.0f, 9.0f, VILL_JOBLESS, 2); /* the hut's: its home is elsewhere */
    CHECK_EQ_INT(fabsf(ix - 8.0f) > (float)VILL_WORK_REACH + 1.0f || fabsf(iz - 8.0f) > (float)VILL_WORK_REACH + 1.0f, 1);
    put((int)floorf(ix) + 1, FLOOR_Y, (int)floorf(iz), BLOCK_BOOKSHELF); /* beside its house's in spot */
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(c->collar, VILL_SCRIBE);
    CHECK_EQ_INT(e->collar, VILL_JOBLESS); /* near the bookshelf's block, not its own home */
    /* Land: a villager 3 blocks from the loaded land's side, a work block on the loaded side. */
    pt_world(seed + 1);
    edge = vill_at(0, (float)HI - 2.0f, 8.0f, VILL_GROWER, 0); /* its reach takes in an unloaded chunk */
    CHECK_EQ_INT(edge != NULL, 1);
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(edge->collar, VILL_GROWER); /* kept, not made jobless */
    edge->x -= 10.0f; /* its reach all loaded now: nothing near, jobless */
    vills_assign(&pt_cs, &pt_w);
    CHECK_EQ_INT(edge->collar, VILL_JOBLESS);
}

/* No trades without a job; the cadence of vills_step(); vills_keep() waits for the first look. */
static void cadence_and_trades(void)
{
    static VillagePlan p;
    uint32_t seed = 0x7127u;
    Creature *c;
    int k, n;
    float ox, oz, ix, iz;

    pt_world(seed);
    c = vill_at(0, 8.0f, 8.0f, VILL_JOBLESS, 0);
    CHECK_EQ_INT(c != NULL, 1);
    CHECK_EQ_INT(trade_offers(VILL_JOBLESS, &n) == NULL && n == 0, 1); /* jobless: nothing to trade */
    /* vills_step() looks at once the first time, then each VILL_JOB_EVERY. */
    put(9, FLOOR_Y, 8, BLOCK_HAY_BALE);
    vills_step(&pt_cs, &pt_w, false, -1, 0.0f, 0.0f, FRAME);
    CHECK_EQ_INT(c->collar, VILL_GROWER);
    put(9, FLOOR_Y, 8, BLOCK_AIR);
    for (k = 0; k < (int)(VILL_JOB_EVERY / FRAME) - 3; k++)
        vills_step(&pt_cs, &pt_w, false, -1, 0.0f, 0.0f, FRAME);
    CHECK_EQ_INT(c->collar, VILL_GROWER); /* not looked yet */
    for (k = 0; k < 6; k++)
        vills_step(&pt_cs, &pt_w, false, -1, 0.0f, 0.0f, FRAME);
    CHECK_EQ_INT(c->collar, VILL_JOBLESS); /* looked: the block is gone */
    /* A new villager is made jobless and has its job at the first step. */
    pt_world(seed + 1);
    memset(&p, 0, sizeof p);
    p.valid = true;
    p.cx = 8;
    p.cz = 8;
    p.b[0].tmpl = TMPL_WELL;
    p.b[1].tmpl = TMPL_HOUSE_SMALL;
    p.b[1].width = p.b[1].depth = 5;
    p.b[1].fy = FLOOR_Y - 1;
    p.nbuild = 2;
    village_cache_put(seed + 1, 0, 0, &p);
    CHECK_EQ_INT(vill_home(&p, 1, &ox, &oz, &ix, &iz), 1);
    put((int)floorf(ix) + 1, FLOOR_Y, (int)floorf(iz), BLOCK_HAY_BALE);
    n = 0;
    for (k = 0; k < 49; k++)
        n += vills_keep(&pt_cs, &pt_w, -20.5f, -20.5f);
    CHECK_EQ_INT(n, 1);
    for (k = 0; k < CREATURE_MAX && !(vill_is(&pt_cs.c[k])); k++)
        ;
    CHECK_EQ_INT(pt_cs.c[k].collar, VILL_JOBLESS);
    vills_step(&pt_cs, &pt_w, false, -1, 0.0f, 0.0f, FRAME);
    CHECK_EQ_INT(pt_cs.c[k].collar, VILL_GROWER);
}

/* Village generation: a work block in each house, beside the cell inside the
 * doorway, the n-th doored house's the one of vill_house_job(); the job mix
 * is kept; then the villagers made there take those jobs. */
#define CV_W ((SMALL_CHUNKS) * CHUNK_SIZE)

static uint8_t s_cells[CV_W * CV_W * WORLD_HEIGHT];
static VillagePlan s_gen;

static void house(int i, int tmpl, int rot, int x0, int z0)
{
    const Template *t = template_get(tmpl);
    VillageBuilding *b = &s_gen.b[i];
    int k;

    b->tmpl = (uint8_t)tmpl;
    b->rot = (uint8_t)rot;
    b->x0 = x0;
    b->z0 = z0;
    struct_footprint(t->w, t->d, rot, &b->width, &b->depth);
    b->fy = FLOOR_Y - 1;
    b->clear_top = FLOOR_Y + 9;
    for (k = 0; k < VILLAGE_COLS; k++)
        b->gh[k] = FLOOR_Y - 1;
}

static int count_work(const VillageBuilding *b, int *x, int *y, int *z)
{
    int lx, ly, lz, n = 0;

    for (ly = b->fy; ly <= b->clear_top; ly++)
        for (lz = 0; lz < b->depth; lz++)
            for (lx = 0; lx < b->width; lx++) {
                int blk = s_cells[((size_t)ly * CV_W + (size_t)(b->z0 - LO + lz)) * CV_W + (size_t)(b->x0 - LO + lx)];

                if (vill_work_job(blk) >= 0) {
                    *x = b->x0 + lx;
                    *y = ly;
                    *z = b->z0 + lz;
                    n++;
                }
            }
    return n;
}

static void generation(void)
{
    uint32_t seed = 0x7128u;
    StructCanvas cv;
    int i, n = 0, x = 0, y = 0, z = 0, mix[VILL_JOBS] = { 0 }, kinds = 0, made, k;
    float ox, oz, ix, iz;

    pt_world(seed);
    memset(s_cells, 0, sizeof s_cells);
    memset(&s_gen, 0, sizeof s_gen);
    cv.cells = s_cells;
    cv.x0 = LO;
    cv.z0 = LO;
    cv.w = CV_W;
    cv.d = CV_W;
    s_gen.valid = true;
    s_gen.cx = 8;
    s_gen.cz = 8;
    house(0, TMPL_WELL, 0, 7, 7);
    house(1, TMPL_HOUSE_SMALL, 0, 0, 0);
    house(2, TMPL_HUT, 2, 14, 2);
    house(3, TMPL_FARM, 0, 0, 16);
    house(4, TMPL_HOUSE_LARGE, 1, 16, 14);
    house(5, TMPL_HOUSE_SMALL, 3, 20, -20);
    house(6, TMPL_HUT, 1, -20, 6);
    s_gen.nbuild = 7;
    village_apply(&cv, &s_gen);
    for (i = 0; i < s_gen.nbuild; i++) {
        const VillageBuilding *b = &s_gen.b[i];
        int ox2, oz2, got = count_work(b, &x, &y, &z);

        if (!village_door_outside(b, &ox2, &oz2)) {
            CHECK_EQ_INT(got, 0); /* the well and the farm have none */
            continue;
        }
        CHECK_EQ_INT(got, 1); /* one in each house */
        vill_home(&s_gen, i, &ox, &oz, &ix, &iz);
        CHECK_EQ_INT(y, b->fy + 1); /* on the floor */
        /* beside the cell inside the doorway (one step across), the job in turn */
        CHECK_NEAR(fabsf((float)x + 0.5f - ix) + fabsf((float)z + 0.5f - iz), 1.0f, 0.001f);
        CHECK_EQ_INT(vill_work_job(s_cells[((size_t)y * CV_W + (size_t)(z - LO)) * CV_W + (size_t)(x - LO)]),
                     vill_house_job(&s_gen, n));
        mix[vill_house_job(&s_gen, n)]++;
        n++;
    }
    CHECK_EQ_INT(n, 5);
    for (i = 0; i < VILL_JOBS; i++)
        kinds += mix[i] > 0;
    CHECK_EQ_INT(kinds >= 3, 1); /* five houses, three jobs or more */
    /* The villagers made there take those jobs. */
    for (z = LO; z < LO + CV_W; z++)
        for (x = LO; x < LO + CV_W; x++)
            for (y = 11; y <= FLOOR_Y + 9; y++) {
                int blk = s_cells[((size_t)y * CV_W + (size_t)(z - LO)) * CV_W + (size_t)(x - LO)];

                if (blk != BLOCK_AIR)
                    world_set(&pt_w, x, y, z, blk);
            }
    village_cache_put(seed, 0, 0, &s_gen);
    made = 0;
    for (k = 0; k < 49; k++)
        made += vills_keep(&pt_cs, &pt_w, -28.5f, -28.5f);
    CHECK_EQ_INT(made, 5);
    vills_step(&pt_cs, &pt_w, false, -1, 0.0f, 0.0f, FRAME);
    n = 0;
    for (i = 0; i < s_gen.nbuild; i++) {
        int j;

        if (!vill_home(&s_gen, i, &ox, &oz, &ix, &iz))
            continue;
        for (j = 0; j < CREATURE_MAX && !(vill_is(&pt_cs.c[j]) && pt_cs.c[j].owner == i); j++)
            ;
        CHECK_EQ_INT(j < CREATURE_MAX, 1);
        if (j < CREATURE_MAX)
            CHECK_EQ_INT(pt_cs.c[j].collar, vill_house_job(&s_gen, n));
        n++;
    }
}

void test_vill_work(void)
{
    work_blocks();
    jobs_from_blocks();
    one_to_a_block();
    home_and_land();
    cadence_and_trades();
    generation();
}
