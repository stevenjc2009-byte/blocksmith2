#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "craft.h"
#include "item.h"
#include "mine.h"
#include "recipe.h"
#include "sign.h"
#include "test.h"
#include "tool.h"

/* Row 7-10: signs. The block's ids and faces, the words kept for each sign
 * (found by place, let go when rubbed out or broken, SIGN_MAX at most),
 * what a typed text becomes on the board (capitals, the font's letters
 * only, SIGN_LINES lines of SIGN_LINE_MAX), and the recipe. */

static Signs s_ss;
static Sign s_one;

#define EAST 1.5707963f /* a yaw looking along +x (camera.h: 0 looks along -z) */

static int line_is(const Sign *s, int i, const char *want)
{
    return strcmp(s->line[i], want) == 0;
}

/* Four ids after every older block, turned like a chest, solid, the board
 * on the front only; an axe is the tool for it and it drops itself. */
static void test_sign_ids(void)
{
    int k;

    CHECK_EQ_INT(BLOCK_SIGN, BLOCK_RAIL_END + 1); /* saved ids: only ever at the end */
    CHECK_EQ_INT(BLOCK_SIGN_NORTH, BLOCK_SIGN + 3);
    CHECK_EQ_INT(BLOCK_COUNT >= BLOCK_SIGN + 4, 1); /* shp-: more may come after */
    CHECK_EQ_INT(BLOCK_COUNT <= ITEM_FIRST, 1); /* items start at ITEM_FIRST */
    for (k = 0; k < 4; k++) {
        int b = BLOCK_SIGN + k, f, board = 0;

        CHECK_EQ_INT(block_is_sign(b), 1);
        CHECK_EQ_INT(block_solid(b) && block_opaque(b), 1);
        CHECK_EQ_INT(block_unturned(b), BLOCK_SIGN);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_SIGN);
        CHECK_EQ_INT(tool_wants(b), TOOL_AXE);
        CHECK_EQ_INT(mine_time(b) > 0.0f, 1);
        for (f = 0; f < FACE_COUNT; f++) {
            int t = block_face_tile(b, f);

            CHECK_EQ_INT(t == TILE_SIGN || t == TILE_PLANKS, 1);
            board += t == TILE_SIGN;
            if (t == TILE_SIGN)
                CHECK_EQ_INT(f, block_sign_face(b));
        }
        CHECK_EQ_INT(board, 1); /* one board, on the front */
    }
    CHECK_EQ_INT(block_sign_face(BLOCK_SIGN), FACE_POS_X);
    CHECK_EQ_INT(block_sign_face(BLOCK_SIGN_SOUTH), FACE_POS_Z);
    CHECK_EQ_INT(block_sign_face(BLOCK_SIGN_WEST), FACE_NEG_X);
    CHECK_EQ_INT(block_sign_face(BLOCK_SIGN_NORTH), FACE_NEG_Z);
    CHECK_EQ_INT(block_sign_face(BLOCK_CHEST), -1);
    CHECK_EQ_INT(block_is_sign(BLOCK_RAIL_END) || block_is_sign(BLOCK_COUNT), 0);
    /* Put down looking east, its board faces back west, at the player. */
    CHECK_EQ_INT(block_sign_face(block_turned(BLOCK_SIGN, EAST)), FACE_NEG_X);
    CHECK_EQ_INT(block_sign_face(block_turned(BLOCK_SIGN, 0.0f)), FACE_POS_Z); /* looking north */
}

/* Six planks over a stick, at a crafting table: three signs. */
static void test_sign_recipe(void)
{
#define PL BLOCK_PLANKS
#define NO BLOCK_AIR
    static const int k_sign[CRAFT_CELLS] = { PL, PL, PL, PL, PL, PL, NO, ITEM_STICK, NO };
    static const int k_not[CRAFT_CELLS] = { PL, PL, PL, PL, PL, PL, NO, NO, NO };
    const Recipe *r = recipe_match(k_sign);

    CHECK_EQ_INT(r != NULL && r->out == BLOCK_SIGN && r->n == 3, 1);
    CHECK_EQ_INT(r == recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 1), 1); /* just before row 6-07's 16 upgrades, still last */
    r = recipe_match(k_not);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_SIGN, 1); /* no stick: no sign */
#undef PL
#undef NO
}

