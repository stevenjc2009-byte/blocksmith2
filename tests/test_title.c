#include "font.h"
#include "terrain.h"
#include "test.h"
#include "title_view.h"

/* Row 7-01: the title screen's camera and name (title_view.h). */

#define TOL 1e-4
#define TWO_PI 6.28318531f

static void view_stands_over_the_spawn(void)
{
    Camera c;

    title_view(12, -40, 70, 0.0f, &c);
    CHECK_NEAR(c.x, 12.5f, TOL); /* the column's middle */
    CHECK_NEAR(c.z, -39.5f, TOL);
    CHECK_NEAR(c.y, 71.0f + TITLE_EYE, TOL); /* over the block's top */
    CHECK_NEAR(c.yaw, 0.0f, TOL);            /* north at first */
    CHECK_EQ_INT(c.pitch < 0.0f, 1);                   /* looking down a little */
    CHECK_EQ_INT(c.pitch > -0.5f, 1);
}

static void view_turns_slowly_right(void)
{
    Camera a, b;

    title_view(0, 0, 64, 10.0f, &a);
    CHECK_NEAR(a.yaw, 10.0f * TITLE_TURN, TOL); /* right is more yaw (camera.h) */
    title_view(0, 0, 64, 11.0f, &b);
    CHECK_EQ_INT(b.yaw > a.yaw, 1);
    CHECK_EQ_INT(b.yaw - a.yaw < 0.2f, 1); /* under 12 degrees a second: slow */
    CHECK_NEAR(a.x, b.x, TOL);   /* it turns where it stands */
    CHECK_NEAR(a.y, b.y, TOL);
}

static void view_wraps_round(void)
{
    float once = TWO_PI / TITLE_TURN; /* seconds to go once round */
    Camera c;

    title_view(0, 0, 64, once + 1.0f, &c);
    CHECK_NEAR(c.yaw, TITLE_TURN, 1e-3);
    title_view(0, 0, 64, 3600.0f, &c); /* an hour on the menu */
    CHECK_EQ_INT(c.yaw >= 0.0f, 1);
    CHECK_EQ_INT(c.yaw < TWO_PI, 1);
}

static void name_stands_in_the_middle(void)
{
    int w = font_text_width(TITLE_NAME, TITLE_NAME_SCALE);
    int x = title_name_x(400);

    CHECK_EQ_INT(x, (400 - w) / 2);
    CHECK_EQ_INT(x >= 8, 1);           /* it fits the 400-wide top screen, with room */
    CHECK_EQ_INT(x + w <= 400 - 8, 1);
    /* in the top half */
    CHECK_EQ_INT(TITLE_NAME_Y + FONT_H * TITLE_NAME_SCALE + TITLE_SHADOW < 120, 1);
}

static void seed_has_a_spawn(void)
{
    int x = 0, z = 0;

    CHECK_EQ_INT(terrain_find_spawn(TITLE_SEED, &x, &z), 1); /* dry land to stand over */
    CHECK_EQ_INT(terrain_height(TITLE_SEED, x, z) + 1 + (int)TITLE_EYE < WORLD_HEIGHT - 1, 1);
}

void test_title(void)
{
    view_stands_over_the_spawn();
    view_turns_slowly_right();
    view_wraps_round();
    name_stands_in_the_middle();
    seed_has_a_spawn();
}
