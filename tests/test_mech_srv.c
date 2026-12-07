#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mech_rules.h"
#include "sky.h"
#include "srv.h"
#include "test.h"
#include "test_mech.h"

/* MECH-1, MECH-27 on the server: srv_init() applies server.cfg's difficulty and
 * rules, and srv_sim_step() keeps the day and the weather by them. */

#define DIR "build-host/mech-srv"

static Server *s_s;

static bool start(const char *text)
{
    SrvConfig cfg;
    char path[260];

    srv_mkdir(DIR);
    snprintf(path, sizeof path, "%s/server.cfg", DIR);
    remove(path);
    srv_write_file(path, text, (long)strlen(text));
    remove(DIR "/world.dat");
    srv_config_load(&cfg, DIR, 1);
    return srv_init(s_s, &cfg);
}

void test_mech_srv(void)
{
    s_s = malloc(sizeof *s_s);
    CHECK_EQ_INT(s_s != NULL, 1);
    if (!s_s)
        return;
    /* A file that switches the day and the weather off: the day stands still, rain stops at once. */
    mech_rules_reset();
    CHECK_EQ_INT(start("seed = 7\ndifficulty = hard\ndaycycle = off\nweather = off\n"), 1);
    CHECK_EQ_INT(mech_diff(), MECH_HARD);
    CHECK_EQ_INT(mech_rules_off(), MECH_RULE_WEATHER | MECH_RULE_DAYCYCLE);
    s_s->daytime = 0.3f;
    s_s->weather.raining = true;
    s_s->weather.strength = 1.0f;
    srv_sim_step(s_s, 50.0f);
    CHECK_NEAR(s_s->daytime, 0.3f, 0.0001f);
    CHECK_EQ_INT(s_s->weather.raining, 0);
    srv_free(s_s);
    /* A file that names none: NORMAL, every rule on, whatever the last server left, and the day moves. */
    mech_set_diff(MECH_HARD);
    mech_set_rules_off(MECH_RULES_ALL);
    CHECK_EQ_INT(start("seed = 7\n"), 1);
    CHECK_EQ_INT(mech_diff(), MECH_NORMAL);
    CHECK_EQ_INT(mech_rules_off(), 0);
    s_s->daytime = 0.3f;
    srv_sim_step(s_s, 5.0f);
    CHECK_EQ_INT(s_s->daytime != 0.3f, 1);
    srv_free(s_s);
    mech_rules_reset();
    free(s_s);
}