/* Found by place; made on the first words, let go when rubbed out. */
static void test_sign_store(void)
{
    int i;

    sign_init(&s_ss);
    CHECK_EQ_INT(sign_used(&s_ss), 0);
    CHECK_EQ_INT(sign_at(&s_ss, 1, 2, 3) == NULL, 1);
    CHECK_EQ_INT(sign_write(&s_ss, 1, 2, 3, "hello"), 1);
    CHECK_EQ_INT(sign_used(&s_ss), 1);
    CHECK_EQ_INT(sign_at(&s_ss, 1, 2, 3) != NULL, 1);
    CHECK_EQ_INT(sign_at(&s_ss, 1, 2, 4) == NULL, 1);
    CHECK_EQ_INT(line_is(sign_at(&s_ss, 1, 2, 3), 0, "HELLO"), 1);
    /* Written again: the same Sign, new words. */
    CHECK_EQ_INT(sign_write(&s_ss, 1, 2, 3, "bye"), 1);
    CHECK_EQ_INT(sign_used(&s_ss), 1);
    CHECK_EQ_INT(line_is(sign_at(&s_ss, 1, 2, 3), 0, "BYE"), 1);
    /* Rubbed out (only spaces and what the font lacks): let go. */
    CHECK_EQ_INT(sign_write(&s_ss, 1, 2, 3, "  !?\n "), 1);
    CHECK_EQ_INT(sign_at(&s_ss, 1, 2, 3) == NULL, 1);
    CHECK_EQ_INT(sign_used(&s_ss), 0);
    /* Blank words on a sign with none: nothing made. */
    CHECK_EQ_INT(sign_write(&s_ss, 5, 5, 5, ""), 1);
    CHECK_EQ_INT(sign_used(&s_ss), 0);
    /* SIGN_MAX of them, then no more; blank still fine; the old ones kept. */
    for (i = 0; i < SIGN_MAX; i++)
        CHECK_EQ_INT(sign_write(&s_ss, i, 70, -i, "A"), 1);
    CHECK_EQ_INT(sign_used(&s_ss), SIGN_MAX);
    CHECK_EQ_INT(sign_write(&s_ss, 999, 70, 0, "B"), 0);
    CHECK_EQ_INT(sign_at(&s_ss, 999, 70, 0) == NULL, 1);
    CHECK_EQ_INT(sign_write(&s_ss, 999, 70, 0, ""), 1);
    CHECK_EQ_INT(sign_write(&s_ss, 7, 70, -7, "C"), 1); /* one that has a Sign can change */
    CHECK_EQ_INT(line_is(sign_at(&s_ss, 7, 70, -7), 0, "C"), 1);
    /* One let go makes room. */
    sign_free(sign_at(&s_ss, 3, 70, -3));
    CHECK_EQ_INT(sign_used(&s_ss), SIGN_MAX - 1);
    CHECK_EQ_INT(sign_write(&s_ss, 999, 70, 0, "B"), 1);
    CHECK_EQ_INT(line_is(sign_at(&s_ss, 999, 70, 0), 0, "B"), 1);
}

/* A sign broken (or a new one put down) lets its words go; anything else
 * leaves them. */
static void test_sign_broke(void)
{
    sign_init(&s_ss);
    sign_write(&s_ss, 4, 64, 4, "keep");
    sign_write(&s_ss, 5, 64, 4, "go");
    sign_broke(&s_ss, 4, 64, 4, BLOCK_STONE); /* not a sign there */
    CHECK_EQ_INT(sign_at(&s_ss, 4, 64, 4) != NULL, 1);
    sign_broke(&s_ss, 5, 64, 4, BLOCK_SIGN_WEST);
    CHECK_EQ_INT(sign_at(&s_ss, 5, 64, 4) == NULL, 1);
    CHECK_EQ_INT(sign_at(&s_ss, 4, 64, 4) != NULL, 1); /* only that one */
    CHECK_EQ_INT(sign_used(&s_ss), 1);
    sign_broke(&s_ss, 9, 64, 9, BLOCK_SIGN); /* a sign with no words: nothing */
    CHECK_EQ_INT(sign_used(&s_ss), 1);
    sign_broke(&s_ss, 4, 64, 4, BLOCK_SIGN_NORTH);
    CHECK_EQ_INT(sign_used(&s_ss), 0);
}

