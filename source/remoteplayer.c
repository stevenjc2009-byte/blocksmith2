#include "remoteplayer.h"

#include <math.h>
#include <string.h>

#include "font.h"

/* Other players' moving bodies (remoteplayer.h), row 9-16. */

#define PI 3.14159265f
#define TWO_PI 6.28318531f

/* a into -pi..pi. */
static float wrap_pi(float a)
{
    a = fmodf(a + PI, TWO_PI);
    if (a < 0.0f)
        a += TWO_PI;
    return a - PI;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int remote_name_clean(const char *name, char out[REMOTE_NAME_MAX + 1])
{
    int n = 0;

    for (; name && *name && n < REMOTE_NAME_MAX; name++) {
        char c = *name;

        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        if (c == ' ' ? n == 0 : font_glyph_index(c) < 0)
            continue; /* nothing the font lacks; no space to start */
        out[n++] = c;
    }
    while (n > 0 && out[n - 1] == ' ')
        n--;
    out[n] = '\0';
    if (n == 0) {
        strcpy(out, "PLAYER");
        n = (int)strlen(out);
    }
    return n;
}

void remote_init(RemotePlayer *rp, int id, const char *name, const uint8_t outfit[OUTFIT_PARTS])
{
    memset(rp, 0, sizeof *rp);
    rp->live = true;
    rp->id = id;
    remote_name_clean(name, rp->name);
    if (outfit && outfit_valid(outfit))
        memcpy(rp->outfit, outfit, OUTFIT_PARTS);
    else
        outfit_default(rp->outfit);
    rp->gap = REMOTE_GAP_FIRST;
    rp->lit = 1.0f;
    rp->lit_age = -1.0f;
    figure_walk_init(&rp->walk);
}

void remote_update(RemotePlayer *rp, const RemoteAt *at)
{
    float dx = at->x - rp->x, dy = at->y - rp->y, dz = at->z - rp->z;

    if (!rp->have || dx * dx + dy * dy + dz * dz > REMOTE_SNAP * REMOTE_SNAP) {
        rp->from = rp->to = *at; /* the first, or a jump: there at once */
        rp->x = at->x;
        rp->y = at->y;
        rp->z = at->z;
        rp->head_yaw = rp->body_yaw = at->yaw;
        rp->pitch = at->pitch;
        rp->gap = REMOTE_GAP_FIRST;
        rp->since = 0.0f;
        rp->have = true;
        figure_walk_init(&rp->walk);
        return;
    }
    /* From where it is drawn now, so nothing jumps, over the time the
     * last two updates were apart (and a little more). */
    rp->gap = clampf(rp->since * REMOTE_GAP_SLACK, REMOTE_GAP_MIN, REMOTE_GAP_MAX);
    rp->from.x = rp->x;
    rp->from.y = rp->y;
    rp->from.z = rp->z;
    rp->from.yaw = rp->head_yaw;
    rp->from.pitch = rp->pitch;
    rp->to = *at;
    rp->since = 0.0f;
}

void remote_swing(RemotePlayer *rp)
{
    rp->swing = REMOTE_SWING_TIME;
}

void remote_step(RemotePlayer *rp, float dt)
{
    float k, nx, nz, moved, turn, ease;

    if (!rp->live || !rp->have)
        return;
    if (!(dt > 0.0f))
        dt = 0.0f;
    rp->since += dt;
    k = clampf(rp->since / rp->gap, 0.0f, 1.0f);
    nx = rp->from.x + (rp->to.x - rp->from.x) * k;
    nz = rp->from.z + (rp->to.z - rp->from.z) * k;
    moved = hypotf(nx - rp->x, nz - rp->z);
    rp->speed = dt > 0.0f ? moved / dt : 0.0f;
    rp->x = nx;
    rp->y = rp->from.y + (rp->to.y - rp->from.y) * k;
    rp->z = nz;
    rp->head_yaw = rp->from.yaw + wrap_pi(rp->to.yaw - rp->from.yaw) * k; /* the short way round */
    rp->pitch = rp->from.pitch + (rp->to.pitch - rp->from.pitch) * k;
    figure_walk(&rp->walk, moved, dt, false);

    /* The body turns after the look as they walk, and never lets the head
     * turn past REMOTE_HEAD_MAX. */
    turn = wrap_pi(rp->head_yaw - rp->body_yaw);
    if (rp->speed > REMOTE_MOVING) {
        ease = clampf(dt * REMOTE_BODY_EASE, 0.0f, 1.0f);
        rp->body_yaw += turn * ease;
        turn = wrap_pi(rp->head_yaw - rp->body_yaw);
    }
    if (turn > REMOTE_HEAD_MAX)
        rp->body_yaw = rp->head_yaw - REMOTE_HEAD_MAX;
    else if (turn < -REMOTE_HEAD_MAX)
        rp->body_yaw = rp->head_yaw + REMOTE_HEAD_MAX;
    rp->body_yaw = wrap_pi(rp->body_yaw);
    rp->swing = rp->swing > dt ? rp->swing - dt : 0.0f;
    if (rp->lit_age >= 0.0f)
        rp->lit_age += dt;
}

float remote_head_turn(const RemotePlayer *rp)
{
    return wrap_pi(rp->head_yaw - rp->body_yaw); /* remote_step() keeps it in range */
}

void remote_pose(const RemotePlayer *rp, FigurePose *pose)
{
    memset(pose, 0, sizeof *pose);
    pose->x = rp->x;
    pose->y = rp->y;
    pose->z = rp->z;
    pose->yaw = rp->body_yaw;
    pose->head = remote_head_turn(rp);
    pose->pitch = rp->pitch;
    pose->swing = figure_swing(&rp->walk);
    pose->hit = rp->swing > 0.0f ? sinf(PI * (1.0f - rp->swing / REMOTE_SWING_TIME)) : 0.0f;
    pose->lean = rp->sneak;
    pose->t = rp->lit;
}

void remotes_clear(RemotePlayers *rps)
{
    memset(rps, 0, sizeof *rps);
}

RemotePlayer *remotes_get(RemotePlayers *rps, int id)
{
    int k;

    for (k = 0; k < REMOTE_MAX; k++)
        if (rps->p[k].live && rps->p[k].id == id)
            return &rps->p[k];
    return NULL;
}

RemotePlayer *remotes_join(RemotePlayers *rps, int id, const char *name, const uint8_t outfit[OUTFIT_PARTS])
{
    RemotePlayer *rp = remotes_get(rps, id);
    int k;

    if (rp) { /* again: a new name and look, the same body */
        remote_name_clean(name, rp->name);
        if (outfit && outfit_valid(outfit))
            memcpy(rp->outfit, outfit, OUTFIT_PARTS);
        return rp;
    }
    for (k = 0; k < REMOTE_MAX; k++)
        if (!rps->p[k].live) {
            remote_init(&rps->p[k], id, name, outfit);
            return &rps->p[k];
        }
    return NULL;
}

void remotes_leave(RemotePlayers *rps, int id)
{
    RemotePlayer *rp = remotes_get(rps, id);

    if (rp)
        memset(rp, 0, sizeof *rp);
}

void remotes_step(RemotePlayers *rps, float dt)
{
    int k;

    for (k = 0; k < REMOTE_MAX; k++)
        remote_step(&rps->p[k], dt);
}
