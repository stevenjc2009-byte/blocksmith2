#include <3ds.h>
#include <math.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "game_net.h"
#include "item.h"
#include "meshes.h"
#include "monster.h"
#include "netsock.h"
#include "remoteplayer_draw.h"
#include "ride.h"
#include "survive_ride.h"
#include "use.h"
#include "world_coords.h"

/* Row 9-15: the game on a server (game_net.h). Fixed memory only: nothing
 * here is malloc()ed a frame. */

#define PI 3.14159265f
#define RESPAWN_SECS 0.5f    /* NET_F_RESPAWN is sent this long, so a state message carries it */
#define RAIN_FOREVER 1.0e9f  /* the weather's own turning: never, the server's word goes */

static NetPlay s_np;
static bool s_on;            /* game_net_play() ran: playing on a server */
static float *s_daytime;
static Weather *s_weather;
static bool s_box_open, s_box_have; /* a box asked for; its slots came */
static int s_box_at[3];
static NetSlot s_box[NET_BOX_SLOTS]; /* the slots as the server last knew them */
static uint8_t s_hits;
static bool s_was_dead;
static float s_respawn;      /* seconds left to send NET_F_RESPAWN */
static float s_last[2];      /* the feet last frame, for NET_F_WALK */
static char s_why[NP_REASON];
static NetRemoteSync s_sync; /* the other players into remote_players() */

bool game_net_join(const JoinForm *f, const uint8_t outfit[NET_OUTFIT], const char **why)
{
    NetPipe pipe;
    uint32_t ip;
    int port;

    *why = joinform_code(f->code, &ip, &port);
    if (*why)
        return false;
    if (!netsock_open(&pipe, ip, port, why))
        return false;
    netplay_begin(&s_np, &pipe, f->id, f->name, outfit);
    s_on = false;
    s_why[0] = 0;
    return true;
}

int game_net_wait(float dt)
{
    netplay_pump(&s_np, dt, NULL);
    if (s_np.phase == NP_ENDED)
        memcpy(s_why, s_np.reason, sizeof s_why);
    return s_np.phase;
}

const NetWelcome *game_net_welcome(void)
{
    return &s_np.nc.welcome;
}

static void on_hit(int animal)
{
    netclient_hit(&s_np.nc, animal);
}

static void take_time(void)
{
    *s_daytime = (float)(s_np.nc.daytime & 0xFFFFu) / 65536.0f;
    s_weather->raining = s_np.nc.raining != 0;
    s_weather->strength = (float)s_np.nc.strength / 255.0f;
    s_weather->left = RAIN_FOREVER;
}

static void take_slot(int *id, int *count, const NetSlot *s)
{
    bool ok = net_slot_ok(s);

    *id = ok ? s->id : BLOCK_AIR;
    *count = ok ? s->count : 0;
}

void game_net_play(const SurviveParts *sp, float *daytime, Weather *weather)
{
    const NetWelcome *wl = &s_np.nc.welcome;
    int i;

    s_daytime = daytime;
    s_weather = weather;
    netplay_attach(&s_np, sp->world);
    survive_net(on_hit);
    dropped_init(survive_drops());
    creatures_init(survive_animals());
    if (wl->has_inv) {
        for (i = 0; i < HOTBAR_SLOTS; i++)
            take_slot(&sp->hotbar->block[i], &sp->hotbar->count[i], &wl->inv[i]);
        for (i = 0; i < BAG_SLOTS; i++)
            take_slot(&sp->bag->block[i], &sp->bag->count[i], &wl->inv[HOTBAR_SLOTS + i]);
    } else {
        use_new_world(sp->hotbar, sp->bag, sp->rules);
    }
    sp->player->x = net_unfix(wl->pos.x);
    sp->player->y = net_unfix(wl->pos.y);
    sp->player->z = net_unfix(wl->pos.z);
    sp->player->vy = 0.0f;
    sp->player->on_ground = false;
    sp->cam->yaw = net_unyaw(wl->yaw);
    s_np.nc.daytime = wl->daytime;
    s_np.nc.raining = wl->raining;
    s_np.nc.strength = wl->strength;
    take_time();
    s_box_open = s_box_have = false;
    s_hits = 0;
    s_was_dead = false;
    s_respawn = 0.0f;
    s_last[0] = sp->player->x;
    s_last[1] = sp->player->z;
    memset(&s_sync, 0, sizeof s_sync);
    remotes_clear(remote_players());
    s_on = true;
}

bool game_net_on(void)
{
    return s_on;
}

/* The server set a loaded cell (ctx: the SurviveParts). */
static void on_edited(void *ctx, int x, int y, int z)
{
    (void)meshes_rebuild_around(((const SurviveParts *)ctx)->world, x, y, z);
}

/* A loaded chunk's edits were set again as a whole. */
static void on_chunk(void *ctx, int cx, int cz)
{
    (void)meshes_rebuild_around(((const SurviveParts *)ctx)->world, cx * CHUNK_SIZE + CHUNK_SIZE / 2,
                                WORLD_HEIGHT / 2, cz * CHUNK_SIZE + CHUNK_SIZE / 2);
}

