#include <string.h>

#include "chatinput.h"
#include "net_msg.h"
#include "test.h"

/* mp-: typing chat on a server (chatinput.h): when the keyboard may open,
 * and what a typed line sends. The sent bytes are read back as the server
 * would (net_get_chat). */

static NetClient s_nc;

static void playing(void)
{
    memset(&s_nc, 0, sizeof s_nc);
    s_nc.phase = NETC_PLAYING;
}

/* The last message queued: its text, or "" if nothing was queued. */
static int sent_text(char out[NET_CHAT_MAX + 1])
{
    NetChat m;
    const uint8_t *data;
    int n = netclient_out(&s_nc, &data);

    out[0] = '\0';
    if (n <= 2 || !net_get_chat(data + 2, n - 2, NET_C_CHAT, &m))
        return n;
    strcpy(out, m.text);
    return n;
}

static void can_open(void)
{
    playing();
    CHECK_EQ_INT(chatinput_can_open(&s_nc, true, false), 1);
    CHECK_EQ_INT(chatinput_can_open(NULL, false, false), 0);  /* single player */
    CHECK_EQ_INT(chatinput_can_open(&s_nc, false, false), 0); /* a client, not online */
    CHECK_EQ_INT(chatinput_can_open(&s_nc, true, true), 0);   /* dead */
    s_nc.phase = NETC_JOINING;
    CHECK_EQ_INT(chatinput_can_open(&s_nc, true, false), 0);  /* not in yet */
}

static void sends(void)
{
    char t[NET_CHAT_MAX + 1];
    char big[300];
    int i;

    playing();
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, "Hello there!"), 1);
    CHECK_EQ_INT(sent_text(t) > 0, 1);
    CHECK_EQ_INT(strcmp(t, "HELLO THERE!"), 0); /* the send reached netclient_chat */

    /* cancel and blank send nothing */
    playing();
    CHECK_EQ_INT(chatinput_submit(&s_nc, false, "hello"), 0);
    CHECK_EQ_INT(s_nc.out_n, 0);
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, ""), 0);
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, "   "), 0);
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, "\x01\x02\t\n"), 0); /* only controls */
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, NULL), 0);
    CHECK_EQ_INT(chatinput_submit(NULL, true, "hi"), 0);
    CHECK_EQ_INT(s_nc.out_n, 0);

    /* control characters cleaned out */
    playing();
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, "a\x01" "b\tc\x1b[d\n"), 1);
    sent_text(t);
    for (i = 0; t[i]; i++)
        CHECK_EQ_INT((unsigned char)t[i] >= 32 && (unsigned char)t[i] < 127, 1);
    CHECK_EQ_INT(strcmp(t, "ABC[D") == 0 || strcmp(t, "ABCD") == 0, 1);
    CHECK_EQ_INT(strchr(t, '\x1b') == NULL && strchr(t, '\n') == NULL, 1);

    /* capped at NET_CHAT_MAX */
    playing();
    for (i = 0; i < 299; i++)
        big[i] = (char)('a' + i % 26);
    big[299] = '\0';
    CHECK_EQ_INT(chatinput_submit(&s_nc, true, big), 1);
    sent_text(t);
    CHECK_EQ_INT((int)strlen(t), NET_CHAT_MAX);
    CHECK_EQ_INT(strncmp(t, "ABCDEFGHIJ", 10), 0);
}

void test_chatinput(void)
{
    can_open();
    sends();
}
