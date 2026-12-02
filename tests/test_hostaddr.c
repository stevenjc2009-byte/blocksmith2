#include <stdio.h>
#include <string.h>

#include "hostaddr.h"
#include "invite.h"
#include "joinform.h"
#include "test.h"

/* A server named by host name and port (hostaddr.h): accepted and refused
 * names, and the old forms (invite codes, a.b.c.d[:port]) read as before. */

#define IP(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

static void names(void)
{
    char host[HOSTADDR_HOST_MAX + 1];
    char long63[80], long64[80], long80[100], long81[100];
    int port = 0;

    CHECK_EQ_INT(hostaddr_parse_name("foo-bar.gl.at.ply.gg:12345", host, &port), 1);
    CHECK_EQ_INT(strcmp(host, "foo-bar.gl.at.ply.gg"), 0);
    CHECK_EQ_INT(port, 12345);
    CHECK_EQ_INT(hostaddr_parse_name("  Play.Example.COM:1 ", host, &port), 1); /* lower case, spaces skipped */
    CHECK_EQ_INT(strcmp(host, "play.example.com"), 0);
    CHECK_EQ_INT(port, 1);
    CHECK_EQ_INT(hostaddr_parse_name("localhost:25570", host, &port), 1);
    CHECK_EQ_INT(hostaddr_parse_name("a.b:65535", host, &port), 1);
    CHECK_EQ_INT(port, 65535);
    CHECK_EQ_INT(hostaddr_parse_name("3d-shop.example:80", host, &port), 1); /* digits in a label */
    CHECK_EQ_INT(hostaddr_parse_name("1host.example:80", host, &port), 1);

    /* the port is required, and 1 .. 65535 */
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com:", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com:0", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com:65536", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com:123456", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com:12a", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com:-5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name(":5", host, &port), 0);
    /* characters and labels */
    CHECK_EQ_INT(hostaddr_parse_name("play_x.example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play x.example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("pla/y.example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("-play.example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play-.example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play..example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name(".play.example.com:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("play.example.com.:5", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("a:b.example.com:5", host, &port), 0);
    /* an IPv4 address is not a name */
    CHECK_EQ_INT(hostaddr_parse_name("1.2.3.4:25570", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("999.1.1.1:25570", host, &port), 0);
    /* lengths: a label of 63 fits, 64 does not; the name 80 fits, 81 does not */
    memset(long63, 'a', 63);
    strcpy(long63 + 63, ".x:5");
    CHECK_EQ_INT(hostaddr_parse_name(long63, host, &port), 1);
    memset(long64, 'a', 64);
    strcpy(long64 + 64, ".x:5");
    CHECK_EQ_INT(hostaddr_parse_name(long64, host, &port), 0);
    memset(long80, 'a', 80);
    memcpy(long80 + 30, ".", 1); /* labels of 30 and 49 */
    strcpy(long80 + 80, ":5");
    CHECK_EQ_INT(hostaddr_parse_name(long80, host, &port), 1);
    CHECK_EQ_INT((int)strlen(host), 80);
    memset(long81, 'a', 81);
    memcpy(long81 + 30, ".", 1);
    strcpy(long81 + 81, ":5");
    CHECK_EQ_INT(hostaddr_parse_name(long81, host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("", host, &port), 0);
    CHECK_EQ_INT(hostaddr_parse_name("   ", host, &port), 0);
}

static void old_forms(void)
{
    HostAddr a;
    char code[INVITE_TEXT], text[HOSTADDR_TEXT];

    /* IPv4, with and without a port: the address, not a name */
    CHECK_EQ_INT(hostaddr_parse("192.168.0.40", &a), 1);
    CHECK_EQ_INT(a.named, 0);
    CHECK_EQ_INT((int)a.ip, (int)IP(192, 168, 0, 40));
    CHECK_EQ_INT(a.port, NET_PORT);
    CHECK_EQ_INT(hostaddr_parse("  10.0.0.7:4000 ", &a), 1);
    CHECK_EQ_INT(a.named, 0);
    CHECK_EQ_INT((int)a.ip, (int)IP(10, 0, 0, 7));
    CHECK_EQ_INT(a.port, 4000);
    /* an invite code, either length */
    invite_make(IP(86, 7, 99, 200), 30000, code);
    CHECK_EQ_INT(hostaddr_parse(code, &a), 1);
    CHECK_EQ_INT(a.named, 0);
    CHECK_EQ_INT((int)a.ip, (int)IP(86, 7, 99, 200));
    CHECK_EQ_INT(a.port, 30000);
    invite_make(IP(86, 7, 99, 200), NET_PORT, code);
    CHECK_EQ_INT(hostaddr_parse(code, &a), 1);
    CHECK_EQ_INT(a.port, NET_PORT);
    /* still refused */
    CHECK_EQ_INT(hostaddr_parse("256.1.1.1", &a), 0);
    CHECK_EQ_INT(hostaddr_parse("1.2.3.4:0", &a), 0);
    CHECK_EQ_INT(hostaddr_parse("ABCD-EFGH-JK", &a), 0);
    CHECK_EQ_INT(hostaddr_parse("", &a), 0);
    /* a name, and the text to show */
    CHECK_EQ_INT(hostaddr_parse("Foo.Example.com:9", &a), 1);
    CHECK_EQ_INT(a.named, 1);
    hostaddr_text(&a, text);
    CHECK_EQ_INT(strcmp(text, "foo.example.com:9"), 0);
    CHECK_EQ_INT(hostaddr_parse("1.2.3.4:5", &a), 1);
    hostaddr_text(&a, text);
    CHECK_EQ_INT(strcmp(text, "1.2.3.4:5"), 0);
}

static void form(void)
{
    HostAddr a;
    JoinForm f, g;
    uint32_t ip;
    int port;
    const char *path = "build-host/join-host-test.dat";

    CHECK_EQ_INT(joinform_target("foo-bar.gl.at.ply.gg:12345", &a) == NULL, 1);
    CHECK_EQ_INT(a.named, 1);
    CHECK_EQ_INT(joinform_target("foo bar", &a) != NULL, 1);
    CHECK_EQ_INT(joinform_target("", &a) != NULL, 1);
    CHECK_EQ_INT(joinform_target("192.168.0.40:25570", &a) == NULL, 1);
    CHECK_EQ_INT(a.named, 0);
    CHECK_EQ_INT(joinform_code("192.168.0.40", &ip, &port) == NULL, 1); /* the old check: unchanged */
    CHECK_EQ_INT(joinform_code("foo.example.com:5", &ip, &port) != NULL, 1);
    /* the typed name is kept in join.dat and read back whole */
    memset(&f, 0, sizeof f);
    memcpy(f.id, "\x01\x02\x03\x04\x05\x06\x07\x08", NET_ID_BYTES);
    snprintf(f.name, sizeof f.name, "STEVE");
    snprintf(f.code, sizeof f.code, "VERY-LONG-TUNNEL-NAME.GL.AT.PLY.GG:12345");
    CHECK_EQ_INT(joinform_write(&f, path), 1);
    CHECK_EQ_INT(joinform_read(&g, path, 1), 1);
    CHECK_EQ_INT(strcmp(g.code, f.code), 0);
    CHECK_EQ_INT(joinform_target(g.code, &a) == NULL, 1);
    remove(path);
}

void test_hostaddr(void)
{
    names();
    old_forms();
    form();
}
