#include <string.h>

#include "mesh_edits.h"

/* opt-mesh (12-02): the chunks an edit leaves to rebuild (mesh_edits.h). */

void mesh_edits_clear(MeshEdits *q)
{
    q->n = 0;
}

static int find(const MeshEdits *q, int cx, int cz)
{
    int k;

    for (k = 0; k < q->n; k++)
        if (q->at[k][0] == cx && q->at[k][1] == cz)
            return k;
    return -1;
}

bool mesh_edits_add(MeshEdits *q, int cx, int cz)
{
    if (find(q, cx, cz) >= 0)
        return true;
    if (q->n >= MESH_EDITS_MAX)
        return false;
    q->at[q->n][0] = cx;
    q->at[q->n][1] = cz;
    q->n++;
    return true;
}

void mesh_edits_remove(MeshEdits *q, int cx, int cz)
{
    int k = find(q, cx, cz);

    if (k < 0)
        return;
    memmove(q->at[k], q->at[k + 1], (size_t)(q->n - k - 1) * sizeof q->at[0]);
    q->n--;
}

bool mesh_edits_take(MeshEdits *q, int at[2])
{
    if (q->n == 0)
        return false;
    at[0] = q->at[0][0];
    at[1] = q->at[0][1];
    mesh_edits_remove(q, at[0], at[1]);
    return true;
}

int mesh_edits_plan(MeshEdits *q, const int touched[WORLD_TOUCHED_MAX][2], int n,
                    int now[WORLD_TOUCHED_MAX][2])
{
    int m = 0, k;

    for (k = 0; k < n; k++) {
        int cx = touched[k][0], cz = touched[k][1];

        if (k == 0 || !mesh_edits_add(q, cx, cz)) {
            mesh_edits_remove(q, cx, cz);
            now[m][0] = cx;
            now[m][1] = cz;
            m++;
        }
    }
    return m;
}
