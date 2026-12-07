#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "netchat.h"
#include "srvbots.h"
#include "test.h"

/* mp-: a server's chat, who came and went, and its signs, in the game
 * (netchat.h): the lines kept, wrapped and aged; drawn on the bottom
 * screen when nothing is open; and against the real server, a bot's chat
 * and a sign it writes and rubs out reach the other. */

enum { A, B };

static ChatLog s_chat;     /* B's */
static Signs s_signs;      /* B's world's */
static int s_sign_events;  /* NETC_EV_SIGN to B */

static void on_event(int b, const NetEvent *ev)
{
    if (b != B)
        return;
    s_sign_events += ev->type == NETC_EV_SIGN;
    netchat_event(&s_chat, &g_bot[B].nc, ev, &s_signs);
}

/* Lines kept, named, wrapped, aged. */
static void lines(void)
{
    static NetClient nc;
    ChatLog c;
    int i;

    memset(&nc, 0, sizeof nc);
    strcpy(nc.remote[3].name, "Ann");
    netchat_init(&c);
    netchat_add(&c, &nc, 3, "hello there");
    CHECK_EQ_INT(c.n, 1);
    CHECK_EQ_INT(strcmp(c.line[0], "ANN: HELLO THERE"), 0);
    netchat_add(&c, &nc, NET_FROM_SERVER, "Bob joined");
    CHECK_EQ_INT(strcmp(c.line[1], "BOB JOINED"), 0);
    /* 63 letters: wrapped at a space, nothing past NETCHAT_COLS */
    netchat_add(&c, &nc, 3, "the quick brown fox jumps over the lazy dog and then it ran away");
    CHECK_EQ_INT(c.n, 4);
    for (i = 0; i < c.n; i++)
        CHECK_EQ_INT((int)strlen(c.line[i]) <= NETCHAT_COLS, 1);
    CHECK_EQ_INT(c.line[2][strlen(c.line[2]) - 1] != ' ' && strcmp(c.line[3], "THEN IT RAN AWAY") == 0, 1);
    for (i = 0; i < 5; i++)
        netchat_add(&c, &nc, NET_FROM_SERVER, i == 4 ? "last" : "more");
    CHECK_EQ_INT(c.n, NETCHAT_LINES); /* the oldest went */
    CHECK_EQ_INT(strcmp(c.line[NETCHAT_LINES - 1], "LAST"), 0);
    CHECK_EQ_INT(strcmp(c.line[0], "THEN IT RAN AWAY"), 0);
    netchat_step(&c, NETCHAT_SECS - 1.0f);
    netchat_add(&c, &nc, NET_FROM_SERVER, "new");
    netchat_step(&c, 2.0f); /* all but the new one are old */
    CHECK_EQ_INT(c.n, 1);
    CHECK_EQ_INT(strcmp(c.line[0], "NEW"), 0);
}

static unsigned char s_pic[320 * 240 * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static int white(int x, int y)
{
    const unsigned char *q = s_pic + (x * 240 + (239 - y)) * 3;

    return q[0] == 255 && q[1] == 255 && q[2] == 255;
}

/* White letters in the band over the hotbar, only while nothing is open. */
static int letters_drawn(const BottomParts *bp)
{
    int x, y, n = 0;

    bottom_draw_bgr8(s_pic, 320, 240, bp, SAVEUI_NONE, 0);
    for (y = NETCHAT_BOTTOM - NETCHAT_PITCH; y < NETCHAT_BOTTOM; y++)
        for (x = NETCHAT_X; x < NETCHAT_X + 40; x++)
            n += white(x, y);
    return n;
}

static void drawn(void)
{
    static Settings settings;
    static GameRules rules;
    static Hotbar hotbar;
    static Bag bag;
    static Picker picker;
    static Survival survival;
    static Craft craft;
    static Chest chest;
    static Boxes boxes;
    static NetClient nc;
    BottomParts bp;
    ChatLog c;

    settings_init(&settings);
    rules.mode = GAMEMODE_SURVIVAL;
    rules.death = DEATH_NORMAL;
    hotbar_init(&hotbar);
    bag_init(&bag);
    picker_init(&picker);
    survival_init(&survival, 64.0f);
    craft_init(&craft);
    chest_init(&chest);
    box_init(&boxes);
    memset(&nc, 0, sizeof nc);
    netchat_init(&c);
    netchat_add(&c, &nc, NET_FROM_SERVER, "HELLO");
    bp = (BottomParts){ &settings, &rules, &hotbar, &bag, &picker, &survival,
                        s_atlas, &craft, &chest, &boxes, NULL, true, NULL, NULL, NULL, NULL };
    CHECK_EQ_INT(letters_drawn(&bp), 0); /* offline: no chat */
    bp.chat = &c;
    CHECK_EQ_INT(letters_drawn(&bp) > 10, 1);
    bag.open = true; /* the bag over it: not drawn */
    CHECK_EQ_INT(letters_drawn(&bp), 0);
}

/* The real server: B is told A's chat and A's sign, and the sign rubbed out. */
static void served(void)
{
    int x, y, z, i;
    bool have = false;

    netchat_init(&s_chat);
    sign_init(&s_signs);
    s_sign_events = 0;
    g_bots_event = on_event;
    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(bots_connect(A, 0x7F000031u, "writer", 31), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000032u, "reader", 32), 1);
    x = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.x));
    y = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.y));
    z = (int)floorf(net_unfix(g_bot[A].nc.welcome.pos.z));
    bots_move(A, (float)x + 0.5f, (float)y, (float)z + 0.5f);
    bots_move(B, (float)x + 0.5f, (float)y, (float)z - 1.5f);
    bots_run(0.5);
    for (i = 0; i < s_chat.n; i++)
        have |= strcmp(s_chat.line[i], "WRITER JOINED") == 0 || strcmp(s_chat.line[i], "READER JOINED") == 0;
    CHECK_EQ_INT(have, 1); /* the server's own line, shown */
    netchat_init(&s_chat);
    netclient_chat(&g_bot[A].nc, "hi there");
    bots_run(0.3);
    CHECK_EQ_INT(s_chat.n, 1);
    CHECK_EQ_INT(strcmp(s_chat.line[0], "WRITER: HI THERE"), 0);

    netclient_edit(&g_bot[A].nc, x + 1, y, z + 2, BLOCK_SIGN, 0);
    bots_run(0.3);
    netclient_sign(&g_bot[A].nc, x + 1, y, z + 2, "keep out");
    bots_run(0.3);
    CHECK_EQ_INT(s_sign_events, 1);
    CHECK_EQ_INT(sign_at(&s_signs, x + 1, y, z + 2) != NULL, 1);
    netclient_sign(&g_bot[A].nc, x + 1, y, z + 2, ""); /* rubbed out */
    bots_run(0.3);
    CHECK_EQ_INT(s_sign_events, 2); /* was never sent: B kept the words */
    CHECK_EQ_INT(sign_at(&s_signs, x + 1, y, z + 2) == NULL, 1);
    g_bots_event = NULL;
    bots_server_stop();
}

void test_netchat(void)
{
    lines();
    drawn();
    served();
}
