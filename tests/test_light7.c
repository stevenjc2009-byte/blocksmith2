#include "gpu_shade.h"
#include "light.h"
#include "test.h"

/* LIGHT-7 (opt/looks): deep caves are darker. */

static void depth(void)
{
    CHECK_NEAR(shade_deep(60.0f), 0.0f, 1e-6);
    CHECK_NEAR(shade_deep(32.0f), 0.0f, 1e-6);
    CHECK_NEAR(shade_deep(20.0f), 0.5f, 1e-6);
    CHECK_NEAR(shade_deep(8.0f), 1.0f, 1e-6);
    CHECK_NEAR(shade_deep(-5.0f), 1.0f, 1e-6);
    CHECK_EQ_INT(shade_deep(15.0f) > shade_deep(25.0f), 1); /* deeper, darker */
}

static void floor_light(void)
{
    Shade s = { .dip = 0.0f }; /* zeroed */
    ShadeMesh m, p;
    ShadeUni top, mid, deep, packed;
    Mat4 id = { { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } } };
    int k;

    shade_light(&s, 0.9f, 0.8f, 0.7f);
    shade_fog(&s, 0.0f, 0.0f, 0.0f, 10.0f, 50.0f, false);
    shade_mesh_plain(&m);
    shade_look(&s, 0.0f, 0.0f);
    shade_uniforms(&s, &m, &id, &top);
    shade_look(&s, 0.0f, 0.5f);
    shade_uniforms(&s, &m, &id, &mid);
    shade_look(&s, 0.0f, 1.0f);
    shade_uniforms(&s, &m, &id, &deep);
    shade_mesh_packed(&p, 0.0f, 0.0f, 0.0f, 1.0f);
    shade_uniforms(&s, &p, &id, &packed);
    for (k = 0; k < 3; k++) {
        CHECK_NEAR(top.cavek[k], LIGHT_CAVE, 1e-9);           /* the surface is as it was */
        CHECK_NEAR(mid.cavek[k], LIGHT_CAVE * 0.75f, 1e-9);
        CHECK_NEAR(deep.cavek[k], LIGHT_CAVE * 0.5f, 1e-9);   /* deep down the floor halves */
        CHECK_NEAR(deep.warmk[k], top.warmk[k], 1e-9);        /* a torch still lights it */
        CHECK_NEAR(deep.lightk[k], top.lightk[k], 1e-9);
        CHECK_NEAR(packed.cavek[k], deep.cavek[k] * p.rgb, 1e-9); /* a packed mesh's scale rides along */
    }
}

void test_deepcave(void)
{
    depth();
    floor_light();
}
