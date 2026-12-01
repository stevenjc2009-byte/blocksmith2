#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "srv.h"
#include "test.h"

/* mp-: a server whose server.cfg names no seed picks one (fresh, or the one
 * world.dat already has) and writes it into server.cfg, so a restart builds
 * the same land. A seed the file names is never written over. */

#define SEED_DIR "build-host/srvseed"

static Server *g_s;

/* Start (and stop) a server on SEED_DIR as server_main.c does. */
static bool seed_start(uint32_t fresh, bool save)
{
    SrvConfig cfg;
    bool ok;

    srv_config_load(&cfg, SEED_DIR, fresh);
    ok = srv_init(g_s, &cfg);
    if (ok && save)
        srv_save(g_s);
    if (ok)
        srv_free(g_s);
    return ok;
}

/* server.cfg as a fresh load reads it. */
static SrvConfig seed_cfg(void)
{
    SrvConfig cfg;

    srv_config_load(&cfg, SEED_DIR, 1);
    return cfg;
}

/* How many lines of server.cfg start with "seed". */
static int seed_lines(void)
{
    long n = 0;
    char *text = srv_read_file(SEED_DIR "/server.cfg", &n), *p;
    int lines = 0;

    if (!text)
        return -1;
    for (p = text; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL)
        lines += strncmp(p, "seed", 4) == 0;
    free(text);
    return lines;
}

static void seed_port_only(void)
{
    remove(SEED_DIR "/server.cfg");
    srv_write_file(SEED_DIR "/server.cfg", "port = 25599", 12);
}

void test_server_seed(void)
{
    SrvConfig cfg;

    g_s = malloc(sizeof *g_s);
    CHECK_EQ_INT(g_s != NULL, 1);
    if (!g_s)
        return;
    remove(SEED_DIR "/server.cfg");
    remove(SEED_DIR "/world.dat");
    remove(SEED_DIR "/bans.txt");

    /* No server.cfg at all: the fresh seed is used and written. */
    CHECK_EQ_INT(seed_start(12345u, true), 1);
    cfg = seed_cfg();
    CHECK_EQ_INT(cfg.seed_set, 1);
    CHECK_EQ_INT((int)cfg.seed, 12345);
    CHECK_EQ_INT(seed_lines(), 1);

    /* Restart with another fresh seed: server.cfg's wins, nothing added. */
    CHECK_EQ_INT(seed_start(999u, true), 1);
    CHECK_EQ_INT((int)g_s->cfg.seed, 12345);
    CHECK_EQ_INT((int)seed_cfg().seed, 12345);
    CHECK_EQ_INT(seed_lines(), 1);

    /* server.cfg with no seed key but a world: world.dat's seed is kept,
     * written, and the port line stays. */
    seed_port_only();
    CHECK_EQ_INT(seed_start(777u, false), 1);
    cfg = seed_cfg();
    CHECK_EQ_INT((int)cfg.seed, 12345);
    CHECK_EQ_INT(cfg.port, 25599);
    CHECK_EQ_INT(seed_lines(), 1);

    /* No world and no seed key: the fresh seed is written. */
    remove(SEED_DIR "/world.dat");
    seed_port_only();
    CHECK_EQ_INT(seed_start(4242u, false), 1);
    cfg = seed_cfg();
    CHECK_EQ_INT((int)cfg.seed, 4242);
    CHECK_EQ_INT(cfg.port, 25599);
    CHECK_EQ_INT(seed_lines(), 1);

    free(g_s);
    g_s = NULL;
}
