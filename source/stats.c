#include "stats.h"

#include <math.h>
#include <string.h>

#include "terrain.h"

/* The world's stats (stats.h, row 7-06). */

static Stats s_live; /* all 0 until a world's stats.dat is read in */

static const char *const s_names[STATS_COUNT] = {
    "TIME PLAYED", "WALKED",     "RODE",           "BLOCKS BROKEN",   "BLOCKS PLACED",
    "ITEMS CRAFTED", "FOOD EATEN", "ANIMALS KILLED", "MONSTERS KILLED", "DEATHS",
    "DEEPEST DEPTH", "HIGHEST POINT", "JUMPS", "DAMAGE TAKEN", "FISH CAUGHT",
    "CROPS GROWN", "TRADES MADE", "ITEMS COOKED",
};

void stats_init(Stats *st)
{
    memset(st, 0, sizeof *st);
}

void stats_add(Stats *st, int which, uint32_t by)
{
    if (which < 0 || which >= STATS_COUNT)
        return;
    st->n[which] = by > UINT32_MAX - st->n[which] ? UINT32_MAX : st->n[which] + by;
}

/* The whole part of *part counted into stat which, the rest kept. */
static void whole(Stats *st, int which, float *part)
{
    uint32_t n = (uint32_t)*part;

    *part -= (float)n;
    stats_add(st, which, n);
}

void stats_height(Stats *st, float y)
{
    int h = (int)floorf(y);

    if (h > 0 && (uint32_t)h > st->n[STATS_HIGHEST])
        st->n[STATS_HIGHEST] = (uint32_t)h;
    if (h < TERRAIN_SEA && (uint32_t)(TERRAIN_SEA - h) > st->n[STATS_DEEPEST])
        st->n[STATS_DEEPEST] = (uint32_t)(TERRAIN_SEA - h);
}

void stats_time(Stats *st, float dt)
{
    if (dt <= 0.0f)
        return;
    st->secs += dt;
    whole(st, STATS_TIME, &st->secs);
}

void stats_move(Stats *st, float x, float z, bool riding)
{
    float dx = x - st->x, dz = z - st->z, d = sqrtf(dx * dx + dz * dz);

    if (st->placed && d <= STATS_JUMP_MAX) {
        if (riding) {
            st->ride += d;
            whole(st, STATS_RODE, &st->ride);
        } else {
            st->walk += d;
            whole(st, STATS_WALKED, &st->walk);
        }
    }
    st->x = x;
    st->z = z;
    st->placed = true;
}

Stats *stats_live(void)
{
    return &s_live;
}

void stats_altitude(float y)
{
    stats_height(&s_live, y);
}

void stats_bump(int which, uint32_t by)
{
    stats_add(&s_live, which, by);
}

void stats_frame(float dt, float x, float z, bool riding)
{
    stats_time(&s_live, dt);
    stats_move(&s_live, x, z, riding);
}

const char *stats_name(int which)
{
    return which >= 0 && which < STATS_COUNT ? s_names[which] : "";
}

/* n's digits, then tail, into text; returns text's end. No printf (it
 * would pull about 50 KB into the game). */
static char *digits(char *text, uint32_t n, const char *tail)
{
    char rev[10];
    int k = 0;

    do {
        rev[k++] = (char)('0' + n % 10);
        n /= 10;
    } while (n > 0);
    while (k > 0)
        *text++ = rev[--k];
    while (*tail)
        *text++ = *tail++;
    *text = '\0';
    return text;
}

/* n as two digits, then tail. */
static char *two(char *text, uint32_t n, const char *tail)
{
    *text++ = (char)('0' + n / 10);
    return digits(text, n % 10, tail);
}

void stats_time_text(uint32_t secs, char text[STATS_TEXT])
{
    uint32_t h = secs / 3600, m = secs / 60 % 60;

    if (h == 0)
        two(digits(text, m, "M "), secs % 60, "S");
    else if (h < 1000)
        two(digits(text, h, "H "), m, "M");
    else
        digits(text, h, "H");
}

void stats_number_text(uint32_t n, char text[STATS_TEXT])
{
    if (n <= 9999999u)
        digits(text, n, "");
    else if (n <= 999999999u)
        digits(text, n / 1000u, "K");
    else
        digits(text, n / 1000000u, "M");
}

void stats_value_text(const Stats *st, int which, char text[STATS_TEXT])
{
    if (which == STATS_TIME)
        stats_time_text(st->n[STATS_TIME], text);
    else if (which > STATS_TIME && which < STATS_COUNT)
        stats_number_text(st->n[which], text);
    else
        text[0] = '\0';
}
