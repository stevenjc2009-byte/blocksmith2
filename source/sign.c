#include "sign.h"

#include <string.h>

#include "achieve.h"
#include "block.h"

/* The words on the signs (sign.h). */

/* The longest typed line looked at: past this many letters it could never
 * reach the board (SIGN_LINES lines of SIGN_LINE_MAX and the spaces
 * between take far fewer). */
#define TYPED_LINE_MAX 128

void sign_init(Signs *ss)
{
    int i;

    for (i = 0; i < SIGN_MAX; i++)
        sign_free(&ss->sign[i]);
}

Sign *sign_at(Signs *ss, int x, int y, int z)
{
    int i;

    for (i = 0; i < SIGN_MAX; i++) {
        Sign *s = &ss->sign[i];

        if (s->used && s->x == x && s->y == y && s->z == z)
            return s;
    }
    return NULL;
}

void sign_free(Sign *s)
{
    memset(s, 0, sizeof *s);
}

int sign_used(const Signs *ss)
{
    int i, n = 0;

    for (i = 0; i < SIGN_MAX; i++)
        n += ss->sign[i].used;
    return n;
}

bool sign_char_ok(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == ' ';
}

bool sign_blank(const Sign *s)
{
    int i;

    for (i = 0; i < SIGN_LINES; i++)
        if (s->line[i][0] != '\0')
            return false;
    return true;
}

/* One typed line (n characters at typed) cleaned into out: capitals, the
 * font's letters only, one space between words and none at the ends.
 * Returns its length. */
static int clean_line(const char *typed, int n, char out[TYPED_LINE_MAX + 1])
{
    int i, len = 0;
    bool space = false; /* a space is owed before the next letter */

    for (i = 0; i < n && len < TYPED_LINE_MAX; i++) {
        char c = typed[i];

        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        if (c == ' ') {
            space = len > 0;
            continue;
        }
        if (!sign_char_ok(c))
            continue;
        if (space && len < TYPED_LINE_MAX - 1)
            out[len++] = ' ';
        space = false;
        out[len++] = c;
    }
    out[len] = '\0';
    return len;
}

/* text (len letters, cleaned) onto the board from line *ln on, going on to
 * the next line where it is too long. */
static void wrap(Sign *s, int *ln, const char *text, int len)
{
    for (;;) {
        int cut = len, i;

        if (len > SIGN_LINE_MAX) { /* at the last space that fits, or SIGN_LINE_MAX */
            for (cut = SIGN_LINE_MAX; cut > 0 && text[cut] != ' '; cut--)
                ;
            if (cut == 0)
                cut = SIGN_LINE_MAX;
        }
        if (*ln < SIGN_LINES) {
            memcpy(s->line[*ln], text, (size_t)cut);
            s->line[*ln][cut] = '\0';
        }
        (*ln)++;
        for (i = cut; i < len && text[i] == ' '; i++) /* the space it went on at */
            ;
        if (i >= len)
            return;
        text += i;
        len -= i;
    }
}

void sign_set_text(Sign *s, const char *typed)
{
    char clean[TYPED_LINE_MAX + 1];
    int ln = 0;

    memset(s->line, 0, sizeof s->line);
    while (ln < SIGN_LINES) {
        const char *end = strchr(typed, '\n');
        int n = end ? (int)(end - typed) : (int)strlen(typed);

        wrap(s, &ln, clean, clean_line(typed, n, clean));
        if (!end)
            break;
        typed = end + 1;
    }
}

void sign_text(const Sign *s, char out[SIGN_TEXT_SIZE])
{
    int i, last = -1, n = 0;

    for (i = 0; i < SIGN_LINES; i++)
        if (s->line[i][0] != '\0')
            last = i;
    for (i = 0; i <= last; i++) {
        size_t len = strlen(s->line[i]);

        if (i > 0)
            out[n++] = '\n';
        memcpy(out + n, s->line[i], len);
        n += (int)len;
    }
    out[n] = '\0';
}

bool sign_write(Signs *ss, int x, int y, int z, const char *typed)
{
    Sign *s = sign_at(ss, x, y, z);
    Sign made;
    int i;

    memset(&made, 0, sizeof made);
    sign_set_text(&made, typed);
    if (sign_blank(&made)) {
        if (s != NULL)
            sign_free(s);
        return true;
    }
    for (i = 0; s == NULL && i < SIGN_MAX; i++)
        if (!ss->sign[i].used)
            s = &ss->sign[i];
    if (s == NULL)
        return false;
    made.used = true;
    made.x = x;
    made.y = y;
    made.z = z;
    *s = made;
    achieve_earn(achieve_live(), ACHIEVE_SIGN); /* row 7-07 */
    return true;
}

void sign_broke(Signs *ss, int x, int y, int z, int block)
{
    Sign *s;

    if (block_is_sign(block) && (s = sign_at(ss, x, y, z)) != NULL)
        sign_free(s);
}
