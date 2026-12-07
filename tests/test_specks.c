#include <math.h>
#include <stdbool.h>

#include "light.h"
#include "specks.h"
#include "test.h"

/* LIGHT-17 (specks.h). */

#define DT 0.05f

static Specks s_s;

static void run(Specks *s, bool here, bool under, float x, float secs, float t)
{
    float done;

    for (done = 0.0f; done < secs - 1e-4f; done += DT)
        specks_step(s, here, under, x, 20.0f, 0.0f, t, DT);
}

static void where(void)
{
    CHECK_EQ_INT(specks_here(true, 1.0f), 1);         /* the underworld, always */
    CHECK_EQ_INT(specks_here(false, 0.0f), 1);        /* a dark cave */
    CHECK_EQ_INT(specks_here(false, SPECKS_DARK - 0.01f), 1);
    CHECK_EQ_INT(specks_here(false, SPECKS_DARK + 0.01f), 0); /* daylight */
    CHECK_EQ_INT(specks_here(false, 1.0f), 0);
}

static void fill(void)
{
    float t = light_vertex_t(0.0f, 0.0f);
    int i, n, bad = 0;

    specks_init(&s_s);
    CHECK_EQ_INT(specks_live(&s_s), 0);
    run(&s_s, true, false, 0.0f, 1.0f, t);
    n = specks_live(&s_s);
    CHECK_EQ_INT(n >= 8 && n <= 11, 1); /* one in SPECKS_EVERY, not all at once */
    run(&s_s, true, false, 0.0f, 10.0f, t);
    CHECK_EQ_INT(specks_live(&s_s), SPECKS_MAX); /* full, never more */
    for (i = SPECKS_MAX; i < PARTICLES_MAX; i++)
        bad += s_s.ps.p[i].life > 0.0f;
    for (i = 0; i < SPECKS_MAX; i++) {
        const Particle *p = &s_s.ps.p[i];

        bad += !(fabsf(p->x) <= 2.0f * SPECKS_REACH && fabsf(p->y - 20.0f) <= 2.0f * SPECKS_REACH &&
                 fabsf(p->z) <= 2.0f * SPECKS_REACH);
        bad += !(fabsf(p->vx) <= SPECKS_DRIFT && fabsf(p->vy) <= SPECKS_DRIFT && fabsf(p->vz) <= SPECKS_DRIFT);
        bad += !(light_t_torch(p->t) >= SPECKS_GLOW - 0.01f); /* seen in the dark */
        bad += !(light_t_sky(p->t) < 0.01f);                  /* the place's sky light kept */
    }
    CHECK_EQ_INT(bad, 0);
}

static void drift(void)
{
    const Particle *p = &s_s.ps.p[0];
    float x = p->x, y = p->y, z = p->z;

    specks_step(&s_s, true, false, 0.0f, 20.0f, 0.0f, light_vertex_t(0.0f, 0.0f), 0.5f);
    if (p->life > 0.0f) { /* it moves along its drift, which way it points */
        CHECK_NEAR(p->x - x, p->vx * 0.5f, 1e-4f);
        CHECK_NEAR(p->y - y, p->vy * 0.5f, 1e-4f);
        CHECK_NEAR(p->z - z, p->vz * 0.5f, 1e-4f);
    }
}

static void embers(void)
{
    float up = 0.0f, cave = 0.0f;
    int i;

    specks_init(&s_s);
    run(&s_s, true, true, 0.0f, 10.0f, light_vertex_t(0.0f, 0.0f));
    for (i = 0; i < SPECKS_MAX; i++)
        up += s_s.ps.p[i].vy;
    specks_init(&s_s);
    run(&s_s, true, false, 0.0f, 10.0f, light_vertex_t(0.0f, 0.0f));
    for (i = 0; i < SPECKS_MAX; i++)
        cave += s_s.ps.p[i].vy;
    CHECK_EQ_INT(up / SPECKS_MAX > SPECKS_RISE * 0.5f, 1); /* the underworld's rise */
    CHECK_EQ_INT(fabsf(cave / SPECKS_MAX) < SPECKS_RISE * 0.5f, 1); /* dust only drifts */
}

static void bright(void)
{
    int i, bad = 0;

    specks_init(&s_s);
    run(&s_s, true, false, 0.0f, 2.0f, light_vertex_t(0.9f, 0.1f)); /* by a torch */
    for (i = 0; i < SPECKS_MAX; i++)
        if (s_s.ps.p[i].life > 0.0f)
            bad += !(light_t_torch(s_s.ps.p[i].t) > 0.85f);
    CHECK_EQ_INT(bad, 0);
}

static void ends(void)
{
    specks_init(&s_s);
    run(&s_s, true, false, 0.0f, 10.0f, 0.0f);
    run(&s_s, false, false, 0.0f, SPECKS_LIFE_MIN * 0.5f, 0.0f); /* out into the day */
    CHECK_EQ_INT(specks_live(&s_s) > 0 && specks_live(&s_s) < SPECKS_MAX, 1); /* running out */
    run(&s_s, false, false, 0.0f, SPECKS_LIFE_MAX, 0.0f);
    CHECK_EQ_INT(specks_live(&s_s), 0); /* none new out of the dark */
    run(&s_s, true, false, 0.0f, 10.0f, 0.0f);
    specks_step(&s_s, true, false, 100.0f, 20.0f, 0.0f, 0.0f, DT); /* the eye goes far */
    CHECK_EQ_INT(specks_live(&s_s) <= 1, 1); /* the old ones end at once */
}

void test_specks(void)
{
    where();
    fill();
    drift();
    embers();
    bright();
    ends();
}
