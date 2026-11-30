#include "block.h"
#include "creature.h"
#include "sfx.h"
#include "sfxcue.h"
#include "test.h"

/* Row 6-04c: a footstep every SFXCUE_STRIDE blocks walked on the ground,
 * by what is underfoot; none in the air, in water, standing still or on a
 * respawn's jump; a splash going into water, not starting in it; a growl
 * now and then from a monster near, none from one far off or an animal. */

#define FRAME (1.0f / 30.0f)

static Creatures s_cs;
static int s_steps[SFX_COUNT], s_plays;

/* Walk from x0 to x1 along z = 0 in frames of 0.1 blocks, counting what plays. */
static void walk(SfxCue *c, float x0, float x1, bool ground, bool wet, int below)
{
    SfxPlay out[2];
    float x;
    int i, n;

    for (x = x0; x <= x1 + 0.001f; x += 0.1f) {
        n = sfxcue_walk(c, x, 0.0f, ground, wet, below, out);
        for (i = 0; i < n; i++) {
            s_steps[out[i].id]++;
            s_plays++;
        }
    }
}

static void clear(void)
{
    int i;

    for (i = 0; i < SFX_COUNT; i++)
        s_steps[i] = 0;
    s_plays = 0;
}

static void cue_steps(void)
{
    SfxCue c;
    SfxPlay out[2];

    sfxcue_init(&c, 1);
    clear();
    walk(&c, 0.0f, 17.5f, true, false, BLOCK_STONE); /* 17.5 blocks: 10 strides, 0.5 over */
    CHECK_EQ_INT(s_steps[SFX_STEP_STONE], 10);
    CHECK_EQ_INT(s_plays, 10);
    clear();
    walk(&c, 17.5f, 21.0f, true, false, BLOCK_PLANKS); /* 4.0 */
    CHECK_EQ_INT(s_steps[SFX_STEP_WOOD], 2);
    clear();
    walk(&c, 21.0f, 24.5f, true, false, BLOCK_GRASS); /* 4.1 */
    CHECK_EQ_INT(s_steps[SFX_STEP_SOFT], 2);
    clear();
    walk(&c, 24.5f, 40.0f, false, false, BLOCK_STONE); /* in the air */
    CHECK_EQ_INT(s_plays, 0);
    clear();
    walk(&c, 40.0f, 40.0f, true, false, BLOCK_STONE); /* standing still */
    CHECK_EQ_INT(s_plays, 0);
    clear(); /* respawned 50 blocks off: no step */
    CHECK_EQ_INT(sfxcue_walk(&c, 90.0f, 0.0f, true, false, BLOCK_STONE, out), 0);
    walk(&c, 90.0f, 91.0f, true, false, BLOCK_STONE); /* a block on: not a stride yet */
    CHECK_EQ_INT(s_plays, 0);
}

static void cue_splash(void)
{
    SfxCue c;
    SfxPlay out[2];

    sfxcue_init(&c, 2);
    clear();
    walk(&c, 0.0f, 3.0f, false, true, BLOCK_WATER); /* starting in water: no splash */
    CHECK_EQ_INT(s_plays, 0);
    walk(&c, 3.0f, 6.0f, true, false, BLOCK_SAND);
    clear();
    walk(&c, 6.0f, 20.0f, true, true, BLOCK_SAND); /* in: one splash, no steps */
    CHECK_EQ_INT(s_steps[SFX_SPLASH], 1);
    CHECK_EQ_INT(s_plays, 1);
    walk(&c, 20.0f, 21.0f, true, false, BLOCK_SAND);
    clear();
    CHECK_EQ_INT(sfxcue_walk(&c, 21.2f, 0.0f, true, true, BLOCK_SAND, out), 1); /* in again */
    CHECK_EQ_INT(out[0].id, SFX_SPLASH);
    CHECK_EQ_INT(sfxcue_walk(&c, 70.0f, 0.0f, true, false, BLOCK_SAND, out) +
                     sfxcue_walk(&c, 70.0f, 0.0f, true, true, BLOCK_SAND, out), 1);
}

/* One creature of kind at distance d from the player at the origin. */
static void one(int kind, float d)
{
    creatures_init(&s_cs);
    s_cs.c[7].live = true;
    s_cs.c[7].kind = kind;
    s_cs.c[7].x = d;
    s_cs.c[7].y = 0.0f;
    s_cs.c[7].z = 0.0f;
}

/* Growls in `seconds`; *gap the shortest time between two, *vol the last's volume. */
static int growls(float seconds, float *gap, float *vol)
{
    SfxCue c;
    SfxPlay out;
    float t, last = -100.0f;
    int n = 0;

    sfxcue_init(&c, 99);
    *gap = 1000.0f;
    *vol = 0.0f;
    for (t = 0.0f; t < seconds; t += FRAME)
        if (sfxcue_growl(&c, &s_cs, 0.0f, 0.0f, 0.0f, FRAME, &out)) {
            CHECK_EQ_INT(out.id, SFX_GROWL);
            if (t - last < *gap)
                *gap = t - last;
            last = t;
            *vol = out.volume;
            n++;
        }
    return n;
}

static void cue_growl(void)
{
    float gap, near, far;
    int n;

    one(CREATURE_GHOUL, 4.0f);
    n = growls(120.0f, &gap, &near);
    CHECK_EQ_INT(n >= 120 / 12 && n <= 120 / 5 + 1, 1);
    CHECK_EQ_INT(gap >= SFXCUE_GROWL_MIN - 0.1f, 1);
    one(CREATURE_CRAWLER, 12.0f);
    CHECK_EQ_INT(growls(60.0f, &gap, &far) > 0, 1);
    CHECK_EQ_INT(near > far + 0.3f, 1); /* nearer, louder */
    one(CREATURE_GHOUL, 30.0f); /* too far */
    CHECK_EQ_INT(growls(60.0f, &gap, &far), 0);
    one(CREATURE_PIG, 3.0f); /* an animal */
    CHECK_EQ_INT(growls(60.0f, &gap, &far), 0);
    one(CREATURE_GHOUL, 3.0f);
    s_cs.c[7].live = false; /* gone */
    CHECK_EQ_INT(growls(60.0f, &gap, &far), 0);
}

void test_sfxcue(void)
{
    cue_steps();
    cue_splash();
    cue_growl();
}
