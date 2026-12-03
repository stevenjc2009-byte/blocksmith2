#include <math.h>

#include "gpu_shade.h"
#include "test.h"

/* LIGHT-2 (opt/looks): the torch light flickers a little. */

static void range(void)
{
    float lo = 1.0f, hi = 0.0f, sum = 0.0f, worst = 0.0f, prev = shade_flicker(0.0f);
    int i, n = 100000;

    for (i = 1; i <= n; i++) {
        float f = shade_flicker((float)i / 30.0f), d = fabsf(f - prev);

        lo = f < lo ? f : lo;
        hi = f > hi ? f : hi;
        sum += f;
        worst = d > worst ? d : worst;
        prev = f;
    }
    CHECK_EQ_INT(lo >= 0.0f && hi <= SHADE_FLICKER_MAX + 1e-6f, 1); /* never brighter than steady, never under 90% */
    CHECK_EQ_INT(hi > 0.07f && lo < 0.03f, 1);                      /* and it does move */
    CHECK_EQ_INT(sum / (float)n > 0.03f && sum / (float)n < 0.07f, 1);
    CHECK_EQ_INT(worst < 0.04f, 1); /* a frame to the next: a flicker, not a strobe */
    printf("looks: flicker %.3f..%.3f, mean %.3f, biggest frame step %.3f\n", lo, hi, sum / (float)n, worst);
}

static void uniforms(void)
{
    Shade s = { .dip = 0.0f }; /* zeroed */
    ShadeMesh m;
    ShadeUni steady, dim;
    Mat4 id = { { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } } };
    int k;

    shade_light(&s, 1.0f, 1.0f, 1.0f);
    shade_fog(&s, 0.0f, 0.0f, 0.0f, 10.0f, 50.0f, false);
    shade_mesh_plain(&m);
    shade_look(&s, 0.0f, 0.0f);
    shade_uniforms(&s, &m, &id, &steady);
    shade_look(&s, 0.1f, 0.0f);
    shade_uniforms(&s, &m, &id, &dim);
    CHECK_NEAR(steady.warmk[0], 1.0f, 1e-6);
    CHECK_NEAR(steady.warmk[1], 0.85f, 1e-6);
    for (k = 0; k < 3; k++) {
        CHECK_NEAR(dim.warmk[k], steady.warmk[k] * 0.9f, 1e-6); /* the torch sinks 10% */
        CHECK_NEAR(dim.lightk[k], steady.lightk[k], 1e-9);      /* the sun and the cave do not */
        CHECK_NEAR(dim.cavek[k], steady.cavek[k], 1e-9);
    }
}

void test_flicker(void)
{
    range();
    uniforms();
}
