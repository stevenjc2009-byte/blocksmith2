#include "light.h"
#include "light_sky.h"
#include "mesh_bands.h"
#include "meshes.h"
#include "seed.h"
#include "test.h"
#include "test_mesh_edit.h"

/* OPT-4 (12-06): an edit rebuilds only the bands of a chunk's mesh it can
 * change (mesh_bands.h) and every mesh in view must then be exactly what a
 * fresh whole build of the edited world gives, band offsets too
 * (test_mesh_edit.c's mesh_edit_wrong()). The edits light can carry far up
 * and down a column: a torch at the foot of a deep shaft (its light goes
 * up the shaft, over a band), a high roof over the ground with a hole
 * broken in it (the sky falls through more than a band of air). Each must
 * take the part rebuild (meshes_part_count()), not a whole one. */

static int p_top(const World *w, int x, int z)
{
    int y;

    for (y = WORLD_HEIGHT - 1; y > 0; y--)
        if (world_get(w, x, y, z) != BLOCK_AIR)
            return y;
    return 0;
}

/* Set the block as hand.c does (meshes_rebuild_cell()); true if a part rebuild ran. */
static bool p_edit(World *w, int x, int y, int z, int block)
{
    int was = meshes_part_count();

    world_set(w, x, y, z, block);
    CHECK_EQ_INT(meshes_rebuild_cell(w, x, y, z), 1);
    return meshes_part_count() > was;
}

static void p_check(const char *what)
{
    printf("mpart: %s\n", what);
    CHECK_EQ_INT(mesh_edit_settle() >= 0, 1);
    CHECK_EQ_INT(mesh_edit_wrong(), 0);
}

static void p_rows(World *w)
{
    int rows[2], y = p_top(w, 6, 6) + 1, roof = 0, x, z;

    mesh_bands_rows(w, 6, y, 6, rows); /* in the open: torch light's reach each way */
    CHECK_EQ_INT(rows[0] % MESH_BAND_ROWS == 0 && rows[1] % MESH_BAND_ROWS == 0, 1);
    CHECK_EQ_INT(rows[0] <= y - LIGHT_REACH - 2, 1);
    CHECK_EQ_INT(rows[1] >= y + LIGHT_REACH + 2, 1);
    for (z = -4; z < 20; z++)
        for (x = -4; x < 20; x++)
            if (p_top(w, x, z) > roof)
                roof = p_top(w, x, z);
    roof += 24;
    world_set(w, 4, roof, 4, BLOCK_STONE); /* a lone block high over the ground */
    mesh_bands_rows(w, 4, roof, 4, rows);  /* its shade falls to the ground */
    CHECK_EQ_INT(rows[0] <= p_top(w, 4, 4) - 1 - LIGHT_SKY_REACH, 1);
    world_set(w, 4, roof, 4, BLOCK_AIR);
}

/* Edits the old list will not do for (meshes_job_part()): built whole. */
static void p_whole_cases(World *w, int top, int roof)
{
    /* The stream's job on the chunk (a block set far up with no rebuild,
     * the chunk marked to build again): the old list lacks it. (Its part
     * would be drawn till the job is built again: the edit is whole now.) */
    world_set(w, 3, top + 10, 3, BLOCK_STONE);
    CHECK_EQ_INT(mesh_edit_job_begun(0, 0), 1);
    CHECK_EQ_INT(p_edit(w, 8, 11, 8, BLOCK_AIR), 0);
    p_check("an edit while the stream's job is on the chunk");
    /* Waiting since an edit beside it (chunk 1's block against the roof's
     * edge hides the roof's east face): the old list still has that face,
     * far over this edit's bands, and nothing would build it again. */
    CHECK_EQ_INT(world_get(w, 15, roof, 8) == BLOCK_STONE && world_get(w, 16, roof, 8) == BLOCK_AIR, 1);
    CHECK_EQ_INT(p_edit(w, 16, roof, 8, BLOCK_STONE), 1);
    CHECK_EQ_INT(p_edit(w, 8, 11, 8, BLOCK_STONE), 0);
    p_check("an edit to a chunk waiting since an edit beside it");
    /* Many blocks changed, told by one meshes_rebuild_around() (a build
     * job's chunk, the server setting a chunk's edits again): whole. */
    world_set(w, 4, 20, 4, BLOCK_GLASS);
    world_set(w, 4, roof - 2, 4, BLOCK_GLASS); /* over the rows round y 64 */
    CHECK_EQ_INT(roof - 2 >= WORLD_HEIGHT / 2 + 16, 1); /* the cell rows of y 64 end at 80 */
    CHECK_EQ_INT(meshes_rebuild_around(w, 8, WORLD_HEIGHT / 2, 8), 1);
    p_check("many blocks, one meshes_rebuild_around()");
}

void test_mesh_part(void)
{
    World *w = mesh_edit_world();
    uint32_t seed = 0;
    int y, top, roof = 0, x, z, parts = 0, n = 0;

    CHECK_EQ_INT(seed_from_text("2026", &seed), 1);
    world_init(w, seed);
    CHECK_EQ_INT(mesh_edit_settle() >= 0, 1);
    p_rows(w);
    top = p_top(w, 8, 8);
    for (y = top; y >= 12; y--, n++) /* a shaft dug down, a block at a time */
        parts += p_edit(w, 8, y, 8, BLOCK_AIR);
    CHECK_EQ_INT(parts, n);
    p_check("a shaft dug 50 deep");
    CHECK_EQ_INT(p_edit(w, 8, 12, 8, BLOCK_TORCH), 1);
    p_check("torch at the shaft's foot, its light up the shaft");
    CHECK_EQ_INT(p_edit(w, 8, 12, 8, BLOCK_AIR), 1);
    p_check("torch taken out");
    CHECK_EQ_INT(p_edit(w, 9, 30, 8, BLOCK_AIR), 1);
    p_check("the shaft's wall broken");
    for (z = -4; z < 20; z++)
        for (x = -4; x < 20; x++)
            if (p_top(w, x, z) > roof)
                roof = p_top(w, x, z);
    roof += 24;
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            world_set(w, x, roof, z, BLOCK_STONE);
    meshes_free(); /* built whole anew, roof and all */
    p_check("a roof 24 over the ground");
    CHECK_EQ_INT(p_edit(w, 5, roof, 5, BLOCK_AIR), 1);
    p_check("a hole in the roof, the sky down to the ground");
    CHECK_EQ_INT(p_edit(w, 5, roof, 5, BLOCK_STONE), 1);
    p_check("the hole plugged");
    /* In the dark under the roof: a torch in a niche in the shaft's wall,
     * on stone, its light down the shaft past the sky's reach under it. */
    CHECK_EQ_INT(p_edit(w, 9, 40, 8, BLOCK_STONE), 1);
    CHECK_EQ_INT(p_edit(w, 9, 41, 8, BLOCK_AIR), 1);
    p_check("a niche in the shaft's wall");
    CHECK_EQ_INT(p_edit(w, 9, 41, 8, BLOCK_TORCH), 1);
    p_check("a torch in the niche, its light down the shaft");
    CHECK_EQ_INT(p_edit(w, 9, 41, 8, BLOCK_AIR), 1);
    p_check("the niche's torch taken out");
    p_whole_cases(w, top, roof);
}
