#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "blocktex.h"
#include "light.h"
#include "light_sky.h"
#include "sky.h"
#include "test.h"

/* The moon (sky.h, blocktex.h; overnight 11-30: lighting): its phase from
 * the day, how bright each phase's night is and in what colour, and the
 * 32 x 32 pictures of the sun and of every phase; and how a vertex carries
 * torch and sky light to the shader that mixes them with the night's. */

static int red(uint32_t c) { return (int)(c >> 24); }
static int blue(uint32_t c) { return (int)((c >> 8) & 0xFF); }

/* A phase a night, full on the first: a night runs noon to noon. */
static void test_phase(void)
{
    int d, bad = 0;

    for (d = 0; d < SKY_MOON_DAYS; d++) {
        bad += sky_moon_phase((float)d + 0.3f) != d;  /* the afternoon before */
        bad += sky_moon_phase((float)d + 0.75f) != d; /* midnight */
        bad += sky_moon_phase((float)d + 0.6f) != d;  /* the evening */
        if (d + 1 < SKY_MOON_DAYS)
            bad += sky_moon_phase((float)d + 1.1f) != d; /* the small hours after */
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(sky_moon_phase(0.1f), SKY_MOON_DAYS - 1); /* a new world's morning */
    CHECK_EQ_INT(sky_moon_phase(SKY_NEW_WORLD + 0.5f), 0); /* its first night: full */
    CHECK_EQ_INT(sky_moon_phase(NAN), sky_moon_phase(0.0f));
    CHECK_EQ_INT(sky_moon_phase(9.0f), sky_moon_phase(0.0f));
    CHECK_EQ_INT(sky_moon_phase(-1.0f), sky_moon_phase(0.0f));
    CHECK_NEAR(sky_moon_full(0), 1.0, 1e-6);
    CHECK_NEAR(sky_moon_full(2), 0.5, 1e-6);
    CHECK_NEAR(sky_moon_full(4), 0.0, 1e-6);
    CHECK_NEAR(sky_moon_full(6), 0.5, 1e-6);
}

/* Each phase's night: full brightest, new darkest but still enough to see
 * by, waxing and waning alike; the light a cool blue-silver, white by day;
 * the night sky darker the less moon there is. */
static void test_night(void)
{
    SkyLook s, prev = { 0 };
    int p, bad = 0;

    CHECK_NEAR(sky_night_light(0), SKY_NIGHT_LIGHT, 1e-6);
    CHECK_NEAR(sky_night_light(4), SKY_NEW_MOON_LIGHT, 1e-6);
    CHECK_NEAR(sky_night_light(2), (SKY_NIGHT_LIGHT + SKY_NEW_MOON_LIGHT) / 2, 1e-6);
    CHECK_EQ_INT(SKY_NIGHT_LIGHT >= 0.4f && SKY_NEW_MOON_LIGHT >= 0.2f, 1);
    CHECK_EQ_INT(SKY_NEW_MOON_LIGHT < SKY_NIGHT_LIGHT * 0.6f, 1);
    for (p = 1; p < SKY_MOON_DAYS; p++) {
        bad += fabsf(sky_night_light(p) - sky_night_light(SKY_MOON_DAYS - p)) > 1e-6f;
        if (p <= SKY_MOON_DAYS / 2)
            bad += !(sky_night_light(p) < sky_night_light(p - 1));
    }
    CHECK_EQ_INT(bad, 0);

    for (p = 0; p < SKY_MOON_DAYS; p++) {
        sky_look((float)p + 0.75f, &s); /* midnight of day p */
        bad += s.moon_phase != p;
        bad += fabsf(s.light - sky_night_light(p)) > 1e-5f;
        bad += fabsf(s.light_rgb[0] - s.light * SKY_MOON_R) > 1e-5f;
        bad += fabsf(s.light_rgb[1] - s.light * SKY_MOON_G) > 1e-5f;
        bad += fabsf(s.light_rgb[2] - s.light * SKY_MOON_B) > 1e-5f;
        bad += !(s.light_rgb[2] > s.light_rgb[1] && s.light_rgb[1] > s.light_rgb[0]);
        bad += !s.moon_shown || s.sun_shown;
        if (p > 0 && p <= SKY_MOON_DAYS / 2)
            bad += !(blue(s.clear) < blue(prev.clear) && s.light < prev.light);
        prev = s;
        sky_look((float)p + 0.25f, &s); /* noon: plain daylight */
        bad += s.light != 1.0f || s.light_rgb[0] != 1.0f || s.light_rgb[1] != 1.0f ||
               s.light_rgb[2] != 1.0f;
    }
    CHECK_EQ_INT(bad, 0);
    sky_look(0.75f, &s);
    CHECK_EQ_INT((int)s.clear, (int)((SKY_NIGHT_RGB << 8) | 0xFF));
    sky_look(4.75f, &s);
    CHECK_EQ_INT((int)s.clear, (int)((SKY_NEW_MOON_RGB << 8) | 0xFF));
    CHECK_EQ_INT(blue(s.clear) > red(s.clear), 1);
}

/* Is moon texel m lit (the pale side), not the faint dark side? */
static int lit(uint32_t m)
{
    return (m & 0xFF) == 0xFF && red(m) > 120;
}

/* The pictures: 32 x 32, cut out round the disc, every phase different,
 * the full moon lit all over, the new moon not at all, the lit part
 * growing towards full from both sides and the waxing half the waning
 * half mirrored. */
static void test_pictures(void)
{
    static uint32_t pic[SKY_MOON_DAYS][BLOCKTEX_SKY_PIC][BLOCKTEX_SKY_PIC];
    static uint32_t atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
    int n[SKY_MOON_DAYS], p, q, x, y, disc = 0, bad = 0, mirror = 0, sun = 0;
    float uv[4];

    CHECK_EQ_INT(BLOCKTEX_SKY_PIC, 32);
    for (p = 0; p < SKY_MOON_DAYS; p++) {
        n[p] = 0;
        for (y = 0; y < BLOCKTEX_SKY_PIC; y++)
            for (x = 0; x < BLOCKTEX_SKY_PIC; x++) {
                pic[p][y][x] = blocktex_moon32_texel(p, x, y);
                n[p] += lit(pic[p][y][x]);
                if (p == 0)
                    disc += (pic[p][y][x] & 0xFF) == 0xFF;
                else /* the same disc every phase, the rest clear */
                    bad += (pic[p][y][x] & 0xFF) != (pic[0][y][x] & 0xFF);
                bad += (pic[p][y][x] & 0xFF) != 0xFF && pic[p][y][x] != 0;
            }
    }
    for (p = 1; p < SKY_MOON_DAYS; p++)
        for (y = 0; y < BLOCKTEX_SKY_PIC; y++)
            for (x = 0; x < BLOCKTEX_SKY_PIC; x++)
                mirror += lit(pic[p][y][x]) != lit(pic[SKY_MOON_DAYS - p][y][BLOCKTEX_SKY_PIC - 1 - x]);
    for (p = 0; p < SKY_MOON_DAYS; p++)
        for (q = p + 1; q < SKY_MOON_DAYS; q++)
            bad += memcmp(pic[p], pic[q], sizeof pic[p]) == 0;
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(mirror, 0);
    CHECK_EQ_INT(disc > 450 && disc < 600, 1);
    CHECK_EQ_INT(n[0], disc);
    CHECK_EQ_INT(n[4], 0);
    CHECK_EQ_INT(n[1] < n[0] && n[2] < n[1] && n[3] < n[2] && n[3] > 0, 1);
    CHECK_EQ_INT(n[2] > disc / 3 && n[2] < disc * 2 / 3, 1); /* a half moon */
    CHECK_EQ_INT(red(pic[4][16][16]) > 20 && red(pic[4][16][16]) < 80, 1); /* new: dim, not gone */
    /* Waning (1 to 3) is lit on the left, waxing (5 to 7) on the right. */
    CHECK_EQ_INT(lit(pic[2][16][6]) && !lit(pic[2][16][25]), 1);
    CHECK_EQ_INT(!lit(pic[6][16][6]) && lit(pic[6][16][25]), 1);

    for (y = 0; y < BLOCKTEX_SKY_PIC; y++)
        for (x = 0; x < BLOCKTEX_SKY_PIC; x++)
            sun += (blocktex_sun32_texel(x, y) & 0xFF) == 0xFF;
    CHECK_EQ_INT(sun > 400 && sun < 900, 1);
    CHECK_EQ_INT(blocktex_sun32_texel(0, 0), 0);
    CHECK_EQ_INT(red(blocktex_sun32_texel(16, 16)) == 255 && blue(blocktex_sun32_texel(16, 16)) > 200, 1);

    /* In the atlas: each picture a 2 x 2 block of its own past the tiles,
     * drawn there texel for texel. */
    blocktex_build(atlas);
    for (p = 0; p < BLOCKTEX_SKY_PICS; p++) {
        int t = blocktex_sky_tile(p), ox = (t % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
        int oy = (t / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

        bad += t < TILE_COUNT || t % BLOCKTEX_PER_ROW > BLOCKTEX_PER_ROW - 2 ||
               t / BLOCKTEX_PER_ROW > BLOCKTEX_PER_ROW - 2;
        for (q = 0; q < p; q++) {
            int u = blocktex_sky_tile(q);

            bad += abs(u % BLOCKTEX_PER_ROW - t % BLOCKTEX_PER_ROW) < 2 &&
                   abs(u / BLOCKTEX_PER_ROW - t / BLOCKTEX_PER_ROW) < 2;
        }
        for (y = 0; y < BLOCKTEX_SKY_PIC; y++)
            for (x = 0; x < BLOCKTEX_SKY_PIC; x++)
                bad += atlas[(oy + y) * BLOCKTEX_SIZE + ox + x] !=
                       (p == BLOCKTEX_SKY_SUN ? blocktex_sun32_texel(x, y)
                                              : blocktex_moon32_texel(p - BLOCKTEX_SKY_MOON, x, y));
        blocktex_sky_uv(p, uv);
        bad += fabsf((uv[2] - uv[0]) - 31.5f / BLOCKTEX_SIZE) > 1e-6f; /* less a quarter texel each side */
    }
    CHECK_EQ_INT(bad, 0);
}

/* Torch and sky light packed in one vertex t, and mixed by light_shade(). */
static void test_packing(void)
{
    static const float k_torch[] = { 0.0f, 0.019f, 0.354f, 0.6036f, 1.0f };
    int i, l, bad = 0;

    for (i = 0; i < 5; i++) {
        CHECK_NEAR(light_vertex_t(k_torch[i], 1.0f), k_torch[i], 0.0); /* the old t */
        for (l = 0; l <= LIGHT_SKY; l++) {
            float sky = light_sky_brightness(l), t = light_vertex_t(k_torch[i], sky);

            bad += fabsf(light_t_torch(t) - k_torch[i]) > 1e-4f;
            bad += fabsf(light_t_sky(t) - sky) > 0.5f / LIGHT_SKY_STEPS + 1e-6f;
        }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_NEAR(light_sky_brightness(0), 0.0, 0.0);
    CHECK_NEAR(light_sky_brightness(LIGHT_SKY), 1.0, 0.0);
    CHECK_NEAR(light_sky_brightness(13), pow(13.0 / 15.0, 1.5), 1e-6);
    CHECK_NEAR(light_sky_brightness(7), pow(7.0 / 15.0, 1.5), 1e-6);
    /* Torch and sky: the brighter wins; a cave with neither keeps a glimmer. */
    CHECK_NEAR(light_shade(light_vertex_t(0.0f, 0.0f), 1.0f), LIGHT_CAVE, 1e-6);
    CHECK_NEAR(light_shade(light_vertex_t(0.6f, 0.0f), 1.0f), 0.6, 1e-4);
    CHECK_NEAR(light_shade(light_vertex_t(0.0f, 1.0f), 0.45f), 0.45, 1e-6);
    CHECK_NEAR(light_shade(light_vertex_t(0.3f, 1.0f), 0.45f), 0.45, 1e-6);
    CHECK_NEAR(light_shade(light_vertex_t(0.6f, 1.0f), 0.45f), 0.6, 1e-4);
    CHECK_NEAR(light_shade(light_vertex_t(0.2f, 0.5f), 1.0f), 0.5, 1e-6);
    CHECK_NEAR(light_shade(light_vertex_t(0.0f, 0.5f), 0.45f), 0.225, 1e-6);
}

void test_moon(void)
{
    test_phase();
    test_night();
    test_pictures();
    test_packing();
}
