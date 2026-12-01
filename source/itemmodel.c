#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "blocktex.h"
#include "itemmodel.h"

#define N BLOCKTEX_TILE
#define H (ITEMMODEL_THICK * 0.5f)

static const uint32_t *s_atlas;
static MeshVertex *s_cache[ITEMMODEL_TILES];
static int s_count[ITEMMODEL_TILES];
static bool s_done[ITEMMODEL_TILES];
static int s_builds;

typedef struct {
    MeshVertex *out;
    int n, max;
    bool over;
} Sink;

static bool opaque(const uint32_t *atlas, int tile, int x, int y)
{
    if (x < 0 || y < 0 || x >= N || y >= N)
        return false;
    return (atlas[((tile / BLOCKTEX_PER_ROW) * N + y) * BLOCKTEX_SIZE + (tile % BLOCKTEX_PER_ROW) * N + x] &
            0xFF) >= 0x80;
}

/* One quad: corners a, b, c, d counter-clockwise from outside, a the
 * picture's bottom left (uv: left u, bottom v, right u, top v). flipu
 * turns the picture round (the back). */
static void quad(Sink *s, const float p[4][3], const float uv[4], bool flipu, float shade)
{
    static const unsigned char order[6] = { 0, 1, 2, 0, 2, 3 };
    float u0 = flipu ? uv[2] : uv[0], u1 = flipu ? uv[0] : uv[2];
    int i;

    if (s->n + 6 > s->max) {
        s->over = true;
        return;
    }
    for (i = 0; i < 6; i++) {
        int k = order[i];
        MeshVertex *v = &s->out[s->n++];

        v->x = p[k][0];
        v->y = p[k][1];
        v->z = p[k][2];
        v->u = (k == 1 || k == 2) ? u1 : u0;
        v->v = k >= 2 ? uv[3] : uv[1];
        v->r = v->g = v->b = shade;
        v->t = 0.0f;
    }
}

static float mx(int x) { return (float)x / N - 0.5f; }
static float my(int y) { return 0.5f - (float)y / N; } /* the top of row y */

/* Front and back of texel columns x0 .. x1 - 1 of rows y0 .. y1 - 1. */
static void faces(Sink *s, int tile, int x0, int x1, int y0, int y1)
{
    float a = mx(x0), b = mx(x1), lo = my(y1), hi = my(y0), uv[4];
    float front[4][3] = { { a, lo, H }, { b, lo, H }, { b, hi, H }, { a, hi, H } };
    float back[4][3] = { { b, lo, -H }, { a, lo, -H }, { a, hi, -H }, { b, hi, -H } };

    blocktex_sub_uv(tile, x0, y0, x1, y1, uv);
    quad(s, front, uv, false, 1.0f);
    quad(s, back, uv, true, 1.0f);
}

/* The vertical edge of texel (x, y) on its left (side -1) or right (+1). */
static void side_edge(Sink *s, int tile, int x, int y, int side)
{
    float e = mx(side < 0 ? x : x + 1), lo = my(y + 1), hi = my(y), uv[4];
    float l[4][3] = { { e, lo, -H }, { e, lo, H }, { e, hi, H }, { e, hi, -H } };
    float r[4][3] = { { e, lo, H }, { e, lo, -H }, { e, hi, -H }, { e, hi, H } };

    blocktex_sub_uv(tile, x, y, x + 1, y + 1, uv);
    quad(s, side < 0 ? l : r, uv, false, ITEMMODEL_EDGE_SHADE);
}

/* The top (up +1) or bottom (-1) edge of texels x0 .. x1 - 1 of row y. */
static void flat_edge(Sink *s, int tile, int x0, int x1, int y, int up)
{
    float a = mx(x0), b = mx(x1), e = up > 0 ? my(y) : my(y + 1), uv[4];
    float t[4][3] = { { a, e, H }, { b, e, H }, { b, e, -H }, { a, e, -H } };
    float d[4][3] = { { a, e, -H }, { b, e, -H }, { b, e, H }, { a, e, H } };

    blocktex_sub_uv(tile, x0, y, x1, y + 1, uv);
    quad(s, up > 0 ? t : d, uv, false, ITEMMODEL_EDGE_SHADE);
}

static void build_full(Sink *s, const uint32_t *atlas, int tile)
{
    int x, y, x0, up;

    for (y = 0; y < N; y++) {
        for (x = 0; x < N; x++) { /* each run of opaque texels in the row */
            if (!opaque(atlas, tile, x, y))
                continue;
            x0 = x;
            while (x + 1 < N && opaque(atlas, tile, x + 1, y))
                x++;
            faces(s, tile, x0, x + 1, y, y + 1);
            side_edge(s, tile, x0, y, -1);
            side_edge(s, tile, x, y, 1);
        }
        for (up = 1; up >= -1; up -= 2) /* edges over and under, as spans of texels */
            for (x = 0; x < N; x++) {
                if (!opaque(atlas, tile, x, y) || opaque(atlas, tile, x, y - up))
                    continue;
                x0 = x;
                while (x + 1 < N && opaque(atlas, tile, x + 1, y) && !opaque(atlas, tile, x + 1, y - up))
                    x++;
                flat_edge(s, tile, x0, x + 1, y, up);
            }
    }
}

int itemmodel_build(const uint32_t *atlas, int tile, MeshVertex *out, int max)
{
    Sink s;
    int x, y;
    bool any = false;

    s.out = out;
    s.n = 0;
    s.max = max;
    s.over = false;
    if (!atlas || tile < 0 || tile >= ITEMMODEL_TILES)
        return 0;
    build_full(&s, atlas, tile);
    if (!s.over)
        return s.n;
    for (y = 0; y < N; y++)
        for (x = 0; x < N; x++)
            any |= opaque(atlas, tile, x, y);
    s.n = 0;
    s.over = false;
    if (any)
        faces(&s, tile, 0, N, 0, N);
    return s.over ? 0 : s.n;
}

void itemmodel_flush(void)
{
    int i;

    for (i = 0; i < ITEMMODEL_TILES; i++) {
        free(s_cache[i]);
        s_cache[i] = NULL;
        s_count[i] = 0;
        s_done[i] = false;
    }
}

void itemmodel_use_atlas(const uint32_t *atlas)
{
    s_atlas = atlas;
    itemmodel_flush();
}

const MeshVertex *itemmodel_get(int tile, int *n)
{
    MeshVertex *tmp, *fit;

    *n = 0;
    if (!s_atlas || tile < 0 || tile >= ITEMMODEL_TILES)
        return NULL;
    if (!s_done[tile]) {
        tmp = malloc(ITEMMODEL_MAX_VERTS * sizeof *tmp);
        if (!tmp)
            return NULL;
        s_count[tile] = itemmodel_build(s_atlas, tile, tmp, ITEMMODEL_MAX_VERTS);
        fit = s_count[tile] > 0 ? realloc(tmp, s_count[tile] * sizeof *tmp) : NULL;
        if (s_count[tile] > 0)
            s_cache[tile] = fit ? fit : tmp;
        else
            free(tmp);
        s_done[tile] = true;
        s_builds++;
    }
    *n = s_count[tile];
    return s_cache[tile];
}

int itemmodel_builds(void)
{
    return s_builds;
}
