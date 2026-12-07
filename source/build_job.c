#include "build.h"

#include <stdlib.h>

#include "block.h"
#include "world_coords.h"

/* The build tools' edits, a batch a frame (build.h, row 9-12). */

/* Floor division by a positive d. */
static long long fdiv(long long n, long long d)
{
    long long q = n / d;

    return (n % d != 0 && n < 0) ? q - 1 : q;
}

int build_line_len(const int a[3], const int b[3])
{
    int k, n = 0;

    for (k = 0; k < 3; k++)
        if (abs(b[k] - a[k]) > n)
            n = abs(b[k] - a[k]);
    return n + 1;
}

void build_line_point(const int a[3], const int b[3], int i, int out[3])
{
    int n = build_line_len(a, b) - 1, k;

    for (k = 0; k < 3; k++) /* a + round(d * i / n), halves up */
        out[k] = n == 0 ? a[k] : a[k] + (int)fdiv(2LL * (b[k] - a[k]) * i + n, 2LL * n);
}

/* Cell idx of a box with sizes dim (y innermost, then x, then z). */
static void cell_of(int idx, const int dim[3], int out[3])
{
    out[1] = idx % dim[1];
    out[0] = (idx / dim[1]) % dim[0];
    out[2] = idx / (dim[1] * dim[0]);
}

/* Write block at (x, y, z) if the world can hold it there, recording a
 * change at out[n]. The world's floor (y 0) is never made air. */
static int put(Build *bd, World *w, int x, int y, int z, int block, int out[BUILD_BATCH][3], int n)
{
    if (y < 0 || y >= WORLD_HEIGHT || (y == 0 && block == BLOCK_AIR))
        return n;
    if (world_get(w, x, y, z) == block)
        return n;
    if (world_chunk(w, block_to_chunk(x), block_to_chunk(z)) == NULL)
        return n; /* its chunk is not loaded */
    build_undo_keep(bd, w, x, y, z); /* BUILD-1: what was there */
    world_set(w, x, y, z, block);
    out[n][0] = x;
    out[n][1] = y;
    out[n][2] = z;
    return n + 1;
}

int build_step(Build *bd, World *w, int out[BUILD_BATCH][3])
{
    BuildJob *j = &bd->job;
    int dim[3], c[3], n = 0, end, k;

    if (j->op == BOP_NONE)
        return 0;
    end = j->pos + BUILD_BATCH;
    if (end > j->total)
        end = j->total;
    for (k = 0; k < 3; k++)
        dim[k] = j->hi[k] - j->lo[k] + 1;
    for (; j->pos < end; j->pos++) {
        if (j->op == BOP_LINE) {
            build_line_point(j->a, j->b, j->pos, c);
            n = put(bd, w, c[0], c[1], c[2], j->block, out, n);
            continue;
        }
        if (j->op == BOP_UNDO) {
            n += build_undo_put(bd, w, j->pos, out[n]);
            continue;
        }
        cell_of(j->pos, dim, c);
        for (k = 0; k < 3; k++)
            c[k] += j->lo[k];
        if ((j->op == BOP_SPHERE || j->op == BOP_HOLLOW || j->op == BOP_CIRCLE) && !build_shape_has(j, c))
            continue; /* BUILD-3: outside the shape */
        if (j->op == BOP_REPLACE && world_get(w, c[0], c[1], c[2]) != j->from)
            continue; /* BUILD-3: not the block replaced */
        if (j->op == BOP_WALL && c[0] != j->lo[0] && c[0] != j->hi[0] && c[2] != j->lo[2] &&
            c[2] != j->hi[2])
            continue; /* inside: not a wall */
        n = put(bd, w, c[0], c[1], c[2], j->op == BOP_PASTE ? bd->clip[j->pos] : j->block, out, n);
    }
    if (j->pos >= j->total) {
        if (j->op == BOP_UNDO)
            build_undo_done(bd);
        else
            build_undo_end(bd);
        j->op = BOP_NONE;
    }
    return n;
}
