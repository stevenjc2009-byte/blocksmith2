#include "srv.h"

#include <string.h>

/* The v0.4.0 picks' server.cfg keys (srv_more.h). */

bool srv_cfg_on(const char *value)
{
    return !strcmp(value, "on") || !strcmp(value, "yes") || !strcmp(value, "true") || !strcmp(value, "1");
}

void srv_config_more(SrvConfig *cfg, const char *key, const char *value)
{
    if (!strcmp(key, "pvp")) /* MP-1 */
        cfg->pvp = srv_cfg_on(value);
}
