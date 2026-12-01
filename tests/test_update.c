#include <string.h>

#include "test.h"
#include "update.h"
#include "update_json.h"
#include "update_ver.h"

/* Row 7-14: the update check's version numbers, its JSON scan and how it
 * reads GitHub's reply (update_ver.h, update_json.h, update.h). The UI
 * part is in test_update_ui.c. */

#define CIA "https://github.com/stevenjc2009-byte/blocksmith2/releases/download/v0.2.0/blocksmith2.cia"

/* Like GitHub's "latest release" reply: a tag_name inside another object
 * first, and the words "tag_name" and brackets in the body, neither of
 * which counts; a .3dsx asset before the .cia. */
static const char k_release[] =
    "{\n"
    "  \"url\": \"https://api.github.com/repos/stevenjc2009-byte/blocksmith2/releases/1\",\n"
    "  \"author\": {\"login\": \"x\", \"tag_name\": \"v9.9.9\"},\n"
    "  \"tag_name\": \"v0.2.0\",\n"
    "  \"body\": \"Fixes \\\"tag_name\\\": \\\"v8.0.0\\\" [and] {more}\",\n"
    "  \"assets\": [\n"
    "    {\"name\": \"blocksmith2.3dsx\", \"size\": 10, \"browser_download_url\": "
    "\"https://github.com/stevenjc2009-byte/blocksmith2/releases/download/v0.2.0/blocksmith2.3dsx\"},\n"
    "    {\"name\": \"blocksmith2.cia\", \"uploader\": {\"login\": \"y\"}, \"browser_download_url\": "
    "\"" CIA "\"}\n"
    "  ]\n"
    "}\n";

static const char k_no_cia[] =
    "{\"tag_name\": \"v0.2.0\", \"assets\": [{\"browser_download_url\": "
    "\"https://github.com/x/y/releases/download/v0.2.0/blocksmith2.3dsx\"}]}";

static int version_is(const UpdVersion *v, int major, int minor, int micro)
{
    return v->major == major && v->minor == minor && v->micro == micro;
}

static int reads(const char *s, int major, int minor, int micro)
{
    UpdVersion v = { -1, -1, -1 };

    return upd_version_parse(s, &v) && version_is(&v, major, minor, micro);
}

/* s does not read, and *out is left as it was. */
static int refused(const char *s)
{
    UpdVersion v = { 7, 8, 9 };

    return !upd_version_parse(s, &v) && version_is(&v, 7, 8, 9);
}

static void version_parse(void)
{
    static const char *const bad[] = { "",       "v",        "1",          "1.",
                                       "1.2.",   "1.2.3.4",  "1.2.3-beta", " 1.2.3",
                                       "x1.2.3", "vv1.2.3",  "1..2",       "12345.0.0",
                                       "-1.2.3", "1.2.3 ",   ".1.2",       "v 1.2.3" };
    unsigned i;
    int read = 0;

    CHECK_EQ_INT(reads("v1.2.3", 1, 2, 3), 1);
    CHECK_EQ_INT(reads("V1.2.3", 1, 2, 3), 1);
    CHECK_EQ_INT(reads("1.2.3", 1, 2, 3), 1); /* no 'v' */
    CHECK_EQ_INT(reads("0.10.0", 0, 10, 0), 1);
    CHECK_EQ_INT(reads("v1.2", 1, 2, 0), 1); /* no micro: 0 */
    CHECK_EQ_INT(reads("v12.0.7", 12, 0, 7), 1);
    CHECK_EQ_INT(reads("9999.9999.9999", 9999, 9999, 9999), 1);
    CHECK_EQ_INT(refused(NULL), 1);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++)
        if (!refused(bad[i])) {
            read++;
            printf("  \"%s\" read\n", bad[i]);
        }
    CHECK_EQ_INT(read, 0);
}

static int cmp(int a1, int a2, int a3, int b1, int b2, int b3)
{
    UpdVersion a = { a1, a2, a3 }, b = { b1, b2, b3 };
    int c = upd_version_cmp(&a, &b);

    return c < 0 ? -1 : c > 0 ? 1 : 0;
}

