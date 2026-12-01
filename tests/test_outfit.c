#include <string.h>

#include "blocktex.h"
#include "font.h"
#include "outfit.h"
#include "save.h"
#include "settings.h"
#include "skin.h"
#include "test.h"

/* Row 7-09: the look's choices (outfit.h) and what each paints into the
 * three skin tiles (skin.h): every choice of a colour changes all of its
 * own texels and nothing else, the parts' texels never overlap, and each
 * hair style changes the head's hair and nothing else. */

#define TILES 3
#define TEXELS (TILES * BLOCKTEX_TILE * BLOCKTEX_TILE)

static const int k_colour_parts[] = { OUTFIT_SKIN,     OUTFIT_HAIR,     OUTFIT_EYES,
                                      OUTFIT_SHIRT,    OUTFIT_TROUSERS, OUTFIT_SHOES };
#define COLOUR_PARTS ((int)(sizeof k_colour_parts / sizeof k_colour_parts[0]))

/* The three tiles of look, texel by texel, into out. */
static void paint(const SkinLook *look, uint32_t out[TEXELS])
{
    int t, x, y, i = 0;

    for (t = 0; t < TILES; t++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                out[i++] = skin_texel(look, TILE_SKIN_HEAD + t, x, y);
}

static int at(int tile, int x, int y)
{
    return (tile - TILE_SKIN_HEAD) * BLOCKTEX_TILE * BLOCKTEX_TILE + y * BLOCKTEX_TILE + x;
}

/* choice with part set to c, painted. */
static void paint_choice(const uint8_t base[OUTFIT_PARTS], int part, int c, uint32_t out[TEXELS])
{
    uint8_t ch[OUTFIT_PARTS];
    SkinLook look;

    memcpy(ch, base, sizeof ch);
    ch[part] = (uint8_t)c;
    outfit_look(ch, &look);
    paint(&look, out);
}

/* region: the texels some choice of part changes from base's. */
static int region_of(const uint8_t base[OUTFIT_PARTS], int part, unsigned char region[TEXELS])
{
    static uint32_t ref[TEXELS], got[TEXELS];
    int c, i, n = 0;

    memset(region, 0, TEXELS);
    paint_choice(base, part, base[part], ref);
    for (c = 0; c < outfit_count(part); c++) {
        paint_choice(base, part, c, got);
        for (i = 0; i < TEXELS; i++)
            region[i] |= got[i] != ref[i];
    }
    for (i = 0; i < TEXELS; i++)
        n += region[i];
    return n;
}

static void test_lists(void)
{
    uint8_t ch[OUTFIT_PARTS];
    SkinLook look;
    int p, a, b, dup = 0, words = 0;

    CHECK_EQ_INT(OUTFIT_PARTS, SAVE_OUTFIT_PARTS);
    CHECK_EQ_INT(outfit_count(OUTFIT_SKIN) >= 6, 1);
    CHECK_EQ_INT(outfit_count(OUTFIT_HAIR) >= 6, 1);
    CHECK_EQ_INT(outfit_count(OUTFIT_STYLE), SKIN_STYLES);
    CHECK_EQ_INT(SKIN_STYLES >= 4, 1);
    CHECK_EQ_INT(outfit_count(OUTFIT_EYES) >= 4, 1);
    CHECK_EQ_INT(outfit_count(OUTFIT_SHIRT) >= 6, 1);
    CHECK_EQ_INT(outfit_count(OUTFIT_TROUSERS) >= 6, 1);
    CHECK_EQ_INT(outfit_count(OUTFIT_SHOES) >= 4, 1);
    CHECK_EQ_INT(outfit_count(-1) == 0 && outfit_count(OUTFIT_PARTS) == 0, 1);
    for (p = 0; p < OUTFIT_PARTS; p++)
        CHECK_EQ_INT(outfit_count(p) <= 255, 1);
    /* Out of the box: exactly row 7-08's look. */
    outfit_default(ch);
    CHECK_EQ_INT(outfit_valid(ch), 1);
    outfit_look(ch, &look);
    CHECK_EQ_INT(look.skin == skin_default.skin && look.hair == skin_default.hair &&
                     look.eyes == skin_default.eyes && look.shirt == skin_default.shirt &&
                     look.trousers == skin_default.trousers && look.shoes == skin_default.shoes,
                 1);
    CHECK_EQ_INT(look.style, SKIN_STYLE_SHORT);
    CHECK_EQ_INT(skin_default.style, SKIN_STYLE_SHORT);
    /* Every colour in a list is its own. */
    for (p = 0; p < COLOUR_PARTS; p++) {
        int part = k_colour_parts[p];

        for (a = 0; a < outfit_count(part); a++)
            for (b = a + 1; b < outfit_count(part); b++) {
                uint8_t x[OUTFIT_PARTS], y[OUTFIT_PARTS];

                outfit_default(x);
                outfit_default(y);
                x[part] = (uint8_t)a;
                y[part] = (uint8_t)b;
                dup += outfit_colour(x, part) == outfit_colour(y, part);
            }
    }
    CHECK_EQ_INT(dup, 0);
    /* Names: every part's fits before the arrow box; every style's in the choice's room. */
    for (p = 0; p < OUTFIT_PARTS; p++)
        words += outfit_part_name(p)[0] != '\0' &&
                 SETTINGS_LABEL_X + font_text_width(outfit_part_name(p), 2) <=
                     SETTINGS_OUTFIT_LESS_X;
    CHECK_EQ_INT(words, OUTFIT_PARTS);
    for (p = 0, words = 0; p < SKIN_STYLES; p++)
        words += outfit_style_name(p)[0] != '\0' &&
                 font_text_width(outfit_style_name(p), 1) <=
                     SETTINGS_OUTFIT_MORE_X - SETTINGS_OUTFIT_LESS_X - SETTINGS_OUTFIT_ARROW_W - 4;
    CHECK_EQ_INT(words, SKIN_STYLES);
    CHECK_EQ_INT(outfit_style_name(SKIN_STYLES)[0] == '\0' && outfit_style_name(-1)[0] == '\0', 1);
}

static void test_step_valid(void)
{
    uint8_t ch[OUTFIT_PARTS], was[OUTFIT_PARTS];
    SkinLook look;
    int p, n;

    for (p = 0; p < OUTFIT_PARTS; p++) {
        n = outfit_count(p);
        outfit_default(ch);
        ch[p] = 0;
        memcpy(was, ch, sizeof ch);
        outfit_step(ch, p, -1); /* round the bottom */
        CHECK_EQ_INT(ch[p], n - 1);
        outfit_step(ch, p, 1); /* round the top */
        CHECK_EQ_INT(ch[p], 0);
        outfit_step(ch, p, 2);
        CHECK_EQ_INT(ch[p], 2 % n);
        ch[p] = 0;
        CHECK_EQ_INT(memcmp(ch, was, sizeof ch), 0); /* no other part moved */
        ch[p] = (uint8_t)(n - 1);
        CHECK_EQ_INT(outfit_valid(ch), 1);
        ch[p] = (uint8_t)n;
        CHECK_EQ_INT(outfit_valid(ch), 0);
        outfit_step(ch, p, 1); /* out of range: back to the list's start */
        CHECK_EQ_INT(ch[p] < n, 1);
    }
    outfit_default(ch);
    outfit_step(ch, OUTFIT_PARTS, 1); /* no such part: nothing */
    outfit_step(ch, -1, 1);
    outfit_default(was);
    CHECK_EQ_INT(memcmp(ch, was, sizeof ch), 0);
    /* A choice out of range looks as the default's. */
    ch[OUTFIT_SHIRT] = 250;
    ch[OUTFIT_STYLE] = 250;
    outfit_look(ch, &look);
    CHECK_EQ_INT(look.shirt == skin_default.shirt && look.style == SKIN_STYLE_SHORT, 1);
}

/* Each colour choice changes every texel of its part, the parts never
 * share a texel, and only the eyes' whites belong to none. The sample
 * texels pin which part is which. */
static void test_colour_paint(void)
{
    static unsigned char region[COLOUR_PARTS][TEXELS];
    static uint32_t ref[TEXELS], got[TEXELS];
    static const struct { int part, tile, x, y; } sample[] = {
        { OUTFIT_HAIR, TILE_SKIN_HEAD, 3, 0 },      { OUTFIT_EYES, TILE_SKIN_HEAD, 2, 3 },
        { OUTFIT_SKIN, TILE_SKIN_HEAD, 1, 4 },      { OUTFIT_SKIN, TILE_SKIN_LIMBS, 2, 6 },
        { OUTFIT_SHIRT, TILE_SKIN_BODY, 4, 5 },     { OUTFIT_SHIRT, TILE_SKIN_LIMBS, 1, 1 },
        { OUTFIT_TROUSERS, TILE_SKIN_BODY, 4, 11 }, { OUTFIT_TROUSERS, TILE_SKIN_LIMBS, 9, 3 },
        { OUTFIT_SHOES, TILE_SKIN_LIMBS, 9, 10 },   { OUTFIT_SKIN, TILE_SKIN_BODY, 3, 0 },
    };
    uint8_t base[OUTFIT_PARTS];
    int p, q, c, i, size[COLOUR_PARTS], overlap = 0, none = 0, whole = 0, empty = 0, wrong = 0;

    outfit_default(base);
    for (p = 0; p < COLOUR_PARTS; p++)
        size[p] = region_of(base, k_colour_parts[p], region[p]);
    for (p = 0; p < COLOUR_PARTS; p++) {
        int part = k_colour_parts[p];

        empty += size[p] == 0;
        paint_choice(base, part, base[part], ref);
        for (c = 0; c < outfit_count(part); c++) {
            int diff = 0;

            if (c == base[part])
                continue;
            paint_choice(base, part, c, got);
            for (i = 0; i < TEXELS; i++)
                diff += got[i] != ref[i];
            whole += diff != size[p]; /* all of the part's texels, every choice */
        }
        for (q = p + 1; q < COLOUR_PARTS; q++)
            for (i = 0; i < TEXELS; i++)
                overlap += region[p][i] && region[q][i];
    }
    for (i = 0; i < TEXELS; i++) {
        int any = 0;

        for (p = 0; p < COLOUR_PARTS; p++)
            any |= region[p][i];
        none += !any;
    }
    for (i = 0; i < (int)(sizeof sample / sizeof sample[0]); i++) {
        for (p = 0; k_colour_parts[p] != sample[i].part; p++)
            ;
        wrong += !region[p][at(sample[i].tile, sample[i].x, sample[i].y)];
    }
    CHECK_EQ_INT(empty, 0);
    CHECK_EQ_INT(whole, 0);
    CHECK_EQ_INT(overlap, 0);
    CHECK_EQ_INT(none, 2); /* the whites of the eyes */
    CHECK_EQ_INT(region[0][at(TILE_SKIN_HEAD, 1, 3)] || region[2][at(TILE_SKIN_HEAD, 6, 3)], 0);
    CHECK_EQ_INT(wrong, 0);
}

/* The hair styles: each its own head, the same body and limbs and face. */
static void test_styles(void)
{
    static uint32_t pic[SKIN_STYLES][TEXELS];
    static unsigned char hair[TEXELS];
    static const int face[][2] = { { 1, 3 }, { 2, 3 }, { 5, 3 }, { 6, 3 }, { 3, 4 },
                                   { 4, 4 }, { 2, 6 }, { 3, 6 }, { 4, 6 }, { 5, 6 } };
    uint8_t base[OUTFIT_PARTS];
    int st, o, i, same = 0, body = 0, feat = 0, hair_n[SKIN_STYLES], back = 0;
    int head_n = BLOCKTEX_TILE * BLOCKTEX_TILE;

    outfit_default(base);
    for (st = 0; st < SKIN_STYLES; st++) {
        paint_choice(base, OUTFIT_STYLE, st, pic[st]);
        base[OUTFIT_STYLE] = (uint8_t)st;
        hair_n[st] = region_of(base, OUTFIT_HAIR, hair);
        if (st == SKIN_STYLE_LONG)
            for (i = 0; i < 64; i++) /* the back: the head tile's bottom left */
                back += hair[at(TILE_SKIN_HEAD, i % 8, 8 + i / 8)];
        if (st == SKIN_STYLE_FRINGE)
            CHECK_EQ_INT(hair[at(TILE_SKIN_HEAD, 3, 2)], 1); /* over the brow */
        if (st == SKIN_STYLE_BUZZ)
            CHECK_EQ_INT(hair[at(TILE_SKIN_HEAD, 3, 1)], 0); /* short as can be */
        base[OUTFIT_STYLE] = 0;
    }
    for (st = 0; st < SKIN_STYLES; st++) {
        for (o = st + 1; o < SKIN_STYLES; o++)
            same += memcmp(pic[st], pic[o], head_n * sizeof(uint32_t)) == 0;
        body += memcmp(pic[st] + head_n, pic[0] + head_n, 2 * head_n * sizeof(uint32_t)) != 0;
        for (i = 0; i < (int)(sizeof face / sizeof face[0]); i++)
            feat += pic[st][at(TILE_SKIN_HEAD, face[i][0], face[i][1])] !=
                    pic[0][at(TILE_SKIN_HEAD, face[i][0], face[i][1])];
    }
    CHECK_EQ_INT(same, 0);
    CHECK_EQ_INT(body, 0);
    CHECK_EQ_INT(feat, 0);
    CHECK_EQ_INT(hair_n[SKIN_STYLE_BALD], 0);
    CHECK_EQ_INT(back, 64);
    CHECK_EQ_INT(hair_n[SKIN_STYLE_LONG] > hair_n[SKIN_STYLE_SHORT], 1);
    CHECK_EQ_INT(hair_n[SKIN_STYLE_FRINGE] > hair_n[SKIN_STYLE_SHORT], 1);
    CHECK_EQ_INT(hair_n[SKIN_STYLE_BUZZ] > 0 && hair_n[SKIN_STYLE_BUZZ] < hair_n[SKIN_STYLE_SHORT],
                 1);
    /* SHORT is row 7-08's head; a style out of range draws as SHORT. */
    {
        static uint32_t odd[TEXELS];
        SkinLook look = skin_default;

        paint(&skin_default, odd);
        CHECK_EQ_INT(memcmp(odd, pic[SKIN_STYLE_SHORT], sizeof odd), 0);
        look.style = 99;
        paint(&look, odd);
        CHECK_EQ_INT(memcmp(odd, pic[SKIN_STYLE_SHORT], sizeof odd), 0);
    }
}

void test_outfit(void)
{
    test_lists();
    test_step_valid();
    test_colour_paint();
    test_styles();
}
