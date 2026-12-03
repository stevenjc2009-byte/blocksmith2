#include "gen_core.h"

#include <stddef.h>

/* core- (12-03): the New 3DS's land thread (gen_core.h). */

#ifdef __3DS__
#include <3ds.h>
#include <stdlib.h>

#include "gen_state.h"
#include "n3ds.h"

/* The deepest of making a chunk keeps its columns and grids on the stack,
 * about 12 KB of them. */
#define GEN_CORE_STACK (64 * 1024)
#define GEN_CORE 2          /* the New 3DS core a game may use besides its own */
#define GEN_CORE_WAIT 500000 /* ns between looks at a worker giving up its chunk */

static Thread s_thread;
static GenWork *s_work;
static GenState *s_gen;
static LightEvent s_wake;
static int s_quit;   /* __atomic */
static bool s_tried; /* asked for a thread before: never again */

static void entry(void *arg)
{
    (void)arg;
    gen_state_use(s_gen);
    while (!__atomic_load_n(&s_quit, __ATOMIC_ACQUIRE))
        if (!gen_work_step(s_work))
            LightEvent_Wait(&s_wake); /* a kick before this still wakes it */
}

static void give_room(void)
{
    free(s_gen);
    free(s_work);
    s_gen = NULL;
    s_work = NULL;
}

static void start(void)
{
    s32 prio = 0x30;

    s_work = malloc(sizeof *s_work);
    s_gen = calloc(1, sizeof *s_gen);
    if (s_work == NULL || s_gen == NULL) {
        give_room();
        return;
    }
    gen_work_init(s_work);
    LightEvent_Init(&s_wake, RESET_ONESHOT);
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    s_thread = threadCreate(entry, NULL, GEN_CORE_STACK, prio, GEN_CORE, false);
    if (s_thread == NULL)
        give_room();
}

GenWork *gen_core(void)
{
    if (!s_tried && n3ds_new()) {
        s_tried = true;
        start();
    }
    return s_work;
}

void gen_core_kick(void)
{
    if (s_work != NULL)
        LightEvent_Signal(&s_wake);
}

static void wait(void *ctx)
{
    (void)ctx;
    svcSleepThread(GEN_CORE_WAIT);
}

void gen_core_drain(void)
{
    if (s_work != NULL)
        gen_work_drain(s_work, wait, NULL);
}

void gen_core_exit(void)
{
    if (s_thread == NULL)
        return;
    gen_core_drain();
    __atomic_store_n(&s_quit, 1, __ATOMIC_RELEASE);
    gen_core_kick();
    threadJoin(s_thread, U64_MAX);
    threadFree(s_thread);
    s_thread = NULL;
    give_room();
}

#else /* a PC: no such core */

GenWork *gen_core(void)
{
    return NULL;
}

void gen_core_kick(void)
{
}

void gen_core_drain(void)
{
}

void gen_core_exit(void)
{
}
#endif
