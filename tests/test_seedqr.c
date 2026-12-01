#include <string.h>

#include "framebuffer.h"
#include "fps.h"
#include "newworld.h"
#include "seed.h"
#include "seedqr.h"
#include "settings.h"
#include "test.h"

/* Row 9-13: the seed code's text and its rules, the two buttons and the
 * code screen (read back off the bottom screen's own picture). */

#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_before[BW * BH * 3];
static uint8_t s_grey[BW * BH];

/* seedqr_parse() on a whole C string; 1 if it took it. *seed starts as
 * 0xDEADBEEF and stays so when refused. */
static int parses(const char *text, uint32_t *seed)
{
    *seed = 0xDEADBEEFu;
    return seedqr_parse(text, strlen(text), seed);
}

static void test_payload(void)
{
    char p[SEEDQR_PAYLOAD_SIZE];

    seedqr_payload(0u, p);
    CHECK_EQ_INT(strcmp(p, "BS2SEED:0"), 0);
    seedqr_payload(2026u, p);
    CHECK_EQ_INT(strcmp(p, "BS2SEED:2026"), 0);
    seedqr_payload(0xFFFFFFFFu, p); /* -1 as int32_t */
    CHECK_EQ_INT(strcmp(p, "BS2SEED:-1"), 0);
    seedqr_payload(0x80000000u, p);
    CHECK_EQ_INT(strcmp(p, "BS2SEED:-2147483648"), 0);
    seedqr_payload(0x7FFFFFFFu, p);
    CHECK_EQ_INT(strcmp(p, "BS2SEED:2147483647"), 0);
    CHECK_EQ_INT((int)strlen(p) < SEEDQR_PAYLOAD_SIZE, 1);
}

static void test_parse(void)
{
    static const char *const bad[] = {
        "", "BS2SEED:", "BS2SEED:-", "BS2SEED:2147483648", "BS2SEED:-2147483649",
        "BS2SEED:99999999999", "BS2SEED:12345678901", "bs2seed:1", "BS2SEED: 1", "BS2SEED:1 ",
        "BS2SEED:+1", "BS2SEED:007", "BS2SEED:-0", "BS2SEED:12x", "BS2SEED:1.5", "XBS2SEED:1",
        "BS2SEED", "BS2SEE:1", "HTTP://EXAMPLE.COM", "WIFI:S:home;T:WPA;P:pass;;", "12345",
        "BS2SEED:--1", "BS2SEED:0x10", "BS2SEED:\n1",
    };
    uint32_t seed;
    int i;

    CHECK_EQ_INT(parses("BS2SEED:0", &seed), 1);
    CHECK_EQ_INT((int)seed, 0);
    CHECK_EQ_INT(parses("BS2SEED:-1", &seed), 1);
    CHECK_EQ_INT(seed == 0xFFFFFFFFu, 1);
    CHECK_EQ_INT(parses("BS2SEED:2147483647", &seed), 1);
    CHECK_EQ_INT(seed == 0x7FFFFFFFu, 1);
    CHECK_EQ_INT(parses("BS2SEED:-2147483648", &seed), 1);
    CHECK_EQ_INT(seed == 0x80000000u, 1);
    CHECK_EQ_INT(parses("BS2SEED:10", &seed), 1);
    CHECK_EQ_INT((int)seed, 10);
    for (i = 0; i < (int)(sizeof bad / sizeof bad[0]); i++) {
        CHECK_EQ_INT(parses(bad[i], &seed), 0);
        CHECK_EQ_INT(seed == 0xDEADBEEFu, 1); /* a refusal leaves the seed alone */
    }
    /* the length counts, not an end: "BS2SEED:123" cut to 10 bytes is 12 */
    seed = 0;
    CHECK_EQ_INT(seedqr_parse("BS2SEED:123", 10, &seed), 1);
    CHECK_EQ_INT((int)seed, 12);
    CHECK_EQ_INT(seedqr_parse("BS2SEED:1\0", 10, &seed), 0); /* an end byte inside it */
    CHECK_EQ_INT(seedqr_parse("BS2SEED:1", 8, &seed), 0);
}

