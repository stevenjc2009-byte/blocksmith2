#include <math.h>
#include <string.h>

#include "block.h"
#include "font.h"
#include "framebuffer.h"
#include "mapcolor.h"
#include "maptab.h"
#include "maptouch.h"
#include "settings.h"
#include "waypoint.h"
#include "world_coords.h"

/* The map's drawing (maptab.h, row 7-04). */

#define GRID_X 12 /* the chunks the drawing area can touch: 152 columns... */
#define GRID_Z 7  /* ...and 64 rows, one more row north for the shading */
#define VIEW_W (MAP_COLS * MAP_PX) /* the drawing area in pixels: 304 by 128 */
#define VIEW_H (MAP_ROWS * MAP_PX)

/* map-fps (12-02): the drawing area as last drawn, in the screen's own order (a column of
 * pixels bottom up, as fb_put_bgr8()), kept till the player moves a block or the store
 * changes. Drawn afresh each frame it took the game from 30 fps to 24 on the emulator. */
static unsigned char s_view[VIEW_W][VIEW_H * 3];
static bool s_have;                /* s_view drawn */
static unsigned s_stamp;           /* the store's stamp then (mapstore.h) */
static int s_x0, s_z0;             /* the top left column then */

/* The colour of a column from what is known of it and of its -Z neighbour. */
static void colour(bool seen, int top, int h, bool seen_n, int top_n, int h_n, int rgb[3])
{
    if (!seen || top == BLOCK_AIR) {
        rgb[0] = MAP_UNSEEN_R;
        rgb[1] = MAP_UNSEEN_G;
        rgb[2] = MAP_UNSEEN_B;
        return;
    }
    map_block_rgb(top, rgb);
    if (seen_n && top_n != BLOCK_AIR)
        map_shade(rgb, map_relief(h, h_n));
}

void maptab_column_rgb(const MapStore *ms, int x, int z, int rgb[3])
{
    int top = 0, h = 0, top_n = 0, h_n = 0;
    bool seen = mapstore_column(ms, x, z, &top, &h);
    bool seen_n = mapstore_column(ms, x, z - 1, &top_n, &h_n);

    colour(seen, top, h, seen_n, top_n, h_n, rgb);
}

bool maptab_arrow_pixel(int u, int v, float yaw)
{
    float fx = sinf(yaw), fz = -cosf(yaw); /* the way it points, on the map */
    float along = (float)u * fx + (float)v * fz;
    float across = fabsf((float)u * fz - (float)v * fx);

    return along >= -2.2f && across <= (2.5f - along) * 0.5f; /* a head widening to its base */
}

/* A column's top and height from the chunks in grid (gx0, gz0 the first
 * one's chunk position), else from the coarse ones in far, or false if its
 * chunk was never seen. */
static bool at(const MapChunk *grid[GRID_Z][GRID_X], const MapFar *far[GRID_Z][GRID_X], int gx0,
               int gz0, int x, int z, int *top, int *h)
{
    int gx = block_to_chunk(x) - gx0, gz = block_to_chunk(z) - gz0;
    const MapChunk *m;
    int k = block_to_local(z) * CHUNK_SIZE + block_to_local(x);

    if (gx < 0 || gx >= GRID_X || gz < 0 || gz >= GRID_Z)
        return false;
    if ((m = grid[gz][gx]) == NULL) {
        if (far[gz][gx] == NULL)
            return false;
        mapstore_far_column(far[gz][gx], block_to_local(x), block_to_local(z), top, h);
        return true;
    }
    *top = m->top[k];
    *h = m->height[k];
    return true;
}

