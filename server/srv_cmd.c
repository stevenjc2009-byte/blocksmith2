#include "srv.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "under.h"

/* MP-2: commands typed in chat on a server (srv_more.h). A line that
 * starts with '!' and a letter (the game sends a typed '/' as '!') is a
 * command: answered to the one who typed it, never shown to the others. */

#define CMD_DAY_AT 0.06f   /* !DAY: the morning (a new world's time, sky.h) */
#define CMD_NIGHT_AT 0.55f /* !NIGHT: early night (bed.h: a bed works from 0.52) */
#define CMD_SPELL 600.0f   /* !RAIN, !CLEAR: seconds before the weather may turn again */

static void reply(SrvConn *c, const char *fmt, ...)
{
    char text[NET_CHAT_MAX + 1];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    srv_chat_to(c, text);
}

/* The next word of *p into out (at most cap - 1 letters); *p moves past it. */
static void word(const char **p, char *out, int cap)
{
    int n = 0;

    while (**p == ' ')
        (*p)++;
    while (**p && **p != ' ') {
        if (n < cap - 1)
            out[n++] = **p;
        (*p)++;
    }
    out[n] = 0;
}

static SrvConn *by_name(Server *s, const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && name[0] && !strcmp(s->player[i]->name, name))
            return s->player[i];
    return NULL;
}

/* c may be moved now: alive, not between worlds, not riding. */
static bool movable(SrvConn *c)
{
    if (c->dead)
        reply(c, "NOT WHILE DEAD");
    else if (c->crossing)
        reply(c, "NOT NOW");
    else if (c->st.flags & NET_F_RIDE)
        reply(c, "GET OFF FIRST");
    else
        return true;
    return false;
}

static void move_to(Server *s, SrvConn *c, float x, float y, float z)
{
    c->x = x;
    c->y = y;
    c->z = z;
    srv_teleport(s, c);
}

static void who(Server *s, SrvConn *c)
{
    char text[NET_CHAT_MAX + 1] = "ON:";
    int i, n = 3;

    for (i = 0; i < NET_SLOTS; i++)
        if (s->player[i] && n < NET_CHAT_MAX)
            n += snprintf(text + n, sizeof text - (size_t)n, " %s", s->player[i]->name);
    srv_chat_to(c, text);
}

static void clock_time(Server *s, SrvConn *c)
{
    float day = floorf(s->daytime), t = s->daytime - day;
    int mins = ((int)(t * 24.0f * 60.0f) + 6 * 60) % (24 * 60); /* 0 is sunrise, 6:00 */

    reply(c, "DAY %d, %02d:%02d", (int)day + 1, mins / 60, mins % 60);
}

/* The time of day jumps forward (never back) to at. */
static void set_time(Server *s, float at)
{
    float day = floorf(s->daytime);

    s->daytime = day + at + (s->daytime - day >= at ? 1.0f : 0.0f);
    srv_times(s);
}

static void home(Server *s, SrvConn *c, bool set)
{
    SrvHome *h;

    if (!movable(c))
        return;
    h = srv_home(s, c->hello.id, set);
    if (set) {
        if (!h) {
            reply(c, "NO ROOM FOR MORE HOMES");
            return;
        }
        h->dim = (uint8_t)c->dim;
        h->x = c->x;
        h->y = c->y;
        h->z = c->z;
        s->ex.homes_dirty = true; /* homes.txt with the world's next save */
        reply(c, "HOME SET AT %d %d %d", (int)floorf(c->x), (int)floorf(c->y), (int)floorf(c->z));
    } else if (!h)
        reply(c, "NO HOME YET: TYPE !SETHOME");
    else if (h->dim != c->dim)
        reply(c, "YOUR HOME IS IN THE OTHER WORLD");
    else
        move_to(s, c, h->x, h->y, h->z);
}

