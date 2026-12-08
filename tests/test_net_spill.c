#include <string.h>

#include "../source/game_net_spill.c" /* 3DS only in the game: run here on a NetClient alone */

#include "armor.h"
#include "test.h"
#include "test_mp.h"

/* hunt: dying on a server, what the player held AND wore goes to the
 * server's ground (game_net_spill()). The worn armor once went only to the
 * game's own drops, which a server's copy (game_net_mirror()) wipes the
 * next frame: lost. */

static NetClient s_nc;

NetClient *game_net_client(void)
{
    return &s_nc;
}

/* How many of id the drops in s_nc's outgoing bytes hold. */
static int sent(int id)
{
    int at = 0, n = 0;

    while (at + 2 <= s_nc.out_n) {
        int len = s_nc.out[at] | s_nc.out[at + 1] << 8;
        NetDrop d;

        if (net_get_drop(s_nc.out + at + 2, len, &d) && d.item == id)
            n += d.count;
        at += 2 + len;
    }
    return n;
}

void test_net_spill(void)
{
    static World world;
    static Hotbar hb;
    static Bag bag;
    static Craft craft;
    Player p;
    GameRules r;
    SurviveParts sp;
    Armor *a = armor_live();
    Armor was = *a;
    int k;

    memset(&sp, 0, sizeof sp);
    memset(&p, 0, sizeof p);
    memset(&hb, 0, sizeof hb);
    memset(&bag, 0, sizeof bag);
    memset(&craft, 0, sizeof craft);
    gamerules_new(&r);
    sp.world = &world, sp.player = &p, sp.hotbar = &hb, sp.bag = &bag, sp.craft = &craft, sp.rules = &r;
    p.x = 8.5f, p.y = 70.0f, p.z = 8.5f;
    hb.block[0] = BLOCK_DIRT, hb.count[0] = 7;
    for (k = 0; k < ARMOR_PLACES; k++)
        a->worn[k] = armor_item(0, k);
    memset(&s_nc, 0, sizeof s_nc);
    s_nc.phase = NETC_PLAYING;
    game_net_spill(&sp);
    CHECK_EQ_INT(sent(BLOCK_DIRT), 7); /* held */
    for (k = 0; k < ARMOR_PLACES; k++)
        CHECK_EQ_INT(sent(armor_item(0, k)), 1); /* worn: each piece once */
    /* kept by the death rule: nothing goes */
    memset(&s_nc, 0, sizeof s_nc);
    s_nc.phase = NETC_PLAYING;
    r.death = DEATH_KEEP_ITEMS;
    game_net_spill(&sp);
    CHECK_EQ_INT(s_nc.out_n, 0);
    *a = was;
}
