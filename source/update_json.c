#include "update_json.h"

#include <string.h>

/* The little of JSON the update check needs (update_json.h). */

#define DEPTH_MAX 32 /* deeper than this is not a reply we want */

/* The key wanted on a walk and where its value goes. */
typedef struct {
    const char *key;
    int depth;          /* the depth its object must be at; 0 for any */
    const char *suffix; /* its value must end so (any case); NULL for any */
    char *out;
    size_t out_n;
    bool found;
} Want;

static bool white(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static size_t skip_white(const char *s, size_t n, size_t i)
{
    while (i < n && white(s[i]))
        i++;
    return i;
}

/* The closing quote of the string opened at s[i], or n if it never closes. */
static size_t string_end(const char *s, size_t n, size_t i)
{
    for (i++; i < n; i++) {
        if (s[i] == '\\')
            i++; /* the escaped character, whatever it is */
        else if (s[i] == '"')
            return i;
    }
    return n;
}

static int hex(char c)
{
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
}

/* The string s[a] .. s[b] (its quotes) with its escapes undone into out.
 * \uXXXX past 0x7F becomes '?' (a link never has one); \u0000 and an
 * escape JSON lacks do not read. */
static bool decode(const char *s, size_t a, size_t b, char *out, size_t out_n)
{
    size_t i, k = 0;

    if (out_n == 0)
        return false;
    for (i = a + 1; i < b; i++) {
        char c = s[i];

        if (c == '\\') {
            c = s[++i];
            if (c == 'n')
                c = '\n';
            else if (c == 't')
                c = '\t';
            else if (c == 'r')
                c = '\r';
            else if (c == 'b')
                c = '\b';
            else if (c == 'f')
                c = '\f';
            else if (c == 'u') {
                int v = 0, d, j;

                if (i + 4 >= b)
                    return false;
                for (j = 1; j <= 4; j++) {
                    if ((d = hex(s[i + j])) < 0)
                        return false;
                    v = v * 16 + d;
                }
                if (v == 0)
                    return false;
                c = v < 0x80 ? (char)v : '?';
                i += 4;
            } else if (c != '"' && c != '\\' && c != '/') {
                return false;
            }
        }
        if (k + 1 >= out_n)
            return false;
        out[k++] = c;
    }
    out[k] = '\0';
    return true;
}

static bool is_key(const char *s, size_t a, size_t b, const char *key)
{
    size_t len = strlen(key);

    return b - a - 1 == len && memcmp(s + a + 1, key, len) == 0;
}

static bool ends_with(const char *text, const char *suffix)
{
    size_t t, f, i;

    if (suffix == NULL)
        return true;
    t = strlen(text);
    f = strlen(suffix);
    if (f > t)
        return false;
    for (i = 0; i < f; i++) {
        char c = text[t - f + i];

        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if (c != suffix[i])
            return false;
    }
    return true;
}

/* Walk s: true if it is one whole object (upd_json_complete()). With w,
 * the first value of w->key that fits w's other rules is taken on the
 * way. */
static bool walk(const char *s, size_t n, Want *w)
{
    char stack[DEPTH_MAX];
    int depth = 0;
    bool closed = false;
    size_t i;

    if (s == NULL)
        return false;
    i = skip_white(s, n, 0);
    if (i >= n || s[i] != '{')
        return false;
    for (; i < n; i++) {
        char c = s[i];

        if (closed) {
            if (!white(c))
                return false; /* something after the last '}' */
        } else if (c == '"') {
            size_t e = string_end(s, n, i), j;

            if (e >= n)
                return false; /* cut short inside a string */
            j = skip_white(s, n, e + 1);
            if (w != NULL && !w->found && j < n && s[j] == ':' && is_key(s, i, e, w->key) &&
                (w->depth == 0 || depth == w->depth)) {
                size_t v = skip_white(s, n, j + 1), ve;

                if (v < n && s[v] == '"') {
                    ve = string_end(s, n, v);
                    if (ve >= n)
                        return false;
                    w->found = decode(s, v, ve, w->out, w->out_n) && ends_with(w->out, w->suffix);
                    e = ve;
                }
            }
            i = e;
        } else if (c == '{' || c == '[') {
            if (depth >= DEPTH_MAX)
                return false;
            stack[depth++] = c;
        } else if (c == '}' || c == ']') {
            if (depth == 0 || stack[depth - 1] != (c == '}' ? '{' : '['))
                return false;
            if (--depth == 0)
                closed = true;
        }
    }
    return closed;
}

bool upd_json_complete(const char *s, size_t n)
{
    return walk(s, n, NULL);
}

static bool find(const char *s, size_t n, Want *w)
{
    walk(s, n, w);
    if (!w->found && w->out_n > 0)
        w->out[0] = '\0';
    return w->found;
}

bool upd_json_string(const char *s, size_t n, const char *key, char *out, size_t out_n)
{
    Want w = { key, 1, NULL, out, out_n, false };

    return find(s, n, &w);
}

bool upd_json_cia_url(const char *s, size_t n, char *out, size_t out_n)
{
    Want w = { "browser_download_url", 0, ".cia", out, out_n, false };

    return find(s, n, &w);
}