static bool box_here(const NetAt *at)
{
    return s_box_open && at->x == s_box_at[0] && at->y == s_box_at[1] && at->z == s_box_at[2];
}

static void on_box(const SurviveParts *sp)
{
    const NetBox *nb = &s_np.nc.box;
    Box *b;
    int i;

    if (!box_here(&nb->at) || !(b = box_get(&sp->world->boxes, nb->at.x, nb->at.y, nb->at.z)))
        return;
    for (i = 0; i < NET_BOX_SLOTS; i++) {
        take_slot(&b->block[i], &b->count[i], &nb->slot[i]);
        s_box[i].id = (uint16_t)b->block[i];
        s_box[i].count = (uint16_t)b->count[i];
    }
    b->burn = nb->burn;
    b->burn_max = nb->burn_max;
    b->cook = nb->cook;
    s_box_have = true;
}

static void on_box_slot(const SurviveParts *sp, const NetBoxSlot *bs)
{
    Box *b;

    if (!s_box_have || !box_here(&bs->at) || bs->slot >= NET_BOX_SLOTS ||
        !(b = box_at(&sp->world->boxes, bs->at.x, bs->at.y, bs->at.z)))
        return;
    take_slot(&b->block[bs->slot], &b->count[bs->slot], &bs->item);
    s_box[bs->slot].id = (uint16_t)b->block[bs->slot];
    s_box[bs->slot].count = (uint16_t)b->count[bs->slot];
}

/* Every other event the server sent (ctx: the SurviveParts). */
static void on_event(void *ctx, const NetEvent *ev)
{
    const SurviveParts *sp = ctx;
    Player *p = sp->player;
    int got;

    switch (ev->type) {
    case NETC_EV_GIVE:
        if (!net_slot_ok(&ev->item) || ev->item.id == 0)
            break;
        got = item_give_n(sp->hotbar, sp->bag, ev->item.id, ev->item.count);
        if (got < ev->item.count) /* no room: back on the ground */
            netclient_drop(&s_np.nc, ev->item.id, ev->item.count - got, p->x, p->y + 0.5f, p->z);
        break;
    case NETC_EV_HURT:
        if (!survival_dead(sp->survival) && survival_hurt(sp->survival, sp->rules, ev->hurt.damage) > 0)
            p->vy = MONSTER_KNOCK_UP;
        break;
    case NETC_EV_TELEPORT:
        p->x = net_unfix(ev->pos.x);
        p->y = net_unfix(ev->pos.y);
        p->z = net_unfix(ev->pos.z);
        p->vy = 0.0f;
        break;
    case NETC_EV_TIME:
        take_time();
        break;
    case NETC_EV_BOX:
        on_box(sp);
        break;
    case NETC_EV_BOX_SLOT:
        on_box_slot(sp, &ev->box_slot);
        break;
    default: /* chat, signs, the roster: not shown yet */
        break;
    }
}

static void put_slot(NetSlot *s, int id, int count)
{
    s->id = (uint16_t)(id > 0 && id <= NET_ITEM_MAX ? id : 0);
    s->count = (uint16_t)(s->id == 0 ? 0 : count < 0 ? 0 : count > NET_COUNT_MAX ? NET_COUNT_MAX : count);
}

/* The hotbar and bag (netclient sends them only when they changed). */
static void send_inv(const SurviveParts *sp)
{
    NetSlot inv[NET_INV_SLOTS];
    int i;

    for (i = 0; i < HOTBAR_SLOTS; i++)
        put_slot(&inv[i], sp->hotbar->block[i], sp->hotbar->count[i]);
    for (i = 0; i < BAG_SLOTS; i++)
        put_slot(&inv[HOTBAR_SLOTS + i], sp->bag->block[i], sp->bag->count[i]);
    netclient_set_inv(&s_np.nc, inv);
}

/* The chest or furnace open kept in step with the server's (not an
 * enchanting table's, and not a double chest's other half). */
static void box_sync(const SurviveParts *sp)
{
    const Chest *ch = sp->chest;
    bool want = ch->open && !ch->table;
    const Box *b;
    int i;

    if (s_box_open && (!want || ch->x != s_box_at[0] || ch->y != s_box_at[1] || ch->z != s_box_at[2])) {
        netclient_box_close(&s_np.nc);
        s_box_open = false;
    }
    if (want && !s_box_open) {
        netclient_box_open(&s_np.nc, ch->x, ch->y, ch->z);
        s_box_at[0] = ch->x;
        s_box_at[1] = ch->y;
        s_box_at[2] = ch->z;
        s_box_open = true;
        s_box_have = false; /* till its slots come, nothing is sent */
    }
    if (!s_box_have || !(b = box_at(&sp->world->boxes, s_box_at[0], s_box_at[1], s_box_at[2])))
        return;
    for (i = 0; i < NET_BOX_SLOTS; i++) {
        NetSlot now;

        put_slot(&now, b->block[i], b->count[i]);
        if (now.id != s_box[i].id || now.count != s_box[i].count) {
            netclient_box_slot(&s_np.nc, s_box_at[0], s_box_at[1], s_box_at[2], i, now.id, now.count);
            s_box[i] = now;
        }
    }
}

