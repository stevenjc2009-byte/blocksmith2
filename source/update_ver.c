#include "update_ver.h"

#include <stdio.h>

/* Version numbers for the update check (update_ver.h). */

/* One part's digits from *p: true and *p past them if there are 1 to 4. */
static bool part(const char **p, int *out)
{
    int v = 0, digits = 0;

    while (**p >= '0' && **p <= '9') {
        if (++digits > 4)
            return false; /* more than UPD_VERSION_PART_MAX */
        v = v * 10 + (**p - '0');
        (*p)++;
    }
    if (digits == 0)
        return false;
    *out = v;
    return true;
}

bool upd_version_parse(const char *s, UpdVersion *out)
{
    UpdVersion v = { 0, 0, 0 };

    if (s == NULL)
        return false;
    if (*s == 'v' || *s == 'V')
        s++;
    if (!part(&s, &v.major) || *s++ != '.' || !part(&s, &v.minor))
        return false;
    if (*s == '.') {
        s++;
        if (!part(&s, &v.micro))
            return false;
    }
    if (*s != '\0')
        return false;
    *out = v;
    return true;
}

int upd_version_cmp(const UpdVersion *a, const UpdVersion *b)
{
    if (a->major != b->major)
        return a->major < b->major ? -1 : 1;
    if (a->minor != b->minor)
        return a->minor < b->minor ? -1 : 1;
    if (a->micro != b->micro)
        return a->micro < b->micro ? -1 : 1;
    return 0;
}

void upd_version_game(UpdVersion *out)
{
    out->major = VERSION_MAJOR;
    out->minor = VERSION_MINOR;
    out->micro = VERSION_MICRO;
}

void upd_version_text(const UpdVersion *v, char *out, size_t n)
{
    if (n > 0)
        snprintf(out, n, "V%d.%d.%d", v->major, v->minor, v->micro);
}
