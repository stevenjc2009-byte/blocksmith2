#include <stdio.h>
#include <string.h>

#include "joinform.h"
#include "test.h"

/* Row 9-15: the join screen's form: name tags checked (too long turned
 * away, not cut), codes checked, and the form kept in a file. */

#define JOINFORM_PATH "build-host/join-test.dat"

static void names(void)
{
    char out[NET_NAME_MAX + 1];

    CHECK_EQ_INT(joinform_name("steve_x", out) == NULL, 1);
    CHECK_EQ_INT(strcmp(out, "STEVE-X"), 0);
    CHECK_EQ_INT(joinform_name("ABCDEFGHIJKLMNOP", out) == NULL, 1); /* 16: fits */
    CHECK_EQ_INT(strcmp(out, "ABCDEFGHIJKLMNOP"), 0);
    CHECK_EQ_INT(joinform_name("ABCDEFGHIJKLMNOPQ", out) != NULL, 1); /* 17: no */
    CHECK_EQ_INT(out[0], 0);
    CHECK_EQ_INT(joinform_name("", out) != NULL, 1);
    CHECK_EQ_INT(joinform_name("  ..  ", out) != NULL, 1); /* nothing to draw */
}

static void codes(void)
{
    char code[INVITE_TEXT];
    uint32_t ip = 0;
    int port = 0;

    invite_make(0xC0A80028u, NET_PORT, code);
    CHECK_EQ_INT(joinform_code(code, &ip, &port) == NULL, 1);
    CHECK_EQ_INT((int)(ip == 0xC0A80028u), 1);
    CHECK_EQ_INT(port, NET_PORT);
    CHECK_EQ_INT(joinform_code("127.0.0.1:4000", &ip, &port) == NULL, 1);
    CHECK_EQ_INT((int)(ip == 0x7F000001u), 1);
    CHECK_EQ_INT(port, 4000);
    code[2] = code[2] == 'A' ? 'B' : 'A'; /* one letter wrong */
    CHECK_EQ_INT(joinform_code(code, &ip, &port) != NULL, 1);
    CHECK_EQ_INT(joinform_code("", &ip, &port) != NULL, 1);
}

static void kept(void)
{
    JoinForm f, g, h;

    remove(JOINFORM_PATH);
    CHECK_EQ_INT(joinform_read(&f, JOINFORM_PATH, 1234), 0); /* none: a fresh id */
    joinform_read(&h, JOINFORM_PATH, 1235);
    CHECK_EQ_INT(memcmp(f.id, h.id, NET_ID_BYTES) != 0, 1);
    CHECK_EQ_INT(f.name[0] + f.code[0], 0);
    snprintf(f.name, sizeof f.name, "%s", "STEVE");
    snprintf(f.code, sizeof f.code, "%s", "ABCD-EFGH");
    CHECK_EQ_INT(joinform_write(&f, JOINFORM_PATH), 1);
    CHECK_EQ_INT(joinform_read(&g, JOINFORM_PATH, 99), 1);
    CHECK_EQ_INT(memcmp(f.id, g.id, NET_ID_BYTES), 0); /* the same player next time */
    CHECK_EQ_INT(strcmp(g.name, "STEVE"), 0);
    CHECK_EQ_INT(strcmp(g.code, "ABCD-EFGH"), 0);
    remove(JOINFORM_PATH);
}

void test_joinform(void)
{
    names();
    codes();
    kept();
}