static int cell(float v)
{
    return (int)floorf(v);
}

/* Where the player is and what they do (netplay sends it only when it
 * changed enough). down: R pressed is a swing of the arm. */
static void send_state(const SurviveParts *sp, bool sneak, uint32_t down, float dt)
{
    const Player *p = sp->player;
    bool dead = survival_dead(sp->survival);
    float pitch = sp->cam->pitch / (PI * 0.5f) * 127.0f;
    int held = hotbar_block(sp->hotbar), health = sp->survival->health;
    NetState st;

    memset(&st, 0, sizeof st);
    st.pos.x = net_fix(p->x);
    st.pos.y = net_fix(p->y);
    st.pos.z = net_fix(p->z);
    st.yaw = net_yaw(sp->cam->yaw);
    st.pitch = (int8_t)(pitch > 127.0f ? 127 : pitch < -127.0f ? -127 : (int)pitch);
    if ((down & (KEY_R | KEY_L)) && !dead) /* a hit, or a place or use */
        s_hits++;
    st.hits = s_hits;
    st.held = (uint16_t)(held > 0 && held <= NET_ITEM_MAX ? held : 0);
    st.health = (uint8_t)(health < 0 ? 0 : health > 255 ? 255 : health);
    if (fabsf(p->x - s_last[0]) + fabsf(p->z - s_last[1]) > 0.001f)
        st.flags |= NET_F_WALK;
    if (sneak)
        st.flags |= NET_F_SNEAK;
    if (survive_riding())
        st.flags |= NET_F_RIDE;
    if (p->on_ground)
        st.flags |= NET_F_GROUND;
    if (block_is_water(world_get(sp->world, cell(p->x), cell(p->y), cell(p->z))))
        st.flags |= NET_F_WATER;
    if (dead)
        st.flags |= NET_F_DEAD;
    if (s_was_dead && !dead)
        s_respawn = RESPAWN_SECS;
    s_was_dead = dead;
    if (s_respawn > 0.0f) {
        st.flags |= NET_F_RESPAWN;
        s_respawn -= dt;
    }
    s_last[0] = p->x;
    s_last[1] = p->z;
    netplay_move(&s_np, &st);
}

bool game_net_frame(const SurviveParts *sp, bool sneak, uint32_t down, float dt)
{
    NetPlayHooks h = {on_edited, on_chunk, on_event, NULL};

    if (!s_on)
        return true;
    h.ctx = (void *)sp;
    netplay_pump(&s_np, dt, &h);
    if (s_np.phase == NP_ENDED) {
        memcpy(s_why, s_np.reason, sizeof s_why);
        return false;
    }
    game_net_mirror(&s_np.nc, sp->world, survive_animals(), survive_drops(), dt);
    game_net_remotes_sync(&s_sync, &s_np.nc, remote_players()); /* row 9-16 draws them (view.c) */
    send_inv(sp);
    box_sync(sp);
    send_state(sp, sneak, down, dt);
    return true;
}

void game_net_spill(const SurviveParts *sp)
{
    const Player *p = sp->player;
    int i;

    if (!s_on || sp->rules->mode != GAMEMODE_SURVIVAL || sp->rules->death != DEATH_NORMAL)
        return;
    for (i = 0; i < HOTBAR_SLOTS + BAG_SLOTS + CRAFT_CELLS; i++) {
        int id = i < HOTBAR_SLOTS ? sp->hotbar->block[i]
                 : i < HOTBAR_SLOTS + BAG_SLOTS ? sp->bag->block[i - HOTBAR_SLOTS]
                                                : sp->craft->cell[i - HOTBAR_SLOTS - BAG_SLOTS];
        int n = i < HOTBAR_SLOTS ? sp->hotbar->count[i]
                : i < HOTBAR_SLOTS + BAG_SLOTS ? sp->bag->count[i - HOTBAR_SLOTS]
                                               : sp->craft->count[i - HOTBAR_SLOTS - BAG_SLOTS];

        if (id != BLOCK_AIR && n > 0) /* a tool's uses past 255 go as 255 */
            netclient_drop(&s_np.nc, id, n > 255 ? 255 : n, p->x, p->y + 0.5f, p->z);
    }
}

void game_net_leave(void)
{
    netplay_leave(&s_np);
    memcpy(s_why, s_np.reason, sizeof s_why);
}

const char *game_net_reason(void)
{
    return s_why[0] ? s_why : "THE SERVER WENT AWAY";
}

void game_net_free(void)
{
    netplay_end(&s_np, "LEFT"); /* closes the socket, if still open */
    if (s_on) {
        survive_net(NULL);
        dropped_init(survive_drops());
        creatures_init(survive_animals());
        rides_init(survive_rides()); /* boats put on the server's water */
        remotes_clear(remote_players());
    }
    netplay_free(&s_np);
    s_on = false;
}
