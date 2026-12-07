#include "fish.h"

#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "enchant.h"
#include "item.h"
#include "item_more.h"
#include "tool.h"
#include "water.h"

/* Fishing (fish.h). */

static uint32_t next(Fish *f)
{
    f->rng = f->rng * 1664525u + 1013904223u;
    return f->rng >> 8;
}

static float wait_time(Fish *f)
{
    return (FISH_WAIT_MIN + (FISH_WAIT_MAX - FISH_WAIT_MIN) * (float)(next(f) % 10001u) / 10000.0f) *
           f->scale;
}

float fish_bite_scale(bool raining, float t)
{
    float k = raining ? FISH_SCALE_RAIN : 1.0f;

    if (t < FISH_EDGE || t > 1.0f - FISH_EDGE || fabsf(t - 0.5f) < FISH_EDGE)
        return k * FISH_SCALE_EDGE;
    return t > 0.55f && t < 0.95f ? k * FISH_SCALE_NIGHT : k;
}

void fish_init(Fish *f, uint32_t seed)
{
    f->state = FISH_NONE;
    f->x = f->y = f->z = 0.0f;
    f->vx = f->vy = f->vz = 0.0f;
    f->wait = 0.0f;
    f->scale = 1.0f;
    f->rng = seed;
}

void fish_cast(Fish *f, float ex, float ey, float ez, const float fwd[3])
{
    f->state = FISH_FLYING;
    f->x = ex + fwd[0] * 0.5f; /* clear of the player's own head */
    f->y = ey + fwd[1] * 0.5f;
    f->z = ez + fwd[2] * 0.5f;
    f->vx = fwd[0] * FISH_SPEED;
    f->vy = fwd[1] * FISH_SPEED + 3.0f; /* a little up, so it arcs */
    f->vz = fwd[2] * FISH_SPEED;
    f->wait = 0.0f;
}

bool fish_out(const Fish *f)
{
    return f->state != FISH_NONE;
}

bool fish_reels_first(const Fish *f, int held)
{
    return fish_out(f) && held == ITEM_FISHING_ROD;
}

static int block_at(const World *w, float x, float y, float z)
{
    return world_get(w, (int)floorf(x), (int)floorf(y), (int)floorf(z));
}

/* The top of the water the bobber is in at (x, y, z), going up through
 * water above it: the surface it floats on. */
static float surface(const World *w, float x, float y, float z)
{
    int bx = (int)floorf(x), by = (int)floorf(y), bz = (int)floorf(z), k;

    for (k = 0; k < 16 && block_is_water(world_get(w, bx, by + 1, bz)); k++)
        by++;
    return (float)by + water_height(world_get(w, bx, by, bz));
}

/* Is the bobber, floating at height y, still on water? */
static bool on_water(const World *w, const Fish *f)
{
    return block_is_water(block_at(w, f->x, f->y - 0.01f, f->z));
}

static int fly(Fish *f, const World *w, float dt)
{
    float nx = f->x + f->vx * dt, ny = f->y + f->vy * dt, nz = f->z + f->vz * dt;
    int b = block_at(w, nx, ny, nz);

    f->vy -= FISH_GRAVITY * dt;
    if (block_is_water(b) && ny <= floorf(ny) + water_height(b)) {
        f->x = nx;
        f->z = nz;
        f->y = surface(w, nx, ny, nz);
        f->state = FISH_WAITING;
        f->wait = wait_time(f);
        return FISH_EV_SPLASH;
    }
    if (block_solid(b)) { /* stopped where it was */
        f->state = FISH_LANDED;
        return FISH_EV_NONE;
    }
    f->x = nx;
    f->y = ny;
    f->z = nz;
    return FISH_EV_NONE;
}

int fish_step(Fish *f, const World *w, float px, float py, float pz, float dt)
{
    float dx = f->x - px, dy = f->y - py, dz = f->z - pz;

    if (f->state == FISH_NONE)
        return FISH_EV_NONE;
    if (f->y < 0.0f || dx * dx + dy * dy + dz * dz > FISH_REACH * FISH_REACH) {
        f->state = FISH_NONE;
        return FISH_EV_GONE;
    }
    switch (f->state) {
    case FISH_FLYING:
        return fly(f, w, dt);
    case FISH_WAITING:
    case FISH_BITE:
        if (!on_water(w, f)) { /* the water went: it lies there */
            f->state = FISH_LANDED;
            return FISH_EV_NONE;
        }
        f->wait -= dt;
        if (f->wait > 0.0f)
            return FISH_EV_NONE;
        if (f->state == FISH_WAITING) {
            f->state = FISH_BITE;
            f->wait = FISH_BITE_S;
            return FISH_EV_BITE;
        }
        f->state = FISH_WAITING; /* too slow: it got away; wait for another */
        f->wait = wait_time(f);
        return FISH_EV_NONE;
    default:
        return FISH_EV_NONE;
    }
}

