#ifndef SKY_H
#define SKY_H

#include <stdbool.h>
#include <stdint.h>

#include "mesh.h"

/* Day and night (roadmap row 3-02, kickoff W-7: a full cycle). Plain C, no
 * 3DS calls, so the PC tests run it; skydraw.c puts it on the screen.
 *
 * The time of day is a number from 0 up to (not including) 1 that wraps
 * round: 0 is sunrise, the sun on the east horizon; 0.25 noon, the sun
 * straight overhead; 0.5 sunset, the sun on the west horizon; 0.75
 * midnight, the moon overhead. The sun and moon go round east, up, west and
 * under, always opposite each other. A whole day and night takes
 * SKY_DAY_SECONDS of play.
 *
 * The world is lit by how high the sun is: fully once it is a little above
 * the horizon, dimmed to SKY_NIGHT_LIGHT once it is a little below, with a
 * smooth fade between. The sky is the same blue as before row 3-02 for most
 * of the day, glows orange round sunrise and sunset, and goes a deep blue at
 * night.
 *
 * The moon (overnight 11-30: lighting) goes through SKY_MOON_DAYS phases,
 * one a night, full on the first night: the saved time of day counts the
 * days of that cycle too, from 0 up to (not including) SKY_MOON_DAYS, its
 * whole part the day and its fraction the time of day as above. A save
 * from before (0 .. 1) is day 0. The night is lit by the moon: a cool
 * blue-silver, brightest at full moon (SKY_NIGHT_LIGHT), darkest at new
 * moon (SKY_NEW_MOON_LIGHT, still enough to see by), and the night sky
 * goes from SKY_NIGHT_RGB at full moon to SKY_NEW_MOON_RGB at new. */

/* A test ROM can be built with a shorter day or another start time
 * (-DSKY_DAY_SECONDS=60.0f, -DSKY_NEW_WORLD=0.75f). */
#ifndef SKY_DAY_SECONDS
#define SKY_DAY_SECONDS 1200.0f /* 20 minutes */
#endif
/* A new world (and one saved before row 3-02) starts in the morning: the
 * sun a quarter of the way up, already full daylight. */
#ifndef SKY_NEW_WORLD
#define SKY_NEW_WORLD 0.06f
#endif

#define SKY_NIGHT_LIGHT 0.45f /* how bright the world is at night, full moon */
#define SKY_NEW_MOON_LIGHT 0.22f /* and at new moon (overnight 11-30: lighting) */
#define SKY_DAY_RGB 0x6EAAF0u /* the sky blue of rows 1-01 to 3-01 */
#define SKY_NIGHT_RGB 0x16203Eu /* full moon */
#define SKY_NEW_MOON_RGB 0x080A18u
#define SKY_MOON_DAYS 8 /* phases: 0 full, 2 last quarter, 4 new, 6 first quarter */
/* The moon's light, times the night's brightness: cool blue-silver. */
#define SKY_MOON_R 0.80f
#define SKY_MOON_G 0.94f
#define SKY_MOON_B 1.22f
#define SKY_GLOW_RGB 0xF08C50u /* sunrise and sunset */

/* The sun and moon: squares facing the eye, SKY_DIST away (inside the far
 * plane, 160), drawn behind everything. */
#define SKY_DIST 100.0f
#define SKY_SUN_HALF 8.0f  /* half the sun's width: about 9 degrees across */
#define SKY_MOON_HALF 7.0f
#define SKY_QUADS_MAX (2 * MESH_FACE_VERTS)

typedef struct {
    float sun[3];      /* unit vector towards the sun; the moon is -sun */
    uint32_t clear;    /* the sky's colour, 0xRRGGBBAA */
    float light;       /* the world's brightness, SKY_NEW_MOON_LIGHT .. 1 */
    float light_rgb[3]; /* the same per channel: white by day, the moon's tint at night */
    int moon_phase;    /* tonight's moon, 0 (full) .. SKY_MOON_DAYS - 1 */
    float sun_rgb[3];  /* the sun's colour: white, orange near the horizon */
    float moon_rgb[3]; /* the moon's colour: white (rain fades it, weather.h) */
    bool sun_shown;    /* any part of the sun is above the horizon */
    bool moon_shown;
} SkyLook;

/* The world's fog (row 3-04) starts this far out of its end (sky_fog()). */
#define SKY_FOG_START 0.6f

/* The time after `seconds` more of play, kept in 0 .. SKY_MOON_DAYS. */
float sky_advance(float t, float seconds);

/* How the sky and world look at time t (0 .. SKY_MOON_DAYS). */
void sky_look(float t, SkyLook *out);

/* The moon's phase on the night that time t belongs to (0 full .. 4 new ..
 * SKY_MOON_DAYS - 1). A night runs from noon to noon, so the moon that set
 * at dawn is still that night's. */
int sky_moon_phase(float t);

/* How full moon phase p is: 1 full, 0.5 half, 0 new. */
float sky_moon_full(int phase);

/* The night's light under moon phase p (SKY_NEW_MOON_LIGHT .. SKY_NIGHT_LIGHT). */
float sky_night_light(int phase);

/* The sun and moon squares that are shown, round the eye at the origin
 * (draw them with the view's turn but not its position, so they never come
 * nearer): each six vertices, counter-clockwise seen from the eye, the sun
 * with its 32 x 32 picture in its colour, the moon with tonight's phase's
 * picture in its own (white) (blocktex_sky_uv(); overnight 11-30). Returns
 * how many vertices were written: 0, 6 or 12 (SKY_QUADS_MAX). */
int sky_quads(const SkyLook *look, MeshVertex out[SKY_QUADS_MAX]);

/* The world's fog at view distance `view` (row 3-04; stream.h): *end is
 * the nearest the edge of the drawn world can be, across the ground, so the
 * edge is always all fog and never seen; *start is SKY_FOG_START of it. */
void sky_fog(int view, float *start, float *end);

#endif
