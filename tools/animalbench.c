/* Timing of the animals' work each frame (row 6-01 performance pass): the
 * thinking and moving of every animal in the loaded land, and the building
 * of the drawn ones' vertices. Host tool, not part of the game:
 *
 *   gcc -O2 -Iinclude tools/animalbench.c <the CORE_SOURCES of the Makefile> -o animalbench
 *   animalbench [seed] [frames] [extra]
 *
 * Loads the land out to the farthest view distance round (0, 0), lets it
 * make its animals, adds `extra` more round the player (to fill the drawn
 * list), then runs `frames` frames at 30 a second and reports the mean and
 * worst milliseconds a frame for creatures_think() + creatures_step() and
 * for creatures_build(), with how many animals live and how many vertices
 * were built. A PC is many times faster than a 3DS: compare runs of this
 * tool with each other, not with the 3DS's frame budget. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "camera.h"
#include "creature.h"
#include "creature_mesh.h"
#include "stream.h"
#include "world.h"

static double now_ms(void)
{
    struct timespec ts;

    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static World s_w;
static Creatures s_cs;
static MeshVertex s_out[CREATURES_VERTS_MAX];

/* The height of the first air above the ground at column (x, z). */
static float ground(int x, int z)
{
    int y;

    for (y = WORLD_HEIGHT - 2; y > 0; y--)
        if (world_get(&s_w, x, y, z) != 0)
            return (float)(y + 1);
    return 64.0f;
}

int main(int argc, char **argv)
{
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 12345u;
    int frames = argc > 2 ? atoi(argv[2]) : 900, extra = argc > 3 ? atoi(argv[3]) : 0;
    int r = STREAM_VIEW_MAX + 1, cx, cz, k, f, verts = 0, added = 0;
    double think_sum = 0, think_max = 0, build_sum = 0, build_max = 0, t;
    const float dt = 1.0f / 30.0f;
    Camera cam;

    world_init(&s_w, seed);
    for (cz = -r; cz <= r; cz++)
        for (cx = -r; cx <= r; cx++)
            world_load(&s_w, cx, cz);
    creatures_init(&s_cs);
    creatures_watch(&s_cs, &s_w);
    for (k = 0; k < CREATURE_MAX && added < extra; k++) {
        Creature *c = &s_cs.c[k];

        if (c->live)
            continue;
        c->live = true;
        c->kind = added % CREATURE_ANIMALS;
        c->x = (float)(added % 7) * 2.0f - 6.0f + 4.0f;
        c->z = (float)(added / 7) * 2.0f - 6.0f;
        c->y = ground((int)c->x, (int)c->z);
        c->rng = 777u + (uint32_t)added;
        added++;
    }
    cam.x = 0.5f;
    cam.z = 0.5f;
    cam.y = ground(0, 0) + 1.6f;
    cam.yaw = 1.5707963f; /* towards +x, where the extra ones stand */
    cam.pitch = -0.2f;
    for (f = 0; f < 30; f++) { /* settle: falls and landings */
        creatures_think(&s_cs, &s_w, dt);
        creatures_step(&s_cs, &s_w, dt);
    }
    for (f = 0; f < frames; f++) {
        t = now_ms();
        creatures_watch(&s_cs, &s_w);
        creatures_think(&s_cs, &s_w, dt);
        creatures_step(&s_cs, &s_w, dt);
        t = now_ms() - t;
        think_sum += t;
        think_max = t > think_max ? t : think_max;
        t = now_ms();
        verts = creatures_build(&s_cs, &cam, s_out);
        t = now_ms() - t;
        build_sum += t;
        build_max = t > build_max ? t : build_max;
    }
    { /* so two builds of the game can be shown to draw the very same */
        const unsigned char *p = (const unsigned char *)s_out;
        uint32_t h = 2166136261u;
        long i;

        for (i = 0; i < (long)verts * (long)sizeof(MeshVertex); i++)
            h = (h ^ p[i]) * 16777619u;
        printf("vertex checksum %08x\n", (unsigned)h);
    }
    printf("seed %u: %d animals live (%d added), %d vertices drawn (%d bytes)\n", seed,
           creatures_live(&s_cs), added, verts, verts * (int)sizeof(MeshVertex));
    printf("think+step  mean %.4f ms  worst %.4f ms\n", think_sum / frames, think_max);
    printf("build       mean %.4f ms  worst %.4f ms\n", build_sum / frames, build_max);
    return 0;
}
