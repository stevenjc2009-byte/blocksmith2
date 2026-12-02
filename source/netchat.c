#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "font.h"
#include "framebuffer.h"
#include "netchat.h"

/* mp-: netchat.h. */

void netchat_init(ChatLog *c)
{
    memset(c, 0, sizeof *c);
}

static void push(ChatLog *c, const char *s, int len)
{
    if (c->n == NETCHAT_LINES) { /* the oldest goes */
        memmove(c->line[0], c->line[1], sizeof c->line[0] * (NETCHAT_LINES - 1));
        memmove(c->age, c->age + 1, sizeof c->age[0] * (NETCHAT_LINES - 1));
        c->n--;
    }
    memcpy(c->line[c->n], s, (size_t)len);
    c->line[c->n][len] = 0;
    c->age[c->n] = 0.0f;
    c->n++;
}

void netchat_add(ChatLog *c, const NetClient *nc, int slot, const char *text)
{
    char all[NET_NAME_MAX + 3 + NET_CHAT_MAX + 1];
    const char *p;
    int i;

    if (slot >= 0 && slot < NET_SLOTS && nc->remote[slot].name[0])
        snprintf(all, sizeof all, "%s: %s", nc->remote[slot].name, text);
    else if (slot >= 0 && slot < NET_SLOTS && slot == nc->welcome.slot)
        snprintf(all, sizeof all, "%s: %s", nc->welcome.name, text);
    else
        snprintf(all, sizeof all, "%s", text);
    for (i = 0; all[i]; i++)
        all[i] = (char)toupper((unsigned char)all[i]);
    for (p = all; *p;) {
        int len = (int)strlen(p), cut = len;

        if (len > NETCHAT_COLS) { /* at the last space that fits, else cut */
            for (cut = NETCHAT_COLS; cut > 0 && p[cut] != ' '; cut--)
                ;
            if (cut == 0)
                cut = NETCHAT_COLS;
        }
        push(c, p, cut);
        p += cut;
        while (*p == ' ')
            p++;
    }
}

void netchat_step(ChatLog *c, float dt)
{
    int i, gone = 0;

    for (i = 0; i < c->n; i++) {
        c->age[i] += dt;
        gone += c->age[i] > NETCHAT_SECS; /* oldest first: the old ones lead */
    }
    if (gone > 0) {
        memmove(c->line[0], c->line[gone], sizeof c->line[0] * (size_t)(c->n - gone));
        memmove(c->age, c->age + gone, sizeof c->age[0] * (size_t)(c->n - gone));
        c->n -= gone;
    }
}

bool netchat_event(ChatLog *c, const NetClient *nc, const NetEvent *ev, Signs *signs)
{
    if (ev->type == NETC_EV_CHAT) {
        netchat_add(c, nc, ev->slot, ev->text);
        return true;
    }
    if (ev->type == NETC_EV_SIGN) {
        sign_write(signs, ev->sign.at.x, ev->sign.at.y, ev->sign.at.z, ev->sign.text); /* blank: rubbed out */
        return true;
    }
    return false;
}

void netchat_draw_bgr8(const ChatLog *c, unsigned char *buf, int w, int h)
{
    int i, x, y;

    for (i = 0; i < c->n; i++) {
        int top = NETCHAT_BOTTOM - (c->n - i) * NETCHAT_PITCH + 1;
        int right = NETCHAT_X + (int)strlen(c->line[i]) * (FONT_W + 1);

        for (y = top - 1; y < top + FONT_H + 1; y++) /* the band */
            for (x = NETCHAT_X - 2; x <= right; x++)
                fb_put_bgr8(buf, w, h, x, y, 20, 30, 20);
        font_draw_bgr8(buf, w, h, NETCHAT_X, top, c->line[i], 1, 255, 255, 255);
    }
}