int fish_catch(int roll, uint32_t pick, int *count)
{
    static const int k_tools[3] = { ITEM_STONE_PICKAXE, ITEM_STONE_AXE, ITEM_STONE_SHOVEL };
    int tool, kinds[ENCH_KINDS_LEVELLED], n = 0, k, id;

    *count = 1;
    if (roll < 85)
        return item_more_fish(pick); /* ITM-12: raw fish, salmon or a puffer */
    if (roll < 90)
        return ITEM_STICK;
    if (roll < 95)
        return ITEM_STRING;
    tool = k_tools[pick % 3u];
    for (k = 1; k <= ENCH_KINDS_LEVELLED; k++) /* the sea gives no Silk Touch */
        if (ench_allowed(tool, k))
            kinds[n++] = k;
    id = ench_apply(tool, kinds[pick / 3u % (uint32_t)n], 1 + (int)(pick / 9u % ENCH_LEVEL_MAX));
    *count = tool_uses(id);
    return id;
}

int fish_reel(Fish *f, int *count)
{
    int id = BLOCK_AIR, roll;

    *count = 0;
    if (f->state == FISH_BITE) {
        roll = (int)(next(f) % 100u);
        id = fish_catch(roll, next(f), count);
    }
    f->state = FISH_NONE;
    return id;
}

/* Corner k (0 .. 3, round the square) of a quad from a to b, w wide across
 * side s. */
static void corner(MeshVertex *o, const float a[3], const float b[3], const float s[3], float w,
                   int k, const float uv[4], float t)
{
    const float *p = k < 2 ? a : b; /* round the square: a's two corners, then b's */
    float side = k == 0 || k == 3 ? -0.5f * w : 0.5f * w;

    o->x = p[0] + s[0] * side;
    o->y = p[1] + s[1] * side;
    o->z = p[2] + s[2] * side;
    o->u = side < 0.0f ? uv[0] : uv[2]; /* across: u */
    o->v = k < 2 ? uv[1] : uv[3];       /* along, a at the bottom: v */
    o->r = o->g = o->b = 1.0f;
    o->t = t;
}

static int quad(MeshVertex *out, const float a[3], const float b[3], const float s[3], float w,
                const float uv[4], float t)
{
    static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    int v;

    for (v = 0; v < MESH_FACE_VERTS; v++)
        corner(&out[v], a, b, s, w, k_order[v], uv, t);
    return MESH_FACE_VERTS;
}

int fish_build(const Fish *f, const Camera *cam, float tx, float ty, float tz, float t,
               MeshVertex out[FISH_VERTS_MAX])
{
    float fw[3], rt[3], up[3], a[3], b[3], d[3], s[3], uv[4], len;
    float mid = f->y + FISH_SIZE * 0.2f - (f->state == FISH_BITE ? FISH_DIP : 0.0f);
    int n;

    if (f->state == FISH_NONE)
        return 0;
    camera_forward(cam, fw);
    rt[0] = cosf(cam->yaw);
    rt[1] = 0.0f;
    rt[2] = sinf(cam->yaw);
    up[0] = rt[1] * fw[2] - rt[2] * fw[1];
    up[1] = rt[2] * fw[0] - rt[0] * fw[2];
    up[2] = rt[0] * fw[1] - rt[1] * fw[0];
    /* The bobber: a square from its bottom middle to its top middle, as wide. */
    a[0] = f->x - up[0] * FISH_SIZE * 0.5f;
    a[1] = mid - up[1] * FISH_SIZE * 0.5f;
    a[2] = f->z - up[2] * FISH_SIZE * 0.5f;
    b[0] = f->x + up[0] * FISH_SIZE * 0.5f;
    b[1] = mid + up[1] * FISH_SIZE * 0.5f;
    b[2] = f->z + up[2] * FISH_SIZE * 0.5f;
    blocktex_tile_uv(TILE_BOBBER, uv);
    n = quad(out, a, b, rt, FISH_SIZE, uv, t); /* its v runs up, its u across rt */
    /* The line: from the tip to the bobber's top, across the way the camera looks. */
    a[0] = tx;
    a[1] = ty;
    a[2] = tz;
    b[0] = f->x;
    b[1] = mid + FISH_SIZE * 0.35f;
    b[2] = f->z;
    d[0] = b[0] - a[0];
    d[1] = b[1] - a[1];
    d[2] = b[2] - a[2];
    s[0] = fw[1] * d[2] - fw[2] * d[1]; /* fw x d: so it faces the camera, as the bobber does */
    s[1] = fw[2] * d[0] - fw[0] * d[2];
    s[2] = fw[0] * d[1] - fw[1] * d[0];
    len = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (len < 1e-4f)
        return n; /* looked at end on: no width to draw */
    s[0] /= len;
    s[1] /= len;
    s[2] /= len;
    blocktex_sub_uv(TILE_BOBBER, BLOCKTEX_BOBBER_LINE_X, BLOCKTEX_BOBBER_LINE_Y,
                    BLOCKTEX_BOBBER_LINE_X + 1, BLOCKTEX_BOBBER_LINE_Y + 1, uv);
    return n + quad(out + n, a, b, s, FISH_LINE_W, uv, t);
}