/* Every seed's text parses back to the same seed: edges, then many. */
static void test_seed_round_trip(void)
{
    char p[SEEDQR_PAYLOAD_SIZE];
    uint32_t got;
    int i, ok = 0;

    for (i = 0; i < 5000; i++) {
        uint32_t seed = i < 4 ? (i == 0 ? 0u : i == 1 ? 0x80000000u : i == 2 ? 0x7FFFFFFFu : 0xFFFFFFFFu)
                              : seed_random((uint64_t)i * 7919u);

        seedqr_payload(seed, p);
        got = ~seed;
        ok += seedqr_parse(p, strlen(p), &got) && got == seed;
    }
    CHECK_EQ_INT(ok, 5000);
    /* the seed typed in (seed.h) and the code agree: "-5" is the code's -5 */
    seed_from_text("-5", &got);
    seedqr_payload(got, p);
    CHECK_EQ_INT(strcmp(p, "BS2SEED:-5"), 0);
}

static void test_buttons(void)
{
    CHECK_EQ_INT(seedqr_show_button_at(SEEDQR_SHOW_X, SEEDQR_SHOW_Y), 1);
    CHECK_EQ_INT(seedqr_show_button_at(SEEDQR_SHOW_X + SEEDQR_SHOW_W - 1, SEEDQR_SHOW_Y + SEEDQR_SHOW_H - 1), 1);
    CHECK_EQ_INT(seedqr_show_button_at(SEEDQR_SHOW_X - 1, SEEDQR_SHOW_Y), 0);
    CHECK_EQ_INT(seedqr_show_button_at(SEEDQR_SHOW_X, SEEDQR_SHOW_Y + SEEDQR_SHOW_H), 0);
    CHECK_EQ_INT(seedqr_show_button_at(-1, -1), 0);
    CHECK_EQ_INT(seedqr_scan_button_at(SEEDQR_SCAN_X, SEEDQR_SCAN_Y), 1);
    CHECK_EQ_INT(seedqr_scan_button_at(SEEDQR_SCAN_X + SEEDQR_SCAN_W - 1, SEEDQR_SCAN_Y + SEEDQR_SCAN_H - 1), 1);
    CHECK_EQ_INT(seedqr_scan_button_at(SEEDQR_SCAN_X + SEEDQR_SCAN_W, SEEDQR_SCAN_Y), 0);
    CHECK_EQ_INT(seedqr_scan_button_at(SEEDQR_SCAN_X, SEEDQR_SCAN_Y - 1), 0);
    CHECK_EQ_INT(seedqr_scan_button_at(-1, -1), 0);
    /* not on each other's, nor on the new-world screen's BACK or the list's rows */
    CHECK_EQ_INT(seedqr_scan_button_at(SEEDQR_SHOW_X, SEEDQR_SHOW_Y), 0);
    CHECK_EQ_INT(seedqr_show_button_at(SEEDQR_SCAN_X, SEEDQR_SCAN_Y), 0);
    CHECK_EQ_INT(SEEDQR_SHOW_Y + SEEDQR_SHOW_H <= 34, 1);  /* WORLDLIST_ROW_Y */
    CHECK_EQ_INT(SEEDQR_SCAN_Y >= 4 + 24, 1);              /* under NEWWORLD_BACK */
    CHECK_EQ_INT(SEEDQR_SCAN_Y + SEEDQR_SCAN_H <= 78, 1);  /* above the seed's line */
    CHECK_EQ_INT(SEEDQR_SCAN_X + SEEDQR_SCAN_W <= BW, 1);
}

/* How many pixels differ between two pictures inside / outside a box. */
static int changed(int x0, int y0, int w, int h, int inside)
{
    int x, y, n = 0;

    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            int in = x >= x0 && x < x0 + w && y >= y0 && y < y0 + h;
            const unsigned char *a = &s_pic[(x * BH + (BH - 1 - y)) * 3];
            const unsigned char *b = &s_before[(x * BH + (BH - 1 - y)) * 3];

            if (in == inside && memcmp(a, b, 3) != 0)
                n++;
        }
    return n;
}

