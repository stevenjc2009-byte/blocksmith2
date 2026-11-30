#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "sfx.h"
#include "test.h"

/* Row 6-04a: the sound effects made in code. Every clip is short, loud
 * enough, never clipped, starts and ends at silence (no click), is the
 * same every time, and sounds like what it is: a stone break brighter
 * than an earth one, the hurt sound falling in pitch, eating three
 * crunches. */

static int16_t s_a[SFX_RATE], s_b[SFX_RATE];

static int peak(const int16_t *p, int n)
{
    int i, m = 0;

    for (i = 0; i < n; i++)
        if (abs(p[i]) > m)
            m = abs(p[i]);
    return m;
}

/* Sign changes in p[from .. to): how bright, or how high. */
static int crossings(const int16_t *p, int from, int to)
{
    int i, k = 0;

    for (i = from + 1; i < to; i++)
        k += (p[i - 1] < 0) != (p[i] < 0);
    return k;
}

/* Loudness of p[from .. to): the mean size of a sample. */
static int level(const int16_t *p, int from, int to)
{
    long sum = 0;
    int i;

    for (i = from; i < to; i++)
        sum += abs(p[i]);
    return (int)(sum / (to - from));
}

static void sfx_clips(void)
{
    int id, bad = 0;

    for (id = 0; id < SFX_COUNT; id++) {
        int n = sfx_length(id), pk;

        bad += !(n > SFX_RATE / 50 && n < SFX_RATE); /* 20 ms .. 1 s */
        memset(s_a, 0, sizeof s_a);
        sfx_render(id, s_a);
        pk = peak(s_a, n);
        bad += !(pk > 8000 && pk < 32767);           /* heard, not clipped */
        bad += !(abs(s_a[0]) <= 1 && abs(s_a[n - 1]) < 60); /* from and to silence: no click */
        bad += s_a[n] != 0;                          /* not past its end */
        sfx_render(id, s_b);
        bad += memcmp(s_a, s_b, (size_t)n * sizeof s_a[0]) != 0; /* the same every time */
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(sfx_length(-1) + sfx_length(SFX_COUNT), 0);
}

static void sfx_sounds_like(void)
{
    int n, a, b;

    /* Stone breaks brighter than earth. */
    sfx_render(SFX_BREAK_STONE, s_a);
    sfx_render(SFX_BREAK_SOFT, s_b);
    n = sfx_length(SFX_BREAK_STONE) < sfx_length(SFX_BREAK_SOFT) ? sfx_length(SFX_BREAK_STONE)
                                                                 : sfx_length(SFX_BREAK_SOFT);
    a = crossings(s_a, 0, n);
    b = crossings(s_b, 0, n);
    CHECK_EQ_INT(a > 2 * b, 1);
    /* Hurt falls in pitch: more sign changes early than late. */
    sfx_render(SFX_HURT, s_a);
    n = sfx_length(SFX_HURT);
    CHECK_EQ_INT(crossings(s_a, n / 10, n * 3 / 10) > crossings(s_a, n * 6 / 10, n * 8 / 10) * 13 / 10, 1);
    /* A pop rises. */
    sfx_render(SFX_POP, s_a);
    n = sfx_length(SFX_POP);
    CHECK_EQ_INT(crossings(s_a, n / 10, n * 4 / 10) * 13 / 10 < crossings(s_a, n * 5 / 10, n * 8 / 10), 1);
    /* Eating: three crunches, each loud at its start and quiet at its end. */
    sfx_render(SFX_EAT, s_a);
    n = sfx_length(SFX_EAT);
    for (a = 0; a < 3; a++) {
        int from = a * n / 3;

        CHECK_EQ_INT(level(s_a, from + n / 60, from + n / 15) > 4 * level(s_a, from + n / 3 - n / 30, from + n / 3 - 4), 1);
    }
    /* Footsteps are quieter than breaking. */
    sfx_render(SFX_STEP_STONE, s_a);
    sfx_render(SFX_BREAK_STONE, s_b);
    CHECK_EQ_INT(peak(s_a, sfx_length(SFX_STEP_STONE)) * 2 < peak(s_b, sfx_length(SFX_BREAK_STONE)), 1);
}

static void sfx_materials(void)
{
    CHECK_EQ_INT(sfx_material(BLOCK_STONE), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_COBBLESTONE), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_FURNACE_NORTH), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_TERRACOTTA_RED), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_PLANKS), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_DARK_OAK_LOG), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_CHEST_WEST), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_DOOR), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_GRASS), SFX_SOFT);
    CHECK_EQ_INT(sfx_material(BLOCK_SAND), SFX_SOFT);
    CHECK_EQ_INT(sfx_material(BLOCK_OAK_LEAVES), SFX_SOFT);
    CHECK_EQ_INT(sfx_material(BLOCK_FARMLAND), SFX_SOFT);
}

void test_sfx(void)
{
    sfx_clips();
    sfx_sounds_like();
    sfx_materials();
}
