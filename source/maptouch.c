#include "maptouch.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "mine.h"
#include "place.h"
#include "raycast.h"
#include "sign.h"
#include "use.h"

float maptouch_reach(const GameRules *r)
{
    return r->mode == GAMEMODE_CREATIVE ? MAPTOUCH_CREATIVE_REACH : RAY_REACH;
}

bool maptouch_cell(const MapTab *m, int px, int py, int *wx, int *wz)
{
    if (px < MAP_VIEW_X || px >= MAP_VIEW_X + MAP_COLS * MAP_PX || py < MAP_VIEW_Y ||
        py >= MAP_VIEW_Y + MAP_ROWS * MAP_PX)
        return false;
    *wx = (int)floorf(m->x) - MAP_COLS / 2 + (px - MAP_VIEW_X) / MAP_PX;
    *wz = (int)floorf(m->z) - MAP_ROWS / 2 + (py - MAP_VIEW_Y) / MAP_PX;
    return true;
}

bool maptouch_in_reach(float reach, const Player *p, int x, int y, int z)
{
    float dx = (float)x + 0.5f - p->x, dy = (float)y + 0.5f - (p->y + PLAYER_EYE);
    float dz = (float)z + 0.5f - p->z;

    return dx * dx + dy * dy + dz * dz <= reach * reach;
}

int maptouch_place_y(const World *w, int x, int z)
{
    int y;

    for (y = WORLD_HEIGHT - 1; y >= 0; y--)
        if (block_solid(world_get(w, x, y, z)))
            return y;
    return -1;
}

int maptouch_break_y(const World *w, int x, int z)
{
    int y, b;

    for (y = WORLD_HEIGHT - 1; y >= 0; y--) {
        b = world_get(w, x, y, z);
        if (b != BLOCK_AIR && !block_is_water(b))
            return y;
    }
    return -1;
}

static bool in_rect(int px, int py, int x, int w)
{
    return px >= x && px < x + w && py >= MAP_BTN_Y && py < MAP_BTN_Y + MAP_BTN_H;
}

static void queue(MapTab *m, int x, int z)
{
    if (m->qn < MAP_EDIT_MAX) {
        m->qx[m->qn] = x;
        m->qz[m->qn] = z;
        m->qn++;
    }
}

/* Queue every cell after (last) up to and including (x, z): a straight
 * walk, one cell a step, so a fast stylus leaves no gap. */
static void walk_to(MapTab *m, int x, int z)
{
    int dx = abs(x - m->last_x), dz = abs(z - m->last_z);
    int n = dx > dz ? dx : dz, i;
    int fx = m->last_x, fz = m->last_z;

    for (i = 1; i <= n; i++) {
        int cx = fx + (int)floorf((float)(x - fx) * (float)i / (float)n + 0.5f);
        int cz = fz + (int)floorf((float)(z - fz) * (float)i / (float)n + 0.5f);

        queue(m, cx, cz);
    }
    m->last_x = x;
    m->last_z = z;
}

void maptouch_shut(MapTab *m)
{
    m->build = m->brk = m->touching = m->hover = false;
    m->qn = 0;
}

bool maptouch_input(MapTab *m, bool down, bool held, int px, int py)
{
    int x, z;

    if (!m->open) {
        m->touching = m->hover = false;
        return false;
    }
    if (down) {
        if (in_rect(px, py, MAP_WP_X, MAP_WP_W)) { /* UI-1: waypoint mode, BUILD off */
            m->wp = !m->wp;
            m->build = m->brk = m->touching = m->hover = false;
            return true;
        }
        if (in_rect(px, py, MAP_BUILD_X, MAP_BUILD_W)) {
            m->build = !m->build;
            m->brk = m->touching = m->hover = m->wp = false;
            return true;
        }
        if (m->build && in_rect(px, py, MAP_BREAK_X, MAP_BREAK_W)) {
            m->brk = !m->brk;
            return true;
        }
        if (m->build && maptouch_cell(m, px, py, &x, &z)) {
            m->touching = m->hover = true;
            m->hover_x = m->last_x = x;
            m->hover_z = m->last_z = z;
            queue(m, x, z);
            return true;
        }
        if (m->wp && maptouch_cell(m, px, py, &x, &z)) { /* UI-1: the game asks about it */
            m->wp_ask = true;
            m->wp_x = x;
            m->wp_z = z;
            return true;
        }
        return false;
    }
    if (held && m->touching) {
        if (maptouch_cell(m, px, py, &x, &z)) {
            m->hover = true;
            m->hover_x = x;
            m->hover_z = z;
            if (x != m->last_x || z != m->last_z)
                walk_to(m, x, z);
        } else {
            m->hover = false;
        }
        return true;
    }
    m->touching = m->hover = false;
    return false;
}

MapTouchResult maptouch_apply(const MapTouchCtx *c, bool breaking, int x, int z)
{
    MapTouchResult res;

    memset(&res, 0, sizeof res);
    bool survival = c->r->mode == GAMEMODE_SURVIVAL;
    float reach = maptouch_reach(c->r);
    int y, b;

    if (breaking) {
        y = maptouch_break_y(c->w, x, z);
        if (y < 0 || !maptouch_in_reach(reach, c->p, x, y, z))
            return res;
        b = world_get(c->w, x, y, z);
        if (survival && mine_time(b) < 0.0f) /* water, lava: never dug */
            return res;
        if (!break_cell(c->w, x, y, z, &res.broke))
            return res;
        use_mined(c->d, c->w, c->r, c->s, c->hb, &res.broke, hotbar_block(c->hb));
        res.kind = MAPTOUCH_BROKE;
        res.x = x, res.y = y, res.z = z;
    } else {
        RayHit hit;
        Camera cam = *c->cam;

        b = hotbar_block(c->hb);
        y = maptouch_place_y(c->w, x, z);
        if (b == BLOCK_AIR || y < 0 || !maptouch_in_reach(reach, c->p, x, y, z))
            return res;
        hit.x = x, hit.y = y, hit.z = z;
        hit.face = FACE_POS_Y; /* on top of the column */
        hit.dist = 0.0f;
        if (!place_hit(c->w, c->p, &cam, &hit, b, &res.x, &res.y, &res.z))
            return res;
        use_placed(c->hb, c->r);
        if (block_is_sign(b)) /* row 7-10: a new sign, blank */
            sign_broke(&c->w->signs, res.x, res.y, res.z, b);
        res.kind = MAPTOUCH_PLACED;
    }
    return res;
}
