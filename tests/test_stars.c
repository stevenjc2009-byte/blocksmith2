#include <math.h>
#include <string.h>

#include "sky.h"
#include "stars.h"
#include "test.h"

/* LIGHT-4 (opt/looks): the stars. */

static MeshVertex s_a[STARS_VERTS_MAX], s_b[STARS_VERTS_MAX];
static const float k_uv[4] = { 0.25f, 0.25f, 0.5f, 0.5f };

/* The quad's normal dotted with its position from the eye: negative when the square faces the eye. */
static float facing(const MeshVertex *q)
{
    float ax = q[1].x - q[0].x, ay = q[1].y - q[0].y, az = q[1].z - q[0].z;
    float bx = q[2].x - q[0].x, by = q[2].y - q[0].y, bz = q[2].z - q[0].z;
    float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;

    return nx * q[0].x + ny * q[0].y + nz * q[0].z;
}

static void fade_curve(void)
{
    CHECK_NEAR(stars_fade(0.6f, 0.0f), 0.0f, 1e-6);   /* noon: none */
    CHECK_NEAR(stars_fade(-0.02f, 0.0f), 0.0f, 1e-6); /* sun just set: none yet */
    CHECK_NEAR(stars_fade(-0.2f, 0.0f), 1.0f, 1e-6);  /* well into the night: full */
    CHECK_EQ_INT(stars_fade(-0.11f, 0.0f) > 0.2f && stars_fade(-0.11f, 0.0f) < 0.8f, 1);
    CHECK_EQ_INT(stars_fade(-0.15f, 0.0f) > stars_fade(-0.08f, 0.0f), 1); /* deeper night, brighter */
    CHECK_NEAR(stars_fade(-0.5f, 0.5f), 0.0f, 1e-6);  /* half-strength rain: gone */
    CHECK_EQ_INT(stars_fade(-0.5f, 0.2f) > 0.0f && stars_fade(-0.5f, 0.2f) < 1.0f, 1);
}

static void built(void)
{
    SkyLook sun;
    float angle;
    int i, n, a, bad_r = 0, bad_face = 0, bad_below = 0, quads = 0;

    CHECK_EQ_INT(stars_build(0.0f, 0.0f, 0x16203EFFu, k_uv, s_a), 0); /* no fade: nothing drawn */
    for (a = 0; a < 8; a++) {
        angle = 6.2831853f * (float)a / 8.0f;
        n = stars_build(angle, 1.0f, 0x16203EFFu, k_uv, s_a);
        CHECK_EQ_INT(n % 6, 0);
        CHECK_EQ_INT(n >= 6 * 45 && n <= 6 * 135, 1); /* about half the hundred are above the horizon */
        for (i = 0; i < n; i++) {
            float r = sqrtf(s_a[i].x * s_a[i].x + s_a[i].y * s_a[i].y + s_a[i].z * s_a[i].z);

            bad_r += r < 97.0f || r > 103.0f;
            bad_below += s_a[i].y < -0.03f * SKY_DIST - 1.5f;
        }
        for (i = 0; i + 6 <= n; i += 6) {
            quads++;
            bad_face += !(facing(&s_a[i]) < 0.0f);
        }
    }
    CHECK_EQ_INT(bad_r, 0);     /* all on the sky sphere, as far as the sun */
    CHECK_EQ_INT(bad_below, 0); /* none under the horizon */
    CHECK_EQ_INT(bad_face, 0);  /* every square faces the eye */
    printf("looks: stars %d quads over 8 angles, last draw %d vertices\n", quads, n);
    /* The same winding as the sun's square. */
    sky_look(0.0f, &sun);
    {
        MeshVertex q[SKY_QUADS_MAX];

        CHECK_EQ_INT(sky_quads(&sun, q) >= 6 && facing(q) < 0.0f, 1);
    }
}

static void turns(void)
{
    int n1 = stars_build(0.0f, 1.0f, 0x16203EFFu, k_uv, s_a);
    int n2 = stars_build(1.0f, 1.0f, 0x16203EFFu, k_uv, s_b);
    int moved = 0, i;

    for (i = 0; i < 6 && i < n1 && i < n2; i++)
        moved += fabsf(s_a[i].x - s_b[i].x) + fabsf(s_a[i].y - s_b[i].y) > 1.0f;
    CHECK_EQ_INT(moved >= 1, 1); /* the sky turns with the sun */
    /* Stars sit still in the sky while it turns: the same star is a whole turn on. */
    n1 = stars_build(0.3f, 1.0f, 0x16203EFFu, k_uv, s_a);
    n2 = stars_build(0.3f + 6.2831853f, 1.0f, 0x16203EFFu, k_uv, s_b);
    CHECK_EQ_INT(n1, n2);
    CHECK_EQ_INT(n1 > 0 && fabsf(s_a[0].x - s_b[0].x) < 0.01f, 1);
}

static void colours(void)
{
    int n = stars_build(0.5f, 1.0f, 0x16203EFFu, k_uv, s_a), i, bad = 0, bright = 0;

    for (i = 0; i < n; i++) {
        bad += s_a[i].r < 0.085f || s_a[i].r > 1.0f || s_a[i].b < 0.2f;
        bright += s_a[i].r > 0.5f;
    }
    CHECK_EQ_INT(bad, 0);            /* lit from the sky's own blue towards white */
    CHECK_EQ_INT(bright > 0, 1);     /* and some are well lit */
    n = stars_build(0.5f, 0.3f, 0x16203EFFu, k_uv, s_b);
    CHECK_EQ_INT(n > 0 && s_b[0].r < s_a[0].r + 0.001f, 1); /* less fade, dimmer */
}

void test_stars(void)
{
    fade_curve();
    built();
    turns();
    colours();
}
