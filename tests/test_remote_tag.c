#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "blocktex_tag.h"
#include "camera.h"
#include "font.h"
#include "player.h"
#include "remoteplayer.h"
#include "test.h"

/* Row 9-16: other players' name tags. Over the head, facing the camera
 * from any way it looks, a dark box with white letters, as big on screen
 * far as near (up to a point), gone past 32 blocks. */

static MeshVertex s_v[REMOTE_TAG_VERTS];
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static RemotePlayer s_rp;

/* A player standing at (0.5, 64, 0.5) named name, heard once. */
static void stand(const char *name)
{
    RemoteAt at = { 0.5f, 64.0f, 0.5f, 0.0f, 0.0f };

    remote_init(&s_rp, 1, name, NULL);
    remote_update(&s_rp, &at);
}

/* An eye d blocks from the tag's bottom middle, looking at it from yaw
 * (the camera's own yaw) and pitch. */
static Camera eye_at(float d, float yaw, float pitch)
{
    Camera c;
    float ay = 64.0f + PLAYER_HEIGHT + REMOTE_TAG_LIFT;

    memset(&c, 0, sizeof c);
    c.yaw = yaw;
    c.pitch = pitch;
    c.x = 0.5f - sinf(yaw) * cosf(pitch) * d; /* back along camera_forward() */
    c.y = ay - sinf(pitch) * d;
    c.z = 0.5f + cosf(yaw) * cosf(pitch) * d;
    return c;
}

/* The tag's width across, blocks. */
static float width(int n)
{
    float lo = 1e9f, hi = -1e9f;
    int i;

    for (i = 0; i < n; i++) {
        float a = s_v[i].x * cosf(0.0f) + s_v[i].z * sinf(0.0f);

        lo = a < lo ? a : lo;
        hi = a > hi ? a : hi;
    }
    return hi - lo;
}

/* Triangles not turned to face c (counter-clockwise seen from it). */
static int turned_away(int n, const Camera *c)
{
    int i, bad = 0;

    for (i = 0; i + 2 < n; i += 3) {
        const MeshVertex *a = &s_v[i], *b = &s_v[i + 1], *d = &s_v[i + 2];
        float e1[3] = { b->x - a->x, b->y - a->y, b->z - a->z };
        float e2[3] = { d->x - a->x, d->y - a->y, d->z - a->z };
        float nx = e1[1] * e2[2] - e1[2] * e2[1];
        float ny = e1[2] * e2[0] - e1[0] * e2[2];
        float nz = e1[0] * e2[1] - e1[1] * e2[0];

        bad += nx * (c->x - a->x) + ny * (c->y - a->y) + nz * (c->z - a->z) <= 0.0f;
    }
    return bad;
}

/* The atlas texel in the middle of the vertices from i's rectangle. */
static uint32_t texel_mid(int i)
{
    float u = 0.0f, v = 0.0f;
    int k;

    for (k = 0; k < MESH_FACE_VERTS; k++) {
        u += s_v[i + k].u / MESH_FACE_VERTS;
        v += s_v[i + k].v / MESH_FACE_VERTS;
    }
    return s_atlas[(int)((1.0f - v) * BLOCKTEX_HEIGHT) * BLOCKTEX_SIZE + (int)(u * BLOCKTEX_SIZE)];
}

