#include "joinform.h"

#include <stdio.h>
#include <string.h>

#include "netname.h"

/* Row 9-15: the join screen's form (joinform.h). */

const char *joinform_name(const char *typed, char out[NET_NAME_MAX + 1])
{
    const char *p;
    bool letters = false;

    out[0] = 0;
    if (strlen(typed) > NET_NAME_MAX)
        return "THE NAME IS TOO LONG";
    for (p = typed; *p; p++)
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9'))
            letters = true;
    if (!letters)
        return "TYPE A NAME";
    netname_clean(typed, out);
    return NULL;
}

const char *joinform_code(const char *typed, uint32_t *ip, int *port)
{
    if (!typed[0])
        return "TYPE THE SERVER CODE";
    if (!invite_parse(typed, ip, port))
        return "THAT CODE IS NOT RIGHT";
    return NULL;
}

const char *joinform_target(const char *typed, HostAddr *a)
{
    if (!typed[0])
        return "TYPE THE SERVER CODE";
    if (!hostaddr_parse(typed, a))
        return "THAT CODE IS NOT RIGHT";
    return NULL;
}

/* A fresh lasting id: the seed (the clock) stirred. */
static void fresh_id(uint8_t id[NET_ID_BYTES], uint32_t seed)
{
    int i;

    for (i = 0; i < NET_ID_BYTES; i++) {
        seed = seed * 1664525u + 1013904223u;
        id[i] = (uint8_t)(seed >> 24);
    }
}

/* One line of f into out (cap with the NUL): false at the end. */
static bool line(FILE *f, char *out, int cap)
{
    int n;

    if (!fgets(out, cap, f))
        return false;
    n = (int)strlen(out);
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r'))
        out[--n] = 0;
    return true;
}

bool joinform_read(JoinForm *f, const char *path, uint32_t seed)
{
    FILE *fp = fopen(path, "r");
    char hex[64];
    bool ok = false;
    int i;

    memset(f, 0, sizeof *f);
    if (fp) {
        ok = line(fp, hex, sizeof hex) && strlen(hex) == 2 * NET_ID_BYTES &&
             line(fp, f->name, sizeof f->name) && line(fp, f->code, sizeof f->code);
        for (i = 0; ok && i < NET_ID_BYTES; i++) {
            unsigned v;

            ok = sscanf(hex + 2 * i, "%2x", &v) == 1;
            f->id[i] = (uint8_t)v;
        }
        fclose(fp);
    }
    if (!ok) {
        memset(f, 0, sizeof *f);
        fresh_id(f->id, seed);
    }
    return ok;
}

bool joinform_write(const JoinForm *f, const char *path)
{
    FILE *fp = fopen(path, "w");
    int i;
    bool ok;

    if (!fp)
        return false;
    for (i = 0; i < NET_ID_BYTES; i++)
        fprintf(fp, "%02x", f->id[i]);
    fprintf(fp, "\n%s\n%s\n", f->name, f->code);
    ok = !ferror(fp);
    return fclose(fp) == 0 && ok;
}
