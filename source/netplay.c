#include "netplay.h"

#include <stdlib.h>
#include <string.h>

#include "net_gen.h"
#include "shape_world.h"
#include "world_coords.h"

/* Row 9-15: a game joined to a server (netplay.h). */

void netplay_begin(NetPlay *np, const NetPipe *pipe, const uint8_t id[NET_ID_BYTES],
                   const char *name, const uint8_t outfit[NET_OUTFIT])
{
    memset(np, 0, sizeof *np);
    np->pipe = *pipe;
    netclient_init(&np->nc, id, name, outfit);
    np->phase = NP_CONNECTING;
}

static bool loaded(const World *w, int x, int z)
{
    return world_chunk(w, block_to_chunk(x), block_to_chunk(z)) != NULL;
}

/* The cells the world changed go to the server as they are now. */
static void send_edits(NetPlay *np)
{
    int i;

    for (i = 0; i < np->pend_n; i++) {
        int x = np->pend[i][0], y = np->pend[i][1], z = np->pend[i][2];

        if (loaded(np->world, x, z))
            netclient_edit(&np->nc, x, y, z, world_get(np->world, x, y, z),
                           world_shape_state(np->world, x, y, z));
    }
    np->pend_n = 0;
}

static void on_set(void *ctx, const World *w, int x, int y, int z)
{
    NetPlay *np = ctx;
    int i;

    if (np->prev && np->prev->set)
        np->prev->set(np->prev->ctx, w, x, y, z);
    if (np->applying || np->phase != NP_PLAYING)
        return;
    for (i = 0; i < np->pend_n; i++) /* once a cell, however often it changed */
        if (np->pend[i][0] == x && np->pend[i][1] == y && np->pend[i][2] == z)
            return;
    if (np->pend_n == NP_EDITS)
        send_edits(np);
    np->pend[np->pend_n][0] = x;
    np->pend[np->pend_n][1] = y;
    np->pend[np->pend_n][2] = z;
    np->pend_n++;
}

static void on_load(void *ctx, const World *w, int cx, int cz)
{
    NetPlay *np = ctx;
    Chunk *c = (Chunk *)world_chunk(w, cx, cz);

    if (c) /* made from the seed: the server's changes on top */
        netclient_apply(&np->nc, c, cx, cz);
    if (np->prev && np->prev->load)
        np->prev->load(np->prev->ctx, w, cx, cz);
}

void netplay_attach(NetPlay *np, World *w)
{
    np->world = w;
    np->prev = w->watch;
    np->watch.set = on_set;
    np->watch.load = on_load;
    np->watch.ctx = np;
    world_set_watch(w, &np->watch);
}

/* The bytes netclient has waiting, as many as the pipe takes. */
static void flush(NetPlay *np)
{
    const uint8_t *p;
    int n, k;

    while ((n = netclient_out(&np->nc, &p)) > 0) {
        k = np->pipe.send(np->pipe.ctx, p, n);
        if (k < 0)
            np->gone = true;
        if (k <= 0)
            return;
        netclient_sent(&np->nc, k);
    }
}

static void read_in(NetPlay *np)
{
    int i, n;

    for (i = 0; i < 64; i++) { /* a bound: the frame goes on */
        n = np->pipe.recv(np->pipe.ctx, np->rx, (int)sizeof np->rx);
        if (n < 0)
            np->gone = true;
        if (n <= 0 || !netclient_feed(&np->nc, np->rx, n))
            return;
    }
}

/* A cell the server set (or put back). */
static void apply_edit(NetPlay *np, const NetEvent *ev, const NetPlayHooks *h)
{
    World *w = np->world;

    if (!w || !loaded(w, ev->x, ev->z) || ev->y < 0 || ev->y >= WORLD_HEIGHT)
        return; /* not loaded: netclient keeps it for on_load() */
    if (world_get(w, ev->x, ev->y, ev->z) == ev->block &&
        world_shape_state(w, ev->x, ev->y, ev->z) == ev->state)
        return;
    np->applying = true;
    world_set_shape(w, ev->x, ev->y, ev->z, ev->block, ev->state);
    np->applying = false;
    if (h && h->edited)
        h->edited(h->ctx, ev->x, ev->y, ev->z);
}

/* A loaded chunk whose changes came again as a whole: made afresh. */
static void remake(NetPlay *np, int cx, int cz, const NetPlayHooks *h)
{
    if (!np->world || !world_chunk(np->world, cx, cz))
        return;
    np->applying = true;
    world_load(np->world, cx, cz);
    np->applying = false;
    if (h && h->chunk)
        h->chunk(h->ctx, cx, cz);
}

