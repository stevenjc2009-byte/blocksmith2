#include <string.h>

#include "block.h"
#include "dim.h"
#include "dim_banner.h"
#include "dim_story.h"
#include "font.h"
#include "test.h"
#include "test_dim1.h"
#include "under_link.h"
#include "break.h"
#include "use.h"

/* DIM-12: the story loop. Each dimension's key is found in an earlier one,
 * so from home every row is reached by a chain of keys; each arrival tells
 * the player what to look for there, and breaking a key block where it
 * belongs shows its clue. */

#define W 400
#define H 240

static unsigned char s_buf[W * H * 3];

/* Every row after home: its key opens it alone, its key is found in an
 * earlier row (so the chain from home reaches it), and its clue is words
 * the font draws. */
static void chain(void)
{
    int d, i;

    CHECK_EQ_INT(dim_info(DIM_HOME)->key_from, -1);
    for (d = 1; d < DIM_COUNT; d++) {
        const DimInfo *r = dim_info(d);

        CHECK_EQ_INT(dim_of_key(r->key), d);
        CHECK_EQ_INT(r->key_from >= 0 && r->key_from < d, 1);
        CHECK_EQ_INT(r->clue != NULL && strlen(r->clue) > 0 && strlen(r->clue) < DIM_BANNER_CLUE_TEXT, 1);
        for (i = 0; r->clue != NULL && r->clue[i]; i++)
            if (r->clue[i] != ' ' && font_glyph_index(r->clue[i]) < 0)
                CHECK_EQ_INT(r->clue[i], ' ');
    }
}

static void next(void)
{
    bool none[DIM_COUNT], all[DIM_COUNT];
    int d;

    for (d = 0; d < DIM_COUNT; d++) {
        none[d] = d == DIM_HOME;
        all[d] = true;
    }
    CHECK_EQ_INT(dim_story_next(DIM_HOME, none), DIM_UNDER); /* the first step: obsidian, at home */
    for (d = 0; d < DIM_COUNT; d++)
        CHECK_EQ_INT(dim_story_next(d, all), -1); /* all reached: nothing left to find */
    for (d = 1; d < DIM_COUNT; d++) { /* each row is next where its key lies, until reached */
        int k = dim_info(d)->key_from;

        CHECK_EQ_INT(dim_story_key(k, dim_info(d)->key), d);
        if (k + 1 < DIM_COUNT)
            CHECK_EQ_INT(dim_story_key((k + 1) % DIM_COUNT, dim_info(d)->key), -1); /* not elsewhere */
    }
    CHECK_EQ_INT(dim_story_key(DIM_HOME, BLOCK_OBSIDIAN), DIM_UNDER);
    CHECK_EQ_INT(dim_story_key(DIM_UNDER, BLOCK_OBSIDIAN), -1);
    CHECK_EQ_INT(dim_story_key(DIM_HOME, BLOCK_STONE), -1);
}

static int white(void)
{
    int i, n = 0;

    for (i = 0; i < W * H * 3; i += 3)
        n += s_buf[i] == 255 && s_buf[i + 1] == 255 && s_buf[i + 2] == 255;
    return n;
}

/* Home reached by a respawn, the underworld not yet: the name, then the
 * clue, then nothing; the underworld reached: the name alone. */
static void arrive(void)
{
    DimBanner b;
    bool none[DIM_COUNT], all[DIM_COUNT];
    int d, i, words;

    for (d = 0; d < DIM_COUNT; d++) {
        none[d] = d == DIM_HOME;
        all[d] = true;
    }
    dim_banner_init(&b);
    b.seen = DIM_UNDER;
    CHECK_EQ_INT(dim_banner_see(&b, DIM_HOME), 1);
    dim_story_arrive(&b, DIM_HOME, none);
    CHECK_EQ_INT(b.clue, DIM_UNDER);
    for (i = 0; i < DIM_BANNER_FRAMES; i++)
        dim_banner_tick(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 1); /* the name gone, the clue on */
    memset(s_buf, 0, sizeof s_buf);
    dim_banner_draw_bgr8(s_buf, W, H, &b);
    words = white();
    CHECK_EQ_INT(words > 0, 1);
    for (i = 0; i < DIM_BANNER_CLUE_FRAMES; i++)
        dim_banner_tick(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
    memset(s_buf, 0, sizeof s_buf);
    dim_banner_draw_bgr8(s_buf, W, H, &b);
    CHECK_EQ_INT(white(), 0);

    dim_banner_init(&b);
    b.seen = DIM_UNDER;
    dim_banner_see(&b, DIM_HOME);
    dim_story_arrive(&b, DIM_HOME, all);
    for (i = 0; i < DIM_BANNER_FRAMES; i++)
        dim_banner_tick(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 0); /* nothing left to find */

    dim_banner_clue(&b, DIM_UNDER); /* a clue waiting, then off through a rift: */
    CHECK_EQ_INT(dim_banner_see(&b, DIM_UNDER), 1);
    CHECK_EQ_INT(b.clue, -1); /* the last place's clue is dropped */
    for (i = 0; i < DIM_BANNER_FRAMES; i++)
        dim_banner_tick(&b);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
}

/* Obsidian broken at home before the underworld is reached: its clue at
 * once; after, or below, nothing. */
static void broke(void)
{
    DimBanner b;
    bool none[DIM_COUNT], all[DIM_COUNT];
    int d;

    for (d = 0; d < DIM_COUNT; d++) {
        none[d] = d == DIM_HOME;
        all[d] = true;
    }
    dim_banner_init(&b);
    dim_story_broke(&b, DIM_HOME, BLOCK_OBSIDIAN, none);
    CHECK_EQ_INT(dim_banner_on(&b) && b.clue == DIM_UNDER, 1);
    dim_banner_init(&b);
    dim_story_broke(&b, DIM_HOME, BLOCK_OBSIDIAN, all);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
    dim_story_broke(&b, DIM_UNDER, BLOCK_OBSIDIAN, none);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
    dim_story_broke(&b, DIM_HOME, BLOCK_STONE, none);
    CHECK_EQ_INT(dim_banner_on(&b), 0);
}

static World s_w;
static Dropped s_d;
static Survival s_s;
static Hotbar s_hb;
static GameRules s_r;

/* The game's way: obsidian mined at home in survival, the underworld never
 * reached (under_reset()): the live banner shows its clue. */
static void mined(void)
{
    HandBroke br;
    bool reached[DIM_COUNT];

    test_world_cleared(&s_w);
    under_reset();
    dim_story_reached(reached);
    CHECK_EQ_INT(reached[DIM_HOME] && !reached[DIM_UNDER], 1);
    dropped_init(&s_d);
    survival_init(&s_s, 11.0f);
    hotbar_init(&s_hb);
    s_r.mode = GAMEMODE_SURVIVAL;
    world_set(&s_w, 3, 10, 3, BLOCK_OBSIDIAN);
    dim_banner_init(dim_banner_live());
    memset(&br, 0, sizeof br);
    CHECK_EQ_INT(break_cell(&s_w, 3, 10, 3, &br), 1);
    use_mined(&s_d, &s_w, &s_r, &s_s, &s_hb, &br, BLOCK_AIR);
    CHECK_EQ_INT(dim_banner_on(dim_banner_live()) && dim_banner_live()->clue == DIM_UNDER, 1);
    dim_banner_init(dim_banner_live());
}

void test_dim_story(void)
{
    mined();
    chain();
    next();
    arrive();
    broke();
}
