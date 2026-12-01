#include "srv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* mp-: a server started with no seed in server.cfg gets a fresh random
 * one (or world.dat's, if the world is there already), and it is written
 * into server.cfg so the land is the same after every restart (srv.h). */

void srv_config_load(SrvConfig *cfg, const char *dir, uint32_t fresh)
{
    char path[260];

    srv_config_default(cfg);
    snprintf(cfg->dir, sizeof cfg->dir, "%s", dir);
    snprintf(path, sizeof path, "%s/server.cfg", dir);
    srv_config_read(cfg, path);
    if (!cfg->seed_set)
        cfg->seed = fresh;
}

bool srv_seed_keep(Server *s)
{
    char path[260], *text, *old;
    long n = 0;
    int k;
    bool ok;

    if (s->cfg.seed_set)
        return true;
    snprintf(path, sizeof path, "%s/server.cfg", s->cfg.dir);
    old = srv_read_file(path, &n);
    text = malloc((size_t)n + 128);
    if (!text) {
        free(old);
        return false;
    }
    if (old) {
        memcpy(text, old, (size_t)n);
        k = (int)n;
        if (k > 0 && text[k - 1] != '\n')
            text[k++] = '\n';
    } else {
        k = sprintf(text, "# Blocksmith 2 server settings (docs/multiplayer.md)\n");
    }
    k += sprintf(text + k, "seed = %lu\n", (unsigned long)s->cfg.seed);
    ok = srv_write_file(path, text, k);
    free(text);
    free(old);
    if (ok) {
        s->cfg.seed_set = true;
        srv_log(s, "seed %lu written into server.cfg", (unsigned long)s->cfg.seed);
    }
    return ok;
}