static void events(NetPlay *np, const NetPlayHooks *h)
{
    NetEvent ev;

    while (np->phase != NP_ENDED && netclient_event(&np->nc, &ev)) {
        if (ev.type == NETC_EV_KICKED || ev.type == NETC_EV_REJECTED)
            netplay_end(np, ev.text[0] ? ev.text : "SENT AWAY");
        else if (ev.type == NETC_EV_EDIT)
            apply_edit(np, &ev, h);
        else if (ev.type == NETC_EV_CHUNK)
            remake(np, ev.x, ev.z, h);
        else if (ev.type == NETC_EV_DIM && h && h->event) {
            np->pend_n = 0; /* und-: cells of the world left, not to be sent for the new one */
            h->event(h->ctx, &ev);
        } else if (h && h->event)
            h->event(h->ctx, &ev);
    }
}

void netplay_pump(NetPlay *np, float dt, const NetPlayHooks *h)
{
    if (np->phase == NP_OFF || np->phase == NP_ENDED)
        return;
    np->clock += dt;
    np->move_clock += dt;
    if (np->phase == NP_CONNECTING) {
        int r = np->pipe.poll(np->pipe.ctx);

        if (r < 0 || (r == 0 && np->clock > NP_CONNECT_SECS))
            netplay_end(np, "COULD NOT CONNECT");
        if (r <= 0)
            return;
        netclient_start(&np->nc);
        np->phase = NP_JOINING;
        np->clock = 0.0f;
    }
    if (np->world)
        send_edits(np);
    netclient_tick(&np->nc, dt);
    flush(np);
    read_in(np);
    events(np, h);
    if (np->phase == NP_ENDED)
        return;
    if (np->nc.broken)
        netplay_end(np, "BAD DATA FROM THE SERVER");
    else if (np->gone)
        netplay_end(np, "THE SERVER WENT AWAY");
    else if (np->phase == NP_JOINING && np->nc.phase == NETC_PLAYING) {
        uint32_t crc = net_gen_crc(np->nc.welcome.seed); /* 0: no memory to tell */

        if (crc && crc != np->nc.welcome.gen_crc) { /* other land: every edit would be wrong */
            netplay_end(np, "ANOTHER GAME VERSION");
            return;
        }
        np->phase = NP_PLAYING;
        np->clock = 0.0f;
    } else if (np->phase == NP_JOINING && np->clock > NP_JOIN_SECS)
        netplay_end(np, "THE SERVER DID NOT ANSWER");
}

static bool near(int32_t a, int32_t b)
{
    return abs(a - b) <= NP_MOVE_EPS;
}

void netplay_move(NetPlay *np, const NetState *s)
{
    const NetState *m = &np->moved;
    bool still = np->moved_ever && near(s->pos.x, m->pos.x) && near(s->pos.y, m->pos.y) &&
                 near(s->pos.z, m->pos.z);
    bool same = s->yaw == m->yaw && s->pitch == m->pitch && s->flags == m->flags &&
                s->hits == m->hits && s->held == m->held && s->health == m->health;
    bool moved = s->pos.x != m->pos.x || s->pos.y != m->pos.y || s->pos.z != m->pos.z;

    if (still && same && !(moved && np->move_clock >= NP_MOVE_EVERY))
        return;
    np->moved = *s;
    np->moved_ever = true;
    np->move_clock = 0.0f;
    np->frames_sent++;
    netclient_set_state(&np->nc, s);
}

void netplay_end(NetPlay *np, const char *why)
{
    int i;

    if (np->phase == NP_ENDED)
        return;
    for (i = 0; why[i] && i < NP_REASON - 1; i++) { /* what the font draws */
        char c = why[i];

        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        np->reason[i] = ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') ? c : ' ';
    }
    np->reason[i] = 0;
    np->phase = NP_ENDED;
    if (np->pipe.close)
        np->pipe.close(np->pipe.ctx);
}

void netplay_leave(NetPlay *np)
{
    if (np->phase == NP_JOINING || np->phase == NP_PLAYING) {
        if (np->world)
            send_edits(np);
        netclient_tick(&np->nc, 0.0f); /* what waits goes before the goodbye */
        netclient_bye(&np->nc);
        flush(np);
    }
    netplay_end(np, "LEFT");
}

void netplay_free(NetPlay *np)
{
    if (np->world && np->world->watch == &np->watch)
        world_set_watch(np->world, np->prev);
    np->world = NULL;
    netclient_free(&np->nc);
    np->phase = NP_OFF;
}
