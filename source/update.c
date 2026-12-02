#include "update.h"

#include <stdio.h>
#include <string.h>

#include "update_json.h"
#include "worldlist.h"

/* The update screen's part with no 3DS calls (update.h). */

#define TAG_MAX 64 /* a longer tag_name does not read */

void upd_check_reply(UpdCheck *out, int status, const char *body, size_t n,
                     const UpdVersion *game)
{
    char tag[TAG_MAX];

    memset(out, 0, sizeof *out);
    out->status = status;
    if (status == 0) {
        out->result = UPD_RESULT_NO_NET;
    } else if (status == 404) {
        out->result = UPD_RESULT_NONE; /* the repository has no release yet */
    } else if (status != 200) {
        out->result = UPD_RESULT_HTTP;
    } else if (body == NULL || !upd_json_complete(body, n) ||
               !upd_json_string(body, n, "tag_name", tag, sizeof tag) ||
               !upd_version_parse(tag, &out->found)) {
        out->result = UPD_RESULT_BAD;
    } else if (upd_version_cmp(&out->found, game) <= 0) {
        out->result = UPD_RESULT_SAME;
    } else if (!upd_json_cia_url(body, n, out->url, sizeof out->url) ||
               strncmp(out->url, "https://", 8) != 0) {
        out->url[0] = '\0';
        out->result = UPD_RESULT_NO_CIA;
    } else {
        out->result = UPD_RESULT_NEWER;
    }
}

bool upd_is_redirect(int status)
{
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

void upd_open(Update *u, const UpdVersion *game)
{
    memset(u, 0, sizeof *u);
    u->state = UPD_CHECKING;
    u->game = *game;
}

void upd_checked(Update *u, const UpdCheck *c)
{
    if (u->state != UPD_CHECKING)
        return;
    u->check = *c;
    switch (c->result) {
    case UPD_RESULT_NEWER:
        u->state = UPD_FOUND;
        break;
    case UPD_RESULT_SAME:
        u->state = UPD_UP_TO_DATE;
        break;
    case UPD_RESULT_NONE:
    case UPD_RESULT_NO_CIA:
        u->state = UPD_NO_UPDATE;
        break;
    default:
        u->state = UPD_CHECK_FAILED;
        break;
    }
}

UpdAction upd_key(Update *u, UpdKey k)
{
    if (k == UPD_KEY_START)
        return u->state == UPD_INSTALLING ? UPD_ACT_NONE : UPD_ACT_QUIT;
    if (u->state == UPD_FOUND && k == UPD_KEY_A) {
        u->state = UPD_INSTALLING;
        u->done = u->total = 0;
        return UPD_ACT_INSTALL;
    }
    if (k == UPD_KEY_B &&
        (u->state == UPD_FOUND || u->state == UPD_UP_TO_DATE || u->state == UPD_NO_UPDATE ||
         u->state == UPD_CHECK_FAILED || u->state == UPD_INSTALL_FAILED))
        return UPD_ACT_CLOSE;
    return UPD_ACT_NONE;
}

void upd_progress(Update *u, uint32_t done, uint32_t total)
{
    if (u->state != UPD_INSTALLING)
        return;
    u->done = done;
    u->total = total;
}

void upd_installed(Update *u, bool ok)
{
    if (u->state == UPD_INSTALLING)
        u->state = ok ? UPD_INSTALLED : UPD_INSTALL_FAILED;
}

int upd_percent(uint32_t done, uint32_t total)
{
    return upd_bar_fill(done, total, 100);
}

int upd_bar_fill(uint32_t done, uint32_t total, int width)
{
    if (total == 0 || width <= 0)
        return 0;
    if (done >= total)
        return width;
    return (int)((uint64_t)done * (uint64_t)width / total);
}

void upd_line(const Update *u, char *out, size_t n)
{
    char v[UPD_VERSION_TEXT];

    if (n == 0)
        return;
    switch (u->state) {
    case UPD_CHECKING:
        snprintf(out, n, "CHECKING...");
        break;
    case UPD_UP_TO_DATE:
        upd_version_text(&u->game, v, sizeof v);
        snprintf(out, n, "UP TO DATE %s", v);
        break;
    case UPD_NO_UPDATE:
        snprintf(out, n, "NO UPDATE FOUND");
        break;
    case UPD_CHECK_FAILED:
        snprintf(out, n, "CHECK FAILED");
        break;
    case UPD_FOUND:
        upd_version_text(&u->check.found, v, sizeof v);
        snprintf(out, n, "UPDATE %s FOUND", v);
        break;
    case UPD_INSTALLING:
        snprintf(out, n, "INSTALLING %d%%", upd_percent(u->done, u->total));
        break;
    case UPD_INSTALL_FAILED:
        snprintf(out, n, "INSTALL FAILED");
        break;
    default:
        snprintf(out, n, "INSTALLED");
        break;
    }
}

void upd_detail(const Update *u, char *out, size_t n)
{
    char v[UPD_VERSION_TEXT];

    if (n == 0)
        return;
    out[0] = '\0';
    switch (u->state) {
    case UPD_CHECKING:
    case UPD_FOUND:
        upd_version_text(&u->game, v, sizeof v);
        snprintf(out, n, "THIS IS %s", v);
        break;
    case UPD_NO_UPDATE:
        upd_version_text(&u->check.found, v, sizeof v);
        if (u->check.result == UPD_RESULT_NO_CIA)
            snprintf(out, n, "%s HAS NO CIA FILE", v);
        else
            snprintf(out, n, "NO RELEASES YET");
        break;
    case UPD_CHECK_FAILED:
        if (u->check.result == UPD_RESULT_NO_NET)
            snprintf(out, n, "NO CONNECTION");
        else if (u->check.result == UPD_RESULT_HTTP)
            snprintf(out, n, "SERVER SAID %d", u->check.status);
        else
            snprintf(out, n, "BAD REPLY");
        break;
    case UPD_INSTALLING:
        snprintf(out, n, "KEEP THE 3DS ON");
        break;
    case UPD_INSTALL_FAILED:
        snprintf(out, n, "THE GAME IS AS IT WAS");
        break;
    case UPD_INSTALLED:
        snprintf(out, n, u->can_restart ? "START OPENS THE NEW ONE" : "RESTART THE GAME");
        break;
    default:
        break;
    }
}

const char *upd_left_button(const Update *u)
{
    if (u->state == UPD_INSTALLED)
        return u->can_restart ? "START  OPEN" : "START  QUIT";
    return u->state == UPD_FOUND ? "A  INSTALL" : NULL;
}

const char *upd_right_button(const Update *u)
{
    switch (u->state) {
    case UPD_FOUND:
        return "B  NOT NOW";
    case UPD_UP_TO_DATE:
    case UPD_NO_UPDATE:
    case UPD_CHECK_FAILED:
    case UPD_INSTALL_FAILED:
        return "B  BACK";
    default:
        return NULL;
    }
}

static bool on_button(int x, int y, int left, int top)
{
    return x >= left && x < left + WORLDLIST_BUTTON_W && y >= top &&
           y < top + WORLDLIST_BUTTON_H;
}

UpdKey upd_button_at(const Update *u, int x, int y)
{
    if (on_button(x, y, WORLDLIST_LEFT_X, WORLDLIST_TOP_Y) && upd_left_button(u) != NULL)
        return u->state == UPD_FOUND ? UPD_KEY_A : UPD_KEY_START;
    if (on_button(x, y, WORLDLIST_RIGHT_X, WORLDLIST_TOP_Y) && upd_right_button(u) != NULL)
        return UPD_KEY_B;
    return UPD_KEY_NONE;
}
