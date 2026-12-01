#include <string.h>

#include "update_ca.h"

/* Which hosts the update check may talk to (update_ca.h). */

#define SUFFIX ".githubusercontent.com"
#define SUFFIX_N (sizeof SUFFIX - 1)
#define HOST_MAX 64

bool upd_url_host_ok(const char *url)
{
    char host[HOST_MAX + 1];
    const char *p;
    size_t n, i;

    if (url == NULL || strncmp(url, "https://", 8) != 0)
        return false;
    p = url + 8;
    n = strcspn(p, "/:?#");
    if (n == 0 || n > HOST_MAX)
        return false;
    for (i = 0; i < n; i++) {
        char c = p[i];

        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return false; /* '@', spaces and the like: not a plain host */
        host[i] = c;
    }
    host[n] = '\0';
    /* a port: only 443, then the path or nothing (strchr finds the \0 too) */
    if (p[n] == ':' && (strncmp(p + n, ":443", 4) != 0 || strchr("/?#", p[n + 4]) == NULL))
        return false;
    if (strcmp(host, "github.com") == 0 || strcmp(host, "api.github.com") == 0)
        return true;
    return n > SUFFIX_N && strcmp(host + n - SUFFIX_N, SUFFIX) == 0;
}
