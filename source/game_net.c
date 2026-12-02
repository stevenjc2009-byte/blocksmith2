#include <3ds.h>
#include <math.h>
#include <string.h>

#include "block.h"
#include "box.h"
#include "game_net.h"
#include "hand.h"
#include "item.h"
#include "knock.h"
#include "meshes.h"
#include "monster.h"
#include "netbox.h"
#include "netchat.h"
#include "netmobs.h"
#include "netsock.h"
#include "remoteplayer_draw.h"
#include "ride.h"
#include "survive_ride.h"
#include "survive_vill.h"
#include "trade_ui.h"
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
static NetBoxSync s_box;     /* mp-: the chest or furnace open, both halves of a double chest */
static Knock s_knock;        /* mp-: a monster's push, dying away */
static ChatLog s_chat;       /* mp-: the server's chat and who came and went */
static uint8_t s_hits;
static bool s_was_dead;
static float s_respawn;      /* seconds left to send NET_F_RESPAWN */
static float s_last[2];      /* the feet last frame, for NET_F_WALK */
static char s_why[NP_REASON];
static NetRemoteSync s_sync; /* the other players into remote_players() */

bool game_net_join(const JoinForm *f, const uint8_t outfit[NET_OUTFIT], const char **why)
{
    NetPipe pipe;
    HostAddr a;

    *why = joinform_target(f->code, &a);
    if (*why)
        return false;
    if (!netsock_open(&pipe, &a, why))
        return false;
    netplay_begin(&s_np, &pipe, f->id, f->name, outfit);
    s_on = false;
    s_why[0] = 0;
    return true;
}

int game_net_wait(float dt)
{
    netplay_pump(&s_np, dt, NULL);
    if (s_np.phase == NP_ENDED) {
        const char *better = netsock_why(); /* a name not found says more than "could not connect" */
        memcpy(s_why, s_np.reason, sizeof s_why);
        if (better && !strcmp(s_why, "COULD NOT CONNECT") && strlen(better) < sizeof s_why)
            memcpy(s_why, better, strlen(better) + 1);
    }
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

/* mp-: L on an animal: a villager's panel opens or shuts here and the
 * server is told; a pet asks it (netmobs.h). */
static bool on_use(const SurviveParts *sp, int animal)
{
    TradeUi *t = trade_ui_get();

    if (survive_vill_use(sp, animal)) {
        netclient_use(&s_np.nc, t->open ? t->villager : (int)NET_MOB_NONE, BLOCK_AIR);
        return true;
    }
    return netmobs_pet_use(&s_np.nc, survive_animals(), sp->hotbar->block[sp->hotbar->chosen], animal);
}

static void on_trade(int villager, int offer)
{
    netclient_trade(&s_np.nc, villager, offer);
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
    survive_net(on_hit, on_use);
    trade_ui_net(on_trade);
    trade_ui_close(trade_ui_get());
    game_net_dim_join(sp, wl->dim); /* und-: the world the server has us in */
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
    netbox_reset(&s_box);
    netchat_init(&s_chat);
    s_knock.vx = s_knock.vz = 0.0f;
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

/* Every other event the server sent (ctx: the SurviveParts). */
static void on_event(void *ctx, const NetEvent *ev)
{
    const SurviveParts *sp = ctx;
    Player *p = sp->player;
    bool tamed = false;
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
        if (!survival_dead(sp->survival) && survival_hurt(sp->survival, sp->rules, ev->hurt.damage) > 0) {
            if (p->on_ground) /* as survive_life.c: a bump up from the ground */
                p->vy = MONSTER_KNOCK_UP;
            knock_hit(&s_knock, ev->hurt.kx, ev->hurt.kz); /* mp-: and away from it */
        }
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
        netbox_take(&s_box, &s_np.nc.box_ring[ev->slot % NETC_BOX_RING], &sp->world->boxes);
        break;
    case NETC_EV_BOX_SLOT:
        netbox_take_slot(&s_box, &ev->box_slot, &sp->world->boxes);
        break;
    case NETC_EV_PET: /* mp-: what the server made of a bone or a trade */
    case NETC_EV_TRADED:
        if (netmobs_event(ev, sp->hotbar, sp->bag, trade_ui_get(), sp->rules->mode == GAMEMODE_SURVIVAL, &tamed) &&
            ev->mob.creature < CREATURE_MAX) {
            const Creature *c = &survive_animals()->c[ev->mob.creature];

            hand_pet_burst(sp->world, c->x, c->y + creature_height(c->kind) + 0.1f, c->z, tamed);
        }
        break;
    case NETC_EV_DIM: /* und-: the server took us across */
        netbox_reset(&s_box);
        game_net_dim(sp, ev);
        break;
    default: /* mp-: chat (and who came and went) and signs; the roster's names go on the players' tags */
        netchat_event(&s_chat, &s_np.nc, ev, &sp->world->signs);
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

const ChatLog *game_net_chat(void)
{
    return &s_chat;
}

void game_net_sign(int x, int y, int z, const char *text)
{
    if (s_on)
        netclient_sign(&s_np.nc, x, y, z, text);
}

NetClient *game_net_client(void)
{
    return s_on ? &s_np.nc : NULL;
}

void game_net_knock(float *vx, float *vz, float dt)
{
    if (s_on)
        knock_walk(&s_knock, vx, vz, dt);
}

bool game_net_box_wait(const Chest *ch)
{
    return s_on && netbox_waiting(&s_box, ch);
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
    netmobs_frame(survive_animals(), trade_ui_get(), sp->player->x, sp->player->z);
    game_net_remotes_sync(&s_sync, &s_np.nc, remote_players()); /* row 9-16 draws them (view.c) */
    send_inv(sp);
    netbox_sync(&s_box, &s_np.nc, sp->chest, &sp->world->boxes);
    netbox_step(&s_box, &sp->world->boxes, dt);
    netchat_step(&s_chat, dt);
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
        survive_net(NULL, NULL);
        trade_ui_net(NULL);
        trade_ui_close(trade_ui_get());
        game_net_dim_free();
        dropped_init(survive_drops());
        creatures_init(survive_animals());
        rides_init(survive_rides()); /* boats put on the server's water */
        remotes_clear(remote_players());
    }
    netplay_free(&s_np);
    s_on = false;
}
