#include <3ds.h>
#include <math.h>

#include "block.h"
#include "figure.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "held.h"
#include "heldpose.h"
#include "item.h"
#include "light.h"
#include "player.h"
#include "remoteplayer_draw.h"
#include "walk.h"

/* Other players in the game (remoteplayer_draw.h), row 9-16. */

#define HELD_ROOM (2 * HELD_VERTS_MAX) /* held things a frame, all players together */
#define BODY_VERTS (REMOTE_MAX * FIGURE_VERTS + HELD_ROOM)
#define TAG_VERTS (REMOTE_MAX * REMOTE_TAG_VERTS)
#define LIGHT_REFRESH 0.5f /* seconds between reads of a player's light */

static RemotePlayers s_rps;
/* Linear memory for the GPU, made on first use; with none, nobody is
 * drawn and the game goes on. */
static MeshVertex *s_body, *s_tags;
static FrameMem s_body_mem, s_tags_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */
static MeshVertex s_block[HELD_VERTS_MAX]; /* a held thing before it goes in the hand */

RemotePlayers *remote_players(void)
{
    return &s_rps;
}

#ifdef BS2_TEST_REMOTE
#define TEST_ID 1
#define TEST_RADIUS 3.0f
#define TEST_AHEAD 6.0f
#define TEST_EVERY 0.1f /* seconds between updates: the network's 10 a second */

/* The feet over the highest solid block near height y at (x, z). */
static float ground(const World *w, float x, float z, float y)
{
    int bx = (int)floorf(x), bz = (int)floorf(z), by;

    for (by = (int)floorf(y) + 8; by > (int)floorf(y) - 16; by--)
        if (block_solid(world_get(w, bx, by, bz)))
            return (float)(by + 1);
    return y;
}

/* Emulator checks only: STEVE walks round a circle in front of the
 * camera's first look, looking about, sneaking 2 seconds in 10 (slower),
 * swinging a pickaxe every 2. */
static void test_walker(const SurviveParts *sp, float dt)
{
    static bool set;
    static float cx, cz, t, next, a;
    RemotePlayer *rp;
    RemoteAt at;
    bool sneak;

    if (!set) {
        float f[3], len;

        camera_forward(sp->cam, f);
        len = hypotf(f[0], f[2]);
        if (len < 0.01f)
            len = f[0] = 1.0f;
        cx = sp->player->x + f[0] / len * TEST_AHEAD;
        cz = sp->player->z + f[2] / len * TEST_AHEAD;
        set = remotes_join(&s_rps, TEST_ID, "Steve", NULL) != NULL;
        return;
    }
    rp = remotes_get(&s_rps, TEST_ID);
    if (!rp)
        return;
    t += dt;
    sneak = fmodf(t, 10.0f) > 8.0f;
    a += dt * WALK_SPEED * (sneak ? 0.3f : 1.0f) / TEST_RADIUS;
    if (t < next)
        return;
    next = t + TEST_EVERY;
    at.x = cx + TEST_RADIUS * sinf(a);
    at.z = cz - TEST_RADIUS * cosf(a);
    at.y = ground(sp->world, at.x, at.z, sp->player->y);
    at.yaw = a + 1.5707963f + 1.2f * sinf(t * 0.7f); /* the way round, and looking about */
    at.pitch = 0.35f * sinf(t * 1.3f);
    rp->sneak = sneak;
    rp->held = ITEM_STONE_PICKAXE;
    if (fmodf(t, 2.0f) < TEST_EVERY)
        remote_swing(rp);
    remote_update(rp, &at);
}
#endif

void remote_draw(const SurviveParts *sp, const Mat4 *mvp, float dt)
{
    int k, m, n = 0, room = HELD_ROOM;

#ifdef BS2_TEST_REMOTE
    test_walker(sp, dt);
#endif
    remotes_step(&s_rps, dt);
    s_body = gpu_frame_mem(&s_body_mem, BODY_VERTS * sizeof *s_body);
    if (!s_body)
        return;
    for (k = 0; k < REMOTE_MAX; k++) {
        RemotePlayer *rp = &s_rps.p[k];
        FigurePose pose;

        if (!rp->live || !rp->have)
            continue;
        if (rp->lit_age < 0.0f || rp->lit_age >= LIGHT_REFRESH) {
            rp->lit = light_world_t(sp->world, (int)floorf(rp->x), (int)floorf(rp->y + PLAYER_EYE),
                                    (int)floorf(rp->z));
            rp->lit_age = 0.0f;
        }
        remote_pose(rp, &pose);
        pose.skin = k + 1; /* their own tiles (remote_skins.h) */
        n += figure_build(s_body + n, &pose);
        m = held_build(rp->held, pose.t, s_block);
        if (m > 0 && m <= room) {
            m = heldpose_on_figure(s_body + n, s_block, m, rp->held, &pose);
            n += m;
            room -= m;
        }
    }
    if (n > 0) {
        GSPGPU_FlushDataCache(s_body, n * sizeof *s_body);
        gpu_draw(s_body, n, mvp);
    }
}

void remote_draw_tags(const Camera *eye, const Mat4 *mvp)
{
    int k, n = 0;

    s_tags = gpu_frame_mem(&s_tags_mem, TAG_VERTS * sizeof *s_tags);
    if (!s_tags)
        return;
    for (k = 0; k < REMOTE_MAX; k++)
        n += remote_tag_build(&s_rps.p[k], eye, s_tags + n);
    if (n == 0)
        return;
    GSPGPU_FlushDataCache(s_tags, n * sizeof *s_tags);
    gpu_set_light(1.0f); /* white at night too */
    gpu_set_fog(0.0f, 0.0f, 0.0f, 0.0f);
    gpu_see_through(true);
    gpu_draw_front(s_tags, n, mvp); /* over walls, as the classic game's */
    gpu_see_through(false);
}

void remote_draw_exit(void)
{
    gpu_frame_mem_free(&s_body_mem);
    gpu_frame_mem_free(&s_tags_mem);
    s_body = s_tags = NULL;
}