static void version_compare(void)
{
    UpdVersion game;
    char text[UPD_VERSION_TEXT];

    CHECK_EQ_INT(cmp(0, 1, 0, 0, 2, 0), -1); /* older */
    CHECK_EQ_INT(cmp(0, 2, 0, 0, 1, 0), 1);  /* newer */
    CHECK_EQ_INT(cmp(0, 1, 0, 0, 1, 0), 0);  /* the same */
    CHECK_EQ_INT(cmp(1, 0, 0, 0, 9, 9), 1);  /* major first */
    CHECK_EQ_INT(cmp(0, 9, 9, 1, 0, 0), -1);
    CHECK_EQ_INT(cmp(0, 2, 0, 0, 1, 99), 1); /* then minor */
    CHECK_EQ_INT(cmp(0, 1, 99, 0, 2, 0), -1);
    CHECK_EQ_INT(cmp(0, 1, 1, 0, 1, 0), 1); /* then micro */
    CHECK_EQ_INT(cmp(0, 1, 0, 0, 1, 1), -1);
    CHECK_EQ_INT(cmp(0, 10, 0, 0, 9, 0), 1); /* numbers, not text */

    upd_version_game(&game); /* the Makefile's numbers */
    CHECK_EQ_INT(version_is(&game, VERSION_MAJOR, VERSION_MINOR, VERSION_MICRO), 1);
    upd_version_text(&(UpdVersion){ 0, 1, 0 }, text, sizeof text);
    CHECK_EQ_INT(strcmp(text, "V0.1.0"), 0);
    upd_version_text(&(UpdVersion){ 12, 34, 5 }, text, sizeof text);
    CHECK_EQ_INT(strcmp(text, "V12.34.5"), 0);
    upd_version_text(&(UpdVersion){ 12, 34, 5 }, text, 3); /* cut short */
    CHECK_EQ_INT(strcmp(text, "V1"), 0);
}

static int complete(const char *s)
{
    return upd_json_complete(s, s == NULL ? 0 : strlen(s));
}

static void json_complete(void)
{
    size_t n = strlen(k_release), last = (size_t)(strrchr(k_release, '}') - k_release), len;
    int wrong = 0;

    CHECK_EQ_INT(complete(k_release), 1);
    CHECK_EQ_INT(complete(k_no_cia), 1);
    for (len = 0; len < n; len++) /* cut short anywhere before its last '}' */
        if (upd_json_complete(k_release, len) != (len > last))
            wrong++;
    CHECK_EQ_INT(wrong, 0);
    CHECK_EQ_INT(complete("{}"), 1);
    CHECK_EQ_INT(complete("  {} \r\n"), 1);
    CHECK_EQ_INT(complete("{\"a\": [1, {\"b\": \"}\"}], \"c\": \"\\\"]\"}"), 1);
    CHECK_EQ_INT(complete(""), 0);
    CHECK_EQ_INT(complete(NULL), 0);
    CHECK_EQ_INT(complete("[]"), 0);         /* not an object */
    CHECK_EQ_INT(complete("{} x"), 0);       /* more after it */
    CHECK_EQ_INT(complete("{}}"), 0);
    CHECK_EQ_INT(complete("{]"), 0);         /* closed by the wrong kind */
    CHECK_EQ_INT(complete("{\"a\": [1, 2}"), 0);
    CHECK_EQ_INT(complete("{\"a\": \"b}"), 0); /* a string never closed */
    CHECK_EQ_INT(complete("{\"a\": \"b\\\"}"), 0);
    CHECK_EQ_INT(complete("<html>Not JSON</html>"), 0);
}

static void json_string(void)
{
    char out[64];
    const char *s;

    CHECK_EQ_INT(upd_json_string(k_release, strlen(k_release), "tag_name", out, sizeof out), 1);
    CHECK_EQ_INT(strcmp(out, "v0.2.0"), 0); /* not the author's, not the body's */
    s = "{\"name\": \"tag_name\", \"tag_name\": \"v3.0.0\"}";
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, sizeof out), 1);
    CHECK_EQ_INT(strcmp(out, "v3.0.0"), 0); /* the word as a value is not the key */
    s = "{\"x\": \"tag_name\"}";
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, sizeof out), 0);
    CHECK_EQ_INT(out[0], '\0');
    s = "{\"message\": \"Not Found\"}"; /* no tag at all */
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, sizeof out), 0);
    s = "{\"tag_name\": 5}"; /* not a string */
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, sizeof out), 0);
    s = "{\"tag_name\" : \"v1\\/2\\\"x\\u0041\\n\"}"; /* escapes undone */
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, sizeof out), 1);
    CHECK_EQ_INT(strcmp(out, "v1/2\"xA\n"), 0);
    s = "{\"tag_name\": \"v0.2.0\"}";
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, 6), 0); /* 6 bytes: no room */
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, 7), 1);
    s = "{\"tag_name\": \"v0.2"; /* cut short in the value */
    CHECK_EQ_INT(upd_json_string(s, strlen(s), "tag_name", out, sizeof out), 0);
}

