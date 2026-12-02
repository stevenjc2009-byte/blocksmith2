#include "mesh_edits.h"
#include "test.h"
#include "world.h"

/* opt-mesh (12-02), OPT-11: an edit rebuilds only its own chunk at once;
 * the others it touched wait, one rebuilt a frame (mesh_edits.h). */

static World s_w;

/* The chunk the plan rebuilds now, and the frames after: n frames. */
static int frame_of(MeshEdits *q, int cx, int cz, int frames)
{
    int f, at[2];

    for (f = 1; f <= frames; f++)
        if (mesh_edits_take(q, at) && at[0] == cx && at[1] == cz)
            return f;
    return -1;
}

/* An edit at a corner block of chunk (0, 0): its own now, the x side the
 * next frame, the z side the one after, the corner chunk last. */
static void corner_edit(void)
{
    int touched[WORLD_TOUCHED_MAX][2], now[WORLD_TOUCHED_MAX][2], n, m;
    MeshEdits q;

    mesh_edits_clear(&q);
    n = world_touched_chunks(&s_w, 0, 0, touched); /* block (0, 0): chunk (0, 0)'s north-west corner */
    CHECK_EQ_INT(n, 4);
    m = mesh_edits_plan(&q, touched, n, now);
    CHECK_EQ_INT(m, 1);
    CHECK_EQ_INT(now[0][0] == 0 && now[0][1] == 0, 1);
    CHECK_EQ_INT(q.n, 3);
    CHECK_EQ_INT(frame_of(&q, -1, 0, 1), 1);  /* across x: the next frame */
    CHECK_EQ_INT(frame_of(&q, 0, -1, 1), 1);  /* across z: the one after */
    CHECK_EQ_INT(frame_of(&q, -1, -1, 1), 1); /* the corner: last */
    CHECK_EQ_INT(q.n, 0);
}

/* A block in the middle of a chunk touches only its own: nothing waits. */
static void middle_edit(void)
{
    int touched[WORLD_TOUCHED_MAX][2], now[WORLD_TOUCHED_MAX][2], n;
    MeshEdits q;

    mesh_edits_clear(&q);
    n = world_touched_chunks(&s_w, 8, 8, touched);
    CHECK_EQ_INT(mesh_edits_plan(&q, touched, n, now), 1);
    CHECK_EQ_INT(q.n, 0);
}

/* Two edits: a chunk waits once; one rebuilt now for its own edit waits
 * no more; the order stays first come, first rebuilt. */
static void two_edits(void)
{
    int touched[WORLD_TOUCHED_MAX][2], now[WORLD_TOUCHED_MAX][2], n, at[2];
    MeshEdits q;

    mesh_edits_clear(&q);
    n = world_touched_chunks(&s_w, 15, 8, touched); /* east edge of (0, 0): (1, 0) waits */
    mesh_edits_plan(&q, touched, n, now);
    n = world_touched_chunks(&s_w, 15, 9, touched); /* again: still once */
    mesh_edits_plan(&q, touched, n, now);
    CHECK_EQ_INT(q.n, 1);
    n = world_touched_chunks(&s_w, 8, 15, touched); /* south edge: (0, 1) waits after */
    mesh_edits_plan(&q, touched, n, now);
    CHECK_EQ_INT(q.n, 2);
    n = world_touched_chunks(&s_w, 16, 8, touched); /* west edge of (1, 0): (1, 0) now, (0, 0) waits */
    CHECK_EQ_INT(mesh_edits_plan(&q, touched, n, now), 1);
    CHECK_EQ_INT(now[0][0] == 1 && now[0][1] == 0, 1);
    CHECK_EQ_INT(q.n, 2);
    CHECK_EQ_INT(mesh_edits_take(&q, at) && at[0] == 0 && at[1] == 1, 1);
    CHECK_EQ_INT(mesh_edits_take(&q, at) && at[0] == 0 && at[1] == 0, 1);
    CHECK_EQ_INT(mesh_edits_take(&q, at), 0);
}

/* A full list: what does not fit is rebuilt now, as before. */
static void full(void)
{
    int touched[WORLD_TOUCHED_MAX][2], now[WORLD_TOUCHED_MAX][2], n, k;
    MeshEdits q;

    mesh_edits_clear(&q);
    for (k = 0; k < MESH_EDITS_MAX; k++)
        CHECK_EQ_INT(mesh_edits_add(&q, 100 + k, 100), 1);
    CHECK_EQ_INT(mesh_edits_add(&q, 99, 99), 0);
    n = world_touched_chunks(&s_w, 0, 0, touched);
    CHECK_EQ_INT(mesh_edits_plan(&q, touched, n, now), 4);
    CHECK_EQ_INT(now[1][0] == -1 && now[1][1] == 0 && now[3][0] == -1 && now[3][1] == -1, 1);
    CHECK_EQ_INT(q.n, MESH_EDITS_MAX);
}

void test_mesh_edits(void)
{
    test_world_cleared(&s_w);
    corner_edit();
    middle_edit();
    two_edits();
    full();
    world_release(&s_w);
}