/* What typed text becomes. */
static void test_sign_text_rules(void)
{
    char out[SIGN_TEXT_SIZE];
    int i;

    sign_set_text(&s_one, "Hi there");
    CHECK_EQ_INT(line_is(&s_one, 0, "HI THERE"), 1);
    for (i = 1; i < SIGN_LINES; i++)
        CHECK_EQ_INT(line_is(&s_one, i, ""), 1);
    /* Only the font's letters; runs of spaces made one, ends trimmed. */
    sign_set_text(&s_one, "  a!b,  c-9?  ");
    CHECK_EQ_INT(line_is(&s_one, 0, "AB C-9"), 1);
    sign_set_text(&s_one, "\xc3\xa9t\xc3\xa9"); /* "ete" with accents: the accents go */
    CHECK_EQ_INT(line_is(&s_one, 0, "T"), 1);
    /* '\n' starts a line, blank lines kept between. */
    sign_set_text(&s_one, "one\n\nthree\nfour");
    CHECK_EQ_INT(line_is(&s_one, 0, "ONE") && line_is(&s_one, 1, "") && line_is(&s_one, 2, "THREE") &&
                     line_is(&s_one, 3, "FOUR"),
                 1);
    /* Past SIGN_LINES lines: lost. */
    sign_set_text(&s_one, "a\nb\nc\nd\ne\nf");
    CHECK_EQ_INT(line_is(&s_one, 3, "D"), 1);
    /* Exactly SIGN_LINE_MAX fits; one more goes to the next line. */
    sign_set_text(&s_one, "ABCDEFGHIJKL");
    CHECK_EQ_INT(line_is(&s_one, 0, "ABCDEFGHIJKL") && line_is(&s_one, 1, ""), 1);
    sign_set_text(&s_one, "ABCDEFGHIJKLM");
    CHECK_EQ_INT(line_is(&s_one, 0, "ABCDEFGHIJKL") && line_is(&s_one, 1, "M"), 1);
    /* Too long: on at the last space that fits. */
    sign_set_text(&s_one, "welcome to my house");
    CHECK_EQ_INT(line_is(&s_one, 0, "WELCOME TO") && line_is(&s_one, 1, "MY HOUSE"), 1);
    sign_set_text(&s_one, "a bcdefghijklmnop q");
    CHECK_EQ_INT(line_is(&s_one, 0, "A") && line_is(&s_one, 1, "BCDEFGHIJKLM") &&
                     line_is(&s_one, 2, "NOP Q"),
                 1);
    /* A wrapped line still counts against SIGN_LINES. */
    sign_set_text(&s_one, "aaaa bbbb cccc dddd eeee ffff gggg hhhh iiii jjjj\nlast");
    CHECK_EQ_INT(line_is(&s_one, 0, "AAAA BBBB") && line_is(&s_one, 3, "GGGG HHHH"), 1);
    /* Every line no longer than SIGN_LINE_MAX, whatever comes in. */
    {
        char big[400];

        for (i = 0; i < (int)sizeof big - 1; i++)
            big[i] = (char)("ab cdefghijklmnopqrstuvwxyz\n0123-"[i % 33]);
        big[sizeof big - 1] = '\0';
        sign_set_text(&s_one, big);
        for (i = 0; i < SIGN_LINES; i++) {
            int k, n = (int)strlen(s_one.line[i]);

            CHECK_EQ_INT(n <= SIGN_LINE_MAX, 1);
            for (k = 0; k < n; k++)
                CHECK_EQ_INT(sign_char_ok(s_one.line[i][k]), 1);
        }
    }
    CHECK_EQ_INT(sign_char_ok('A') && sign_char_ok('Z') && sign_char_ok('0') && sign_char_ok('9') &&
                     sign_char_ok('-') && sign_char_ok(' '),
                 1);
    CHECK_EQ_INT(sign_char_ok('a') || sign_char_ok('!') || sign_char_ok('\n') || sign_char_ok('\0'), 0);
    /* Back to one text for the keyboard: '\n' between, blank ends left off. */
    sign_set_text(&s_one, "one\n\nthree");
    sign_text(&s_one, out);
    CHECK_EQ_INT(strcmp(out, "ONE\n\nTHREE"), 0);
    sign_set_text(&s_one, "");
    sign_text(&s_one, out);
    CHECK_EQ_INT(strcmp(out, ""), 0);
    CHECK_EQ_INT(sign_blank(&s_one), 1);
    sign_set_text(&s_one, "ABCDEFGHIJKL\nABCDEFGHIJKL\nABCDEFGHIJKL\nABCDEFGHIJKL");
    sign_text(&s_one, out); /* the longest fits */
    CHECK_EQ_INT((int)strlen(out), SIGN_TEXT_SIZE - 1);
    CHECK_EQ_INT(sign_blank(&s_one), 0);
    /* Its own text read back gives the same lines. */
    {
        Sign again;

        sign_set_text(&s_one, "x\ny z\n\nw");
        sign_text(&s_one, out);
        sign_set_text(&again, out);
        for (i = 0; i < SIGN_LINES; i++)
            CHECK_EQ_INT(strcmp(again.line[i], s_one.line[i]), 0);
    }
}

void test_sign(void)
{
    test_sign_ids();
    test_sign_recipe();
    test_sign_store();
    test_sign_broke();
    test_sign_text_rules();
}