/* The ones only an admin may use; false if cmd is none of them. */
static bool admin(Server *s, SrvConn *c, const char *cmd, const char *arg)
{
    char text[NET_CHAT_MAX + 1];
    SrvConn *v;

    if (!strcmp(cmd, "DAY") || !strcmp(cmd, "NIGHT")) {
        set_time(s, cmd[0] == 'D' ? CMD_DAY_AT : CMD_NIGHT_AT);
        snprintf(text, sizeof text, "%s MADE IT %s", c->name, cmd);
        srv_chat_all(s, NET_FROM_SERVER, text);
    } else if (!strcmp(cmd, "RAIN") || !strcmp(cmd, "CLEAR")) {
        s->weather.raining = cmd[0] == 'R'; /* its strength follows (weather_step) */
        s->weather.left = CMD_SPELL;
        srv_times(s);
        reply(c, "THE WEATHER TURNS");
    } else if (!strcmp(cmd, "PVP")) {
        if (strcmp(arg, "ON") && strcmp(arg, "OFF")) {
            reply(c, "!PVP ON OR !PVP OFF");
            return true;
        }
        s->ex.pvp = arg[1] == 'N';
        snprintf(text, sizeof text, "PVP IS NOW %s", arg);
        srv_chat_all(s, NET_FROM_SERVER, text);
    } else if (!strcmp(cmd, "KICK")) {
        if ((v = by_name(s, arg)) == NULL)
            reply(c, "NO PLAYER %s", arg);
        else if (v == c)
            reply(c, "NOT YOURSELF");
        else
            srv_kick(s, v->slot, "KICKED BY AN ADMIN");
    } else if (!strcmp(cmd, "TP")) {
        if ((v = by_name(s, arg)) == NULL || v == c)
            reply(c, "NO PLAYER %s", arg);
        else if (v->dim != c->dim || v->dead || v->crossing)
            reply(c, "%s IS OUT OF REACH", arg);
        else if (movable(c))
            move_to(s, c, v->x, v->y, v->z);
    } else
        return false;
    return true;
}

static bool admin_word(const char *cmd)
{
    static const char *const words[] = {"DAY", "NIGHT", "RAIN", "CLEAR", "PVP", "KICK", "TP"};
    unsigned i;

    for (i = 0; i < sizeof words / sizeof words[0]; i++)
        if (!strcmp(cmd, words[i]))
            return true;
    return false;
}

bool srv_cmd(Server *s, SrvConn *c, const char *line)
{
    char cmd[12], arg[NET_NAME_MAX + 1];
    const char *p = line + 1;
    bool op;

    if (line[0] != '!' || line[1] < 'A' || line[1] > 'Z')
        return false; /* chat */
    word(&p, cmd, sizeof cmd);
    word(&p, arg, sizeof arg);
    op = srv_is_op(s, c->hello.id);
    srv_log(s, "%s: !%s %s", c->name, cmd, arg);
    if (!strcmp(cmd, "HELP")) {
        reply(c, "!WHO !TIME !SPAWN !HOME !SETHOME !CLAIM !UNCLAIM !LAND !TRUST NAME !UNTRUST NAME");
        if (op)
            reply(c, "ADMIN: !DAY !NIGHT !RAIN !CLEAR !PVP ON, OFF !KICK NAME !TP NAME");
    } else if (!strcmp(cmd, "WHO"))
        who(s, c);
    else if (!strcmp(cmd, "TIME"))
        clock_time(s, c);
    else if (!strcmp(cmd, "SPAWN")) {
        if (c->dim != UNDER_OVER)
            reply(c, "NOT FROM THE UNDERWORLD");
        else if (movable(c))
            move_to(s, c, (float)s->spawn_x + 0.5f, (float)srv_spawn_y(s, s->spawn_x, s->spawn_z),
                    (float)s->spawn_z + 0.5f);
    } else if (!strcmp(cmd, "SETHOME") || !strcmp(cmd, "HOME"))
        home(s, c, cmd[0] == 'S');
    else if (srv_claim_cmd(s, c, cmd, arg)) { /* MP-5 (srv_claim.c) */
    } else if (admin_word(cmd)) {
        if (!op)
            reply(c, "ONLY AN ADMIN CAN");
        else
            admin(s, c, cmd, arg);
    } else
        reply(c, "NO SUCH COMMAND: TRY !HELP");
    return true;
}