static void json_cia(void)
{
    char out[UPD_URL_MAX];
    const char *s;

    CHECK_EQ_INT(upd_json_cia_url(k_release, strlen(k_release), out, sizeof out), 1);
    CHECK_EQ_INT(strcmp(out, CIA), 0); /* the .cia, not the .3dsx before it */
    CHECK_EQ_INT(upd_json_cia_url(k_no_cia, strlen(k_no_cia), out, sizeof out), 0);
    CHECK_EQ_INT(out[0], '\0');
    s = "{\"assets\": [{\"browser_download_url\": \"https://a/B.CIA\"}]}"; /* any case */
    CHECK_EQ_INT(upd_json_cia_url(s, strlen(s), out, sizeof out), 1);
    CHECK_EQ_INT(strcmp(out, "https://a/B.CIA"), 0);
    s = "{\"assets\": [{\"browser_download_url\": \"https://a/b.cia.zip\"}]}";
    CHECK_EQ_INT(upd_json_cia_url(s, strlen(s), out, sizeof out), 0);
    s = "{\"assets\": [{\"browser_download_url\": \"https://a/b.cia\"}]}";
    CHECK_EQ_INT(upd_json_cia_url(s, strlen(s), out, 10), 0); /* too long for out */
    s = "{\"assets\": [{\"name\": \"b.cia\"}]}"; /* a name is not a link */
    CHECK_EQ_INT(upd_json_cia_url(s, strlen(s), out, sizeof out), 0);
}

static UpdResult reply(int status, const char *body, int major, int minor, int micro,
                       UpdCheck *c)
{
    UpdVersion game = { major, minor, micro };

    upd_check_reply(c, status, body, body == NULL ? 0 : strlen(body), &game);
    return c->result;
}

static void check_reply(void)
{
    static UpdCheck c; /* static: it holds a whole link */
    char cut[sizeof k_release];

    CHECK_EQ_INT(reply(0, NULL, 0, 1, 0, &c), UPD_RESULT_NO_NET);
    CHECK_EQ_INT(reply(404, "{\"message\": \"Not Found\"}", 0, 1, 0, &c), UPD_RESULT_NONE);
    CHECK_EQ_INT(reply(500, k_release, 0, 1, 0, &c), UPD_RESULT_HTTP);
    CHECK_EQ_INT(c.status, 500);
    CHECK_EQ_INT(reply(403, k_release, 0, 1, 0, &c), UPD_RESULT_HTTP);

    CHECK_EQ_INT(reply(200, k_release, 0, 1, 0, &c), UPD_RESULT_NEWER);
    CHECK_EQ_INT(version_is(&c.found, 0, 2, 0), 1);
    CHECK_EQ_INT(strcmp(c.url, CIA), 0);
    CHECK_EQ_INT(reply(200, k_release, 0, 2, 0, &c), UPD_RESULT_SAME); /* equal */
    CHECK_EQ_INT(c.url[0], '\0');
    CHECK_EQ_INT(reply(200, k_release, 0, 3, 0, &c), UPD_RESULT_SAME); /* the game is newer */
    CHECK_EQ_INT(reply(200, k_release, 0, 1, 9, &c), UPD_RESULT_NEWER);
    CHECK_EQ_INT(reply(200, k_no_cia, 0, 1, 0, &c), UPD_RESULT_NO_CIA);
    CHECK_EQ_INT(version_is(&c.found, 0, 2, 0), 1);
    CHECK_EQ_INT(c.url[0], '\0');
    CHECK_EQ_INT(reply(200, "{\"tag_name\": \"v0.2.0\", \"assets\": [{\"browser_download_url\": "
                            "\"http://a/b.cia\"}]}", 0, 1, 0, &c),
                 UPD_RESULT_NO_CIA); /* https only */

    memcpy(cut, k_release, sizeof cut);
    cut[strlen(k_release) / 2] = '\0'; /* tag read, the rest cut off */
    CHECK_EQ_INT(reply(200, cut, 0, 1, 0, &c), UPD_RESULT_BAD);
    CHECK_EQ_INT(reply(200, "{\"name\": \"x\"}", 0, 1, 0, &c), UPD_RESULT_BAD); /* no tag */
    CHECK_EQ_INT(reply(200, "{\"tag_name\": \"latest\"}", 0, 1, 0, &c), UPD_RESULT_BAD);
    CHECK_EQ_INT(reply(200, "<html></html>", 0, 1, 0, &c), UPD_RESULT_BAD);
    CHECK_EQ_INT(reply(200, NULL, 0, 1, 0, &c), UPD_RESULT_BAD);

    CHECK_EQ_INT(upd_is_redirect(301) && upd_is_redirect(302) && upd_is_redirect(303) &&
                     upd_is_redirect(307) && upd_is_redirect(308),
                 1);
    CHECK_EQ_INT(upd_is_redirect(200) || upd_is_redirect(300) || upd_is_redirect(304) ||
                     upd_is_redirect(404) || upd_is_redirect(0),
                 0);
}

void test_game_update(void)
{
    version_parse();
    version_compare();
    json_complete();
    json_string();
    json_cia();
    check_reply();
    test_game_update_ui();
}