static void test_button_draw(void)
{
    fb_fill_bgr8(s_pic, BW * BH, 10, 20, 30);
    memcpy(s_before, s_pic, sizeof s_pic);
    seedqr_show_button_draw_bgr8(s_pic, BW, BH);
    CHECK_EQ_INT(changed(SEEDQR_SHOW_X, SEEDQR_SHOW_Y, SEEDQR_SHOW_W, SEEDQR_SHOW_H, 0), 0);
    CHECK_EQ_INT(changed(SEEDQR_SHOW_X, SEEDQR_SHOW_Y, SEEDQR_SHOW_W, SEEDQR_SHOW_H, 1) >
                     SEEDQR_SHOW_W * SEEDQR_SHOW_H / 2,
                 1);
    memcpy(s_pic, s_before, sizeof s_pic);
    seedqr_scan_button_draw_bgr8(s_pic, BW, BH);
    CHECK_EQ_INT(changed(SEEDQR_SCAN_X, SEEDQR_SCAN_Y, SEEDQR_SCAN_W, SEEDQR_SCAN_H, 0), 0);
    CHECK_EQ_INT(changed(SEEDQR_SCAN_X, SEEDQR_SCAN_Y, SEEDQR_SCAN_W, SEEDQR_SCAN_H, 1) >
                     SEEDQR_SCAN_W * SEEDQR_SCAN_H / 2,
                 1);
}

/* The code screen as the player's phone sees it: the bottom screen's
 * picture as grey, read by quirc. */
static SeedQrRead read_screen(uint32_t seed, uint32_t *got, int *gold_rows)
{
    int x, y;

    seedqr_draw_bgr8(s_pic, BW, BH, seed);
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

            s_grey[y * BW + x] = (uint8_t)((p[0] + p[1] + p[2]) / 3);
        }
    *gold_rows = 0; /* rows under the code with gold text pixels */
    for (y = SEEDQR_TEXT_Y; y < BH; y++)
        for (x = 0; x < BW; x++) {
            const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

            if (p[2] == SETTINGS_GOLD_R && p[1] == SETTINGS_GOLD_G && p[0] == SETTINGS_GOLD_B) {
                (*gold_rows)++;
                break;
            }
        }
    return seedqr_read_gray(s_grey, BW, BH, got);
}

static void test_screen(void)
{
    static const uint32_t seeds[] = { 0u, 1u, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 2026u, 77u };
    uint32_t got;
    int i, gold, ok = 0, n = 0;

    for (i = 0; i < (int)(sizeof seeds / sizeof seeds[0]); i++, n++)
        ok += read_screen(seeds[i], &got, &gold) == SEEDQR_SEED && got == seeds[i] && gold >= 8;
    for (i = 0; i < 60; i++, n++) {
        uint32_t seed = seed_random((uint64_t)i * 31337u + 3u);

        ok += read_screen(seed, &got, &gold) == SEEDQR_SEED && got == seed && gold >= 8;
    }
    CHECK_EQ_INT(ok, n);
    seedqr_read_end();
}

/* The "B  BACK" hint shows on the code screen with the FPS box drawn over it
 * (SHOW FPS on): the box once hid it at the top left. */
static int back_pixels(void)
{
    int x, y, n = 0;

    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

            n += p[0] == NEWWORLD_GREY && p[1] == NEWWORLD_GREY && p[2] == NEWWORLD_GREY;
        }
    return n;
}

static void test_back_hint(void)
{
    int before;

    seedqr_draw_bgr8(s_pic, BW, BH, 2026u);
    before = back_pixels();
    fps_draw_bgr8(s_pic, BW, BH, 30);
    CHECK_EQ_INT(before > 20, 1);
    CHECK_EQ_INT(back_pixels(), before);
}

void test_seedqr(void)
{
    test_payload();
    test_parse();
    test_seed_round_trip();
    test_buttons();
    test_button_draw();
    test_screen();
    test_back_hint();
}
