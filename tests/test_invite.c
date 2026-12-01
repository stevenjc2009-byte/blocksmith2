#include <string.h>

#include "invite.h"
#include "net_msg.h"
#include "netname.h"
#include "test.h"

/* mp-: invite codes go round and turn typos away (invite.h); name tags
 * are kept to the font and made unique (netname.h). */

#define IP(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

static const char k_letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

static void test_invite_round(void)
{
    static const uint32_t ips[] = {IP(192, 168, 0, 40), IP(10, 0, 0, 1), IP(0, 0, 0, 0),
                                   IP(255, 255, 255, 255), IP(172, 16, 254, 3)};
    static const int ports[] = {NET_PORT, 1, 25565, 65535, NET_PORT + 1};
    char code[INVITE_TEXT];
    uint32_t ip;
    int port, i, j;

    for (i = 0; i < 5; i++)
        for (j = 0; j < 5; j++) {
            invite_make(ips[i], ports[j], code);
            CHECK_EQ_INT((int)strlen(code), ports[j] == NET_PORT ? 9 : 14);
            CHECK_EQ_INT(invite_read(code, &ip, &port), 1);
            CHECK_EQ_INT(ip == ips[i] && port == ports[j], 1);
        }
    /* typed sloppily: small letters, no dashes, O for 0, I or L for 1 */
    invite_make(IP(192, 168, 0, 40), NET_PORT, code);
    {
        char sloppy[INVITE_TEXT];
        int o = 0;

        for (i = 0; code[i]; i++) {
            char c = code[i];

            if (c == '-')
                continue;
            if (c == '0')
                c = 'o';
            else if (c == '1')
                c = 'l';
            else if (c >= 'A' && c <= 'Z')
                c = (char)(c - 'A' + 'a');
            sloppy[o++] = c;
        }
        sloppy[o] = '\0';
        CHECK_EQ_INT(invite_read(sloppy, &ip, &port), 1);
        CHECK_EQ_INT(ip == IP(192, 168, 0, 40) && port == NET_PORT, 1);
    }
}

/* Every code with one letter changed to every other letter is refused. */
static void test_invite_typos(void)
{
    char code[INVITE_TEXT], bad[INVITE_TEXT];
    uint32_t ip;
    int port, i, k, tried = 0, refused = 0, t;

    for (t = 0; t < 2; t++) {
        invite_make(IP(192, 168, 0, 40), t ? 4000 : NET_PORT, code);
        for (i = 0; code[i]; i++) {
            if (code[i] == '-')
                continue;
            for (k = 0; k < 32; k++) {
                if (k_letters[k] == code[i])
                    continue;
                strcpy(bad, code);
                bad[i] = k_letters[k];
                tried++;
                refused += !invite_read(bad, &ip, &port);
            }
        }
    }
    CHECK_EQ_INT(tried, (8 + 12) * 31);
    CHECK_EQ_INT(refused, tried);
    /* too short, too long, letters that are no letter */
    CHECK_EQ_INT(invite_read("ABCD-EFG", &ip, &port), 0);
    CHECK_EQ_INT(invite_read("ABCD-EFGH-J", &ip, &port), 0);
    CHECK_EQ_INT(invite_read("ABCD-EFG!", &ip, &port), 0);
    CHECK_EQ_INT(invite_read("ABCD-EFGU", &ip, &port), 0);
    CHECK_EQ_INT(invite_read("", &ip, &port), 0);
}

static void test_invite_parse(void)
{
    char code[INVITE_TEXT], text[INVITE_ADDR_TEXT];
    uint32_t ip;
    int port;

    CHECK_EQ_INT(invite_parse("192.168.0.40", &ip, &port), 1);
    CHECK_EQ_INT(ip == IP(192, 168, 0, 40) && port == NET_PORT, 1);
    CHECK_EQ_INT(invite_parse("  10.0.0.7:4000 ", &ip, &port), 1);
    CHECK_EQ_INT(ip == IP(10, 0, 0, 7) && port == 4000, 1);
    CHECK_EQ_INT(invite_parse("256.1.1.1", &ip, &port), 0);
    CHECK_EQ_INT(invite_parse("1.2.3", &ip, &port), 0);
    CHECK_EQ_INT(invite_parse("1.2.3.4:0", &ip, &port), 0);
    CHECK_EQ_INT(invite_parse("1.2.3.4:65536", &ip, &port), 0);
    CHECK_EQ_INT(invite_parse("1.2.3.4:", &ip, &port), 0);
    invite_make(IP(86, 7, 99, 200), 30000, code);
    CHECK_EQ_INT(invite_parse(code, &ip, &port), 1);
    CHECK_EQ_INT(ip == IP(86, 7, 99, 200) && port == 30000, 1);
    invite_addr_text(IP(192, 168, 0, 40), 0, text);
    CHECK_EQ_INT(strcmp(text, "192.168.0.40"), 0);
    invite_addr_text(IP(255, 255, 255, 255), 65535, text);
    CHECK_EQ_INT(strcmp(text, "255.255.255.255:65535"), 0);
}

static bool taken_in(void *ctx, const char *name)
{
    const char *const *list = ctx;
    int i;

    for (i = 0; list[i]; i++)
        if (strcmp(list[i], name) == 0)
            return true;
    return false;
}

static void test_names(void)
{
    static const char *const taken[] = {"STEVE", "STEVE2", "ABCDEFGHIJKLMNOP", "ABCDEFGHIJKLMNO2", NULL};
    char out[NET_NAME_MAX + 1], chat[NET_CHAT_MAX + 1];

    netname_clean("  steve_the.great  ", out);
    CHECK_EQ_INT(strcmp(out, "STEVE-THE-GREAT"), 0);
    netname_clean("a   b", out);
    CHECK_EQ_INT(strcmp(out, "A B"), 0);
    netname_clean("\x01\xff@#$", out);
    CHECK_EQ_INT(strcmp(out, "PLAYER"), 0);
    netname_clean("", out);
    CHECK_EQ_INT(strcmp(out, "PLAYER"), 0);
    netname_clean("abcdefghijklmnopqrstuvwxyz", out);
    CHECK_EQ_INT(strcmp(out, "ABCDEFGHIJKLMNOP"), 0);
    netname_clean(NULL, out);
    CHECK_EQ_INT(strcmp(out, "PLAYER"), 0);

    netname_unique("alex", taken_in, (void *)taken, out);
    CHECK_EQ_INT(strcmp(out, "ALEX"), 0);
    netname_unique("steve", taken_in, (void *)taken, out);
    CHECK_EQ_INT(strcmp(out, "STEVE3"), 0);
    netname_unique("abcdefghijklmnopq", taken_in, (void *)taken, out);
    CHECK_EQ_INT(strcmp(out, "ABCDEFGHIJKLMNO3"), 0);
    CHECK_EQ_INT((int)strlen(out), NET_NAME_MAX);

    netname_chat("hi, all! ok? <script>", chat);
    CHECK_EQ_INT(strcmp(chat, "HI, ALL! OK? SCRIPT"), 0);
}

void test_invite(void)
{
    test_invite_round();
    test_invite_typos();
    test_invite_parse();
    test_names();
}
