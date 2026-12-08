#include <string.h>

#include "maptab.h"
#include "remoteplayer.h"
#include "test.h"

/* FEAT-10: the other players on a server as dots on the map. */

#define BW 320
#define BH 240

static unsigned char s_a[BW * BH * 3], s_b[BW * BH * 3];
static MapTab s_map;
static RemotePlayers s_rps;

static const unsigned char *at(const unsigned char *buf, int x, int y)
{
    return &buf[(x * BH + (BH - 1 - y)) * 3];
}

/* The map drawn with no others into s_a, with s_rps into s_b; the pixels
 * that differ, and the box they are in. */
static int drawn(int *x0, int *y0, int *x1, int *y1)
{
    int x, y, n = 0;

    s_map.others = NULL;
    memset(s_a, 0, sizeof s_a);
    maptab_draw_bgr8(s_a, BW, BH, &s_map);
    s_map.others = &s_rps;
    memset(s_b, 0, sizeof s_b);
    maptab_draw_bgr8(s_b, BW, BH, &s_map);
    *x0 = *y0 = 9999;
    *x1 = *y1 = -1;
    for (x = 0; x < BW; x++)
        for (y = 0; y < BH; y++)
            if (memcmp(at(s_a, x, y), at(s_b, x, y), 3) != 0) {
                n++;
                *x0 = x < *x0 ? x : *x0;
                *y0 = y < *y0 ? y : *y0;
                *x1 = x > *x1 ? x : *x1;
                *y1 = y > *y1 ? y : *y1;
            }
    return n;
}

static void test_dots(void)
{
    RemotePlayer *p;
    int x0, y0, x1, y1, rgb, cx, cy;

    maptab_init(&s_map);
    CHECK_EQ_INT(s_map.others == NULL, 1);
    s_map.open = true;
    maptab_follow(&s_map, 100.5f, 200.5f, 0.0f);
    remotes_clear(&s_rps);
    p = remotes_join(&s_rps, 3, "ANNA", NULL);
    CHECK_EQ_INT(p != NULL, 1);
    p->x = 110.7f; /* 10 east and 5 south of the player */
    p->z = 205.2f;
    CHECK_EQ_INT(drawn(&x0, &y0, &x1, &y1), 0); /* nothing heard yet: not drawn */
    p->have = true;
    CHECK_EQ_INT(drawn(&x0, &y0, &x1, &y1), (MAP_OTHER_DOT + 2) * (MAP_OTHER_DOT + 2));
    cx = MAP_ARROW_X + 10 * MAP_PX; /* the column's top left pixel */
    cy = MAP_ARROW_Y + 5 * MAP_PX;
    CHECK_EQ_INT(x0, cx - 2);
    CHECK_EQ_INT(y0, cy - 2);
    CHECK_EQ_INT(x1, cx + MAP_OTHER_DOT - 1);
    CHECK_EQ_INT(y1, cy + MAP_OTHER_DOT - 1);
    rgb = maptab_other_rgb(3);
    CHECK_EQ_INT(at(s_b, cx, cy)[2], rgb >> 16); /* its colour inside, black round it */
    CHECK_EQ_INT(at(s_b, cx, cy)[1], (rgb >> 8) & 255);
    CHECK_EQ_INT(at(s_b, cx, cy)[0], rgb & 255);
    CHECK_EQ_INT(at(s_b, x0, y0)[0] + at(s_b, x0, y0)[1] + at(s_b, x0, y0)[2], 0);
    CHECK_EQ_INT(maptab_other_rgb(3) != maptab_other_rgb(4), 1);
    CHECK_EQ_INT(maptab_other_rgb(3) != MAP_MARK_RGB, 1);
    p->x = 100.5f + (MAP_COLS - 1) - (MAP_ARROW_X - MAP_VIEW_X) / MAP_PX; /* the view's edge column: */
    CHECK_EQ_INT(drawn(&x0, &y0, &x1, &y1), 0);                         /* its frame would not fit */
    p->x = 100.5f + MAP_COLS; /* well off the view */
    CHECK_EQ_INT(drawn(&x0, &y0, &x1, &y1), 0);
    p->x = 110.7f;
    remotes_leave(&s_rps, 3);
    CHECK_EQ_INT(drawn(&x0, &y0, &x1, &y1), 0);
    s_map.open = false; /* the map shut: only its tab */
    p = remotes_join(&s_rps, 3, "ANNA", NULL);
    p->have = true;
    p->x = 110.7f;
    p->z = 205.2f;
    CHECK_EQ_INT(drawn(&x0, &y0, &x1, &y1), 0);
}

void test_mapothers(void)
{
    test_dots();
}