void test_remote_tag(void)
{
    const float yaws[] = { 0.0f, 1.0f, 2.5f, 4.0f, 5.9f };
    const float pitches[] = { -1.0f, 0.0f, 0.6f };
    Camera c = eye_at(5.0f, 0.3f, 0.0f);
    float near_w, far_w, low = 1e9f;
    int n, i, j, bad = 0, lit = 0, dark = 0, above = 0;

    stand("Steve");
    n = remote_tag_build(&s_rp, &c, s_v);
    CHECK_EQ_INT(n, 6 * MESH_FACE_VERTS); /* the box and S T E V E */
    for (i = 0; i < n; i++) {
        low = s_v[i].y < low ? s_v[i].y : low;
        if (i < MESH_FACE_VERTS)
            dark += s_v[i].r == 0.0f && s_v[i].g == 0.0f && s_v[i].b == 0.0f;
        else
            lit += s_v[i].r == 1.0f && s_v[i].g == 1.0f && s_v[i].b == 1.0f;
        above += s_v[i].t == 0.0f;
    }
    CHECK_EQ_INT(dark, MESH_FACE_VERTS);         /* the box drawn dark */
    CHECK_EQ_INT(lit, n - MESH_FACE_VERTS);      /* the letters white */
    CHECK_EQ_INT(above, n);                      /* no torch light: lit by gpu_set_light() */
    CHECK_EQ_INT(low >= 64.0f + PLAYER_HEIGHT + REMOTE_TAG_LIFT - 1e-4f, 1); /* over the head */

    /* The atlas: a see-through white box, solid white ink. */
    blocktex_build(s_atlas);
    CHECK_EQ_INT((int)(texel_mid(0) & 0xFF), BLOCKTEX_TAG_ALPHA);
    CHECK_EQ_INT((int)(texel_mid(0) >> 8), 0xFFFFFF);
    CHECK_EQ_INT(BLOCKTEX_TAG_ALPHA >= 0x80 && BLOCKTEX_TAG_ALPHA < 0xFF, 1); /* passes the alpha test */
    for (i = MESH_FACE_VERTS, j = 0; i < n; i += MESH_FACE_VERTS) {
        /* Its bottom-left and top-right corners' texels (inset, so inside). */
        int x0 = (int)(s_v[i].u * BLOCKTEX_SIZE), x1 = (int)(s_v[i + 2].u * BLOCKTEX_SIZE);
        int y0 = (int)((1.0f - s_v[i + 2].v) * BLOCKTEX_HEIGHT);
        int y1 = (int)((1.0f - s_v[i].v) * BLOCKTEX_HEIGHT);
        int x, y;

        j += x1 - x0 != FONT_W - 1 || y1 - y0 != FONT_H - 1; /* the letter's 5 by 7 */
        for (y = y0; y <= y1; y++)
            for (x = x0; x <= x1; x++) {
                uint32_t t = s_atlas[y * BLOCKTEX_SIZE + x];

                j += (t & 0xFF) == 0xFF && t != 0xFFFFFFFFu; /* any ink not white */
            }
    }
    CHECK_EQ_INT(j, 0);

    /* Facing the camera whichever way it looks. */
    for (i = 0; i < 5; i++)
        for (j = 0; j < 3; j++) {
            c = eye_at(8.0f, yaws[i], pitches[j]);
            n = remote_tag_build(&s_rp, &c, s_v);
            bad += n != 6 * MESH_FACE_VERTS || turned_away(n, &c) != 0;
        }
    CHECK_EQ_INT(bad, 0);

    /* Shown to 32 blocks, gone after. */
    c = eye_at(REMOTE_TAG_FAR - 1.0f, 0.0f, 0.0f);
    CHECK_EQ_INT(remote_tag_build(&s_rp, &c, s_v), 6 * MESH_FACE_VERTS);
    far_w = width(6 * MESH_FACE_VERTS);
    c = eye_at(REMOTE_TAG_FAR + 1.0f, 0.0f, 0.0f);
    CHECK_EQ_INT(remote_tag_build(&s_rp, &c, s_v), 0);
    c = eye_at(REMOTE_TAG_FAR + 1.0f, 2.0f, 0.5f);
    CHECK_EQ_INT(remote_tag_build(&s_rp, &c, s_v), 0);

    /* Bigger further off, so still readable: a font pixel at least
     * REMOTE_TAG_GROW of the way there. */
    c = eye_at(2.0f, 0.0f, 0.0f);
    remote_tag_build(&s_rp, &c, s_v);
    near_w = width(6 * MESH_FACE_VERTS);
    CHECK_EQ_INT(far_w > 3.0f * near_w, 1);
    CHECK_EQ_INT(far_w / (REMOTE_TAG_FAR - 1.0f) >= 31.0f * REMOTE_TAG_GROW - 1e-4f, 1);
    CHECK_EQ_INT(near_w >= 31.0f * REMOTE_TAG_PX - 1e-4f, 1);

    /* A space takes room but draws nothing; nobody there or not yet
     * heard, no tag; sneaking, lower. */
    stand("A B");
    c = eye_at(5.0f, 0.0f, 0.0f);
    CHECK_EQ_INT(remote_tag_build(&s_rp, &c, s_v), 3 * MESH_FACE_VERTS);
    s_rp.sneak = true;
    remote_tag_build(&s_rp, &c, s_v);
    CHECK_NEAR(s_v[0].y, 64.0f + PLAYER_HEIGHT + REMOTE_TAG_LIFT - REMOTE_TAG_SNEAK, 1e-4);
    remote_init(&s_rp, 2, "X", NULL);
    CHECK_EQ_INT(remote_tag_build(&s_rp, &c, s_v), 0);
    stand("X");
    s_rp.live = false;
    CHECK_EQ_INT(remote_tag_build(&s_rp, &c, s_v), 0);
}