static void draw_tab(unsigned char *buf, int w, int h, const MapTab *m)
{
    if (m->open)
        bag_rect_bgr8(buf, w, h, MAP_TAB_X, MAP_TAB_Y, MAP_TAB_W, MAP_TAB_H, BAG_OPEN_R, BAG_OPEN_G,
                      BAG_OPEN_B);
    else
        bag_rect_bgr8(buf, w, h, MAP_TAB_X, MAP_TAB_Y, MAP_TAB_W, MAP_TAB_H, SAVEUI_R, SAVEUI_G,
                      SAVEUI_B);
    font_draw_bgr8(buf, w, h, MAP_TAB_X + (MAP_TAB_W - font_text_width("MAP", 2)) / 2,
                   MAP_TAB_Y + (MAP_TAB_H - FONT_H * 2) / 2, "MAP", 2, 255, 255, 255);
}

/* Draw the area into s_view, top left column (x0, z0). */
static void draw_view(const MapTab *m, int x0, int z0)
{
    const MapChunk *grid[GRID_Z][GRID_X];
    const MapFar *far[GRID_Z][GRID_X];
    int gx0 = block_to_chunk(x0), gz0 = block_to_chunk(z0 - 1);
    int gx1 = block_to_chunk(x0 + MAP_COLS - 1), gz1 = block_to_chunk(z0 + MAP_ROWS - 1);
    int i, j, u, v;

    for (j = 0; j < GRID_Z; j++) /* each chunk looked up once, not each column */
        for (i = 0; i < GRID_X; i++) {
            bool in = gx0 + i <= gx1 && gz0 + j <= gz1;

            grid[j][i] = in ? mapstore_find(&m->store, gx0 + i, gz0 + j) : NULL;
            far[j][i] = in && grid[j][i] == NULL ? mapstore_find_far(&m->store, gx0 + i, gz0 + j)
                                                  : NULL;
        }
    for (j = 0; j < MAP_ROWS; j++)
        for (i = 0; i < MAP_COLS; i++) {
            int rgb[3], top = 0, ht = 0, top_n = 0, h_n = 0;
            bool seen = at(grid, far, gx0, gz0, x0 + i, z0 + j, &top, &ht);
            bool seen_n = at(grid, far, gx0, gz0, x0 + i, z0 + j - 1, &top_n, &h_n);

            colour(seen, top, ht, seen_n, top_n, h_n, rgb);
            for (v = 0; v < MAP_PX; v++)
                for (u = 0; u < MAP_PX; u++) {
                    unsigned char *q = &s_view[i * MAP_PX + u][(VIEW_H - 1 - (j * MAP_PX + v)) * 3];

                    q[0] = (unsigned char)rgb[2];
                    q[1] = (unsigned char)rgb[1];
                    q[2] = (unsigned char)rgb[0];
                }
        }
}

/* MECH-10: the death marker, an X five pixels wide. */
static void draw_mark(unsigned char *buf, int w, int h, const MapTab *m, int x0, int z0)
{
    int cu = m->mark_x - x0, cv = m->mark_z - z0;
    bool in = cu >= 0 && cu < MAP_COLS && cv >= 0 && cv < MAP_ROWS;
    int cx = MAP_VIEW_X + cu * MAP_PX, cy = MAP_VIEW_Y + cv * MAP_PX;
    int rgb = in ? MAP_MARK_RGB : MAP_MARK_FAR_RGB;
    int u;

    if (cx < MAP_VIEW_X + 2)
        cx = MAP_VIEW_X + 2;
    if (cx > MAP_VIEW_X + VIEW_W - 3)
        cx = MAP_VIEW_X + VIEW_W - 3;
    if (cy < MAP_VIEW_Y + 2)
        cy = MAP_VIEW_Y + 2;
    if (cy > MAP_VIEW_Y + VIEW_H - 3)
        cy = MAP_VIEW_Y + VIEW_H - 3;
    for (u = -2; u <= 2; u++) {
        fb_put_bgr8(buf, w, h, cx + u, cy + u, rgb >> 16, (rgb >> 8) & 255, rgb & 255);
        fb_put_bgr8(buf, w, h, cx + u, cy - u, rgb >> 16, (rgb >> 8) & 255, rgb & 255);
    }
    if (in)
        fb_put_bgr8(buf, w, h, cx, cy, 255, 255, 255);
}

