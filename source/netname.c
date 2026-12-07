#include "netname.h"

#include <stdio.h>
#include <string.h>

/* mp-: name tags and chat words (netname.h). */

/* c as the font draws it (font.h: 0-9, '-', ' ', A-Z), or 0 to drop it. */
static char font_char(char c, bool chat)
{
    if (c >= 'a' && c <= 'z')
        return (char)(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == ' ')
        return c;
    if (c == '_' || c == '.')
        return chat && c == '.' ? '.' : '-';
    if (chat && (c == '!' || c == '?' || c == ',' || c == ':' || c == '\''))
        return c;
    return 0;
}

/* typed kept to the font, ends trimmed, spaces single, at most max. */
static void clean(const char *typed, char *out, int max, bool chat)
{
    int o = 0, i;
    bool space = false;

    for (i = 0; typed && typed[i] && i < 1024; i++) {
        char c = font_char(typed[i], chat);

        if (c == 0)
            continue;
        if (c == ' ') {
            space = o > 0;
            continue;
        }
        if (space && o < max) {
            out[o++] = ' ';
        }
        space = false;
        if (o >= max)
            break;
        out[o++] = c;
    }
    out[o] = '\0';
}

void netname_clean(const char *typed, char out[NET_NAME_MAX + 1])
{
    clean(typed, out, NET_NAME_MAX, false);
    if (out[0] == '\0')
        strcpy(out, "PLAYER");
}

void netname_unique(const char *typed, NetNameTaken taken, void *ctx, char out[NET_NAME_MAX + 1])
{
    char base[NET_NAME_MAX + 1];
    int k;

    netname_clean(typed, base);
    snprintf(out, NET_NAME_MAX + 1, "%s", base); /* CODE-2: never past its end */
    for (k = 2; taken && taken(ctx, out) && k < 1000; k++) {
        char num[8];
        int len = snprintf(num, sizeof num, "%d", k), keep = (int)strlen(base);

        if (keep > NET_NAME_MAX - len)
            keep = NET_NAME_MAX - len;
        memcpy(out, base, (size_t)keep);
        memcpy(out + keep, num, (size_t)len + 1);
    }
}

void netname_chat(const char *typed, char out[NET_CHAT_MAX + 1])
{
    clean(typed, out, NET_CHAT_MAX, true);
}
