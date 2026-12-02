#include "hostaddr.h"

#include <stdio.h>
#include <string.h>

#include "invite.h"

/* A server named by host name and port (hostaddr.h). */

static bool name_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

static bool is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/* host[0 .. n): labels 1 to 63 long, no dash at either end of one, a letter somewhere. */
static bool name_ok(const char *host, int n)
{
    int start = 0, i;
    bool letter = false;

    for (i = 0; i <= n; i++) {
        if (i < n && host[i] != '.') {
            if (is_letter(host[i]))
                letter = true;
            continue;
        }
        if (i - start < 1 || i - start > 63 || host[start] == '-' || host[i - 1] == '-')
            return false;
        start = i + 1;
    }
    return letter;
}

bool hostaddr_parse_name(const char *text, char host[HOSTADDR_HOST_MAX + 1], int *port)
{
    char t[HOSTADDR_TEXT];
    int i = 0, o = 0, colon, p = 0, digits = 0, k;

    while (text[i] == ' ')
        i++;
    while (text[i] && o < (int)sizeof t - 1)
        t[o++] = text[i++];
    if (text[i])
        return false;
    while (o > 0 && t[o - 1] == ' ')
        o--;
    t[o] = '\0';
    for (colon = o - 1; colon >= 0 && t[colon] != ':'; colon--)
        ;
    if (colon < 1 || colon > HOSTADDR_HOST_MAX)
        return false;
    for (k = 0; k < colon; k++)
        if (!name_char(t[k]))
            return false;
    if (!name_ok(t, colon))
        return false;
    for (k = colon + 1; t[k]; k++) {
        if (t[k] < '0' || t[k] > '9' || ++digits > 5)
            return false;
        p = p * 10 + (t[k] - '0');
    }
    if (digits == 0 || p < 1 || p > 65535)
        return false;
    for (k = 0; k < colon; k++)
        host[k] = (char)(t[k] >= 'A' && t[k] <= 'Z' ? t[k] - 'A' + 'a' : t[k]);
    host[colon] = '\0';
    *port = p;
    return true;
}

bool hostaddr_parse(const char *text, HostAddr *out)
{
    memset(out, 0, sizeof *out);
    if (invite_parse(text, &out->ip, &out->port))
        return true;
    out->named = true;
    if (hostaddr_parse_name(text, out->host, &out->port))
        return true;
    memset(out, 0, sizeof *out);
    return false;
}

void hostaddr_text(const HostAddr *a, char out[HOSTADDR_TEXT])
{
    char ip[INVITE_ADDR_TEXT];

    if (!a->named) {
        invite_addr_text(a->ip, a->port, ip);
        snprintf(out, HOSTADDR_TEXT, "%s", ip);
    } else {
        snprintf(out, HOSTADDR_TEXT, "%s:%d", a->host, a->port);
    }
}