int maptab_other_rgb(int id)
{
    static const int RGB[8] = { 0x3C78FF, 0xFFD020, 0x30E0E0, 0xE040E0, 0x80FF40, 0xFF80C0, 0xA060FF, 0x40C080 };

    return RGB[(id % 8 + 8) % 8];
}

/* FEAT-10: each other player heard of, a dot on their column. */
static void draw_others(unsigned char *buf, int w, int h, const MapTab *m, int x0, int z0)
{
    int i, u, v;

    for (i = 0; m->others != NULL && i < REMOTE_MAX; i++) {
        const RemotePlayer *p = &m->others->p[i];
        int cu, cv, px, py, rgb;

        if (!p->live || !p->have)
            continue;
        cu = (int)floorf(p->x) - x0;
        cv = (int)floorf(p->z) - z0;
        if (cu < 1 || cu >= MAP_COLS - 1 || cv < 1 || cv >= MAP_ROWS - 1)
            continue;
        px = MAP_VIEW_X + cu * MAP_PX - 1;
        py = MAP_VIEW_Y + cv * MAP_PX - 1;
        rgb = maptab_other_rgb(p->id);
        for (v = -1; v <= MAP_OTHER_DOT; v++)
            for (u = -1; u <= MAP_OTHER_DOT; u++) {
                bool edge = u < 0 || v < 0 || u == MAP_OTHER_DOT || v == MAP_OTHER_DOT;

                fb_put_bgr8(buf, w, h, px + u, py + v, edge ? 0 : rgb >> 16, edge ? 0 : (rgb >> 8) & 255,
                            edge ? 0 : rgb & 255);
            }
    }
}

void maptab_draw_bgr8(unsigned char *buf, int w, int h, const MapTab *m)
{
    int x0 = (int)floorf(m->x) - MAP_COLS / 2, z0 = (int)floorf(m->z) - MAP_ROWS / 2;
    int i, u, v;

    draw_tab(buf, w, h, m);
    if (!m->open)
        return;
    bag_rect_bgr8(buf, w, h, MAP_PANEL_X, MAP_PANEL_Y, MAP_PANEL_W, MAP_PANEL_H, SETTINGS_BG_R,
                  SETTINGS_BG_G, SETTINGS_BG_B);
    if (!s_have || s_stamp != m->store.stamp || s_x0 != x0 || s_z0 != z0) {
        draw_view(m, x0, z0);
        s_have = true;
        s_stamp = m->store.stamp;
        s_x0 = x0;
        s_z0 = z0;
    }
    if (w >= MAP_VIEW_X + VIEW_W && h >= MAP_VIEW_Y + VIEW_H) /* a screen it fits (all of them) */
        for (i = 0; i < VIEW_W; i++)
            memcpy(buf + ((MAP_VIEW_X + i) * h + (h - MAP_VIEW_Y - VIEW_H)) * 3, s_view[i], VIEW_H * 3);
    font_draw_bgr8(buf, w, h, MAP_N_X + 1, MAP_N_Y + 1, "N", 2, 0, 0, 0); /* north, shadowed */
    font_draw_bgr8(buf, w, h, MAP_N_X, MAP_N_Y, "N", 2, 255, 255, 255);
    waypoints_draw_bgr8(buf, w, h, m, waypoints_live()); /* UI-1: under the arrow */
    draw_others(buf, w, h, m, x0, z0);                   /* FEAT-10 */
    for (v = -2; v <= 2; v++)
        for (u = -2; u <= 2; u++)
            if (maptab_arrow_pixel(u, v, m->yaw))
                fb_put_bgr8(buf, w, h, MAP_ARROW_X + u, MAP_ARROW_Y + v, 255, 255, 255);
    if (m->mark)
        draw_mark(buf, w, h, m, x0, z0);
    maptouch_draw_bgr8(buf, w, h, m);
}
