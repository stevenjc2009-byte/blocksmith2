#include <string.h>

#include "keymap.h"
#include "test.h"

/* Row 7-03: which button does each action (keymap.h). */

static void test_defaults(void)
{
    KeyMap m;
    int b;

    memset(&m, 0xEE, sizeof m);
    keymap_default(&m);
    CHECK_EQ_INT(m.button[KEYMAP_LOOK_UP], KEYMAP_X);
    CHECK_EQ_INT(m.button[KEYMAP_LOOK_DOWN], KEYMAP_B);
    CHECK_EQ_INT(m.button[KEYMAP_LOOK_LEFT], KEYMAP_Y);
    CHECK_EQ_INT(m.button[KEYMAP_LOOK_RIGHT], KEYMAP_A);
    CHECK_EQ_INT(m.button[KEYMAP_BREAK], KEYMAP_R);
    CHECK_EQ_INT(m.button[KEYMAP_PLACE], KEYMAP_L);
    CHECK_EQ_INT(m.button[KEYMAP_SNEAK], KEYMAP_DDOWN);
    CHECK_EQ_INT(m.button[KEYMAP_CAMERA], KEYMAP_DUP); /* row 7-08 */
    CHECK_EQ_INT(keymap_valid(m.button), 1);
    /* Out of the box nothing moves: every bit comes through as it is, but
     * D-pad Left and Right, which no action has (nothing in play reads
     * them; a remap can give them one). */
    for (b = 0; b < 32; b++) {
        uint32_t free = KEYMAP_BIT_DLEFT | KEYMAP_BIT_DRIGHT;

        CHECK_EQ_INT(keymap_apply(&m, 1u << b) == ((1u << b) & ~free), 1);
    }
    CHECK_EQ_INT(keymap_apply(&m, 0xFFFFFFFFu) ==
                     (0xFFFFFFFFu & ~(KEYMAP_BIT_DLEFT | KEYMAP_BIT_DRIGHT)), 1);
}

static void test_bits(void)
{
    static const uint32_t want[KEYMAP_BUTTONS] = {
        1u << 0, 1u << 1, 1u << 10, 1u << 11, 1u << 9, 1u << 8, 1u << 6, 1u << 7, 1u << 5, 1u << 4,
        1u << 14, 1u << 15,
    };
    uint32_t all = 0;
    int b;

    for (b = 0; b < KEYMAP_BUTTONS; b++) {
        CHECK_EQ_INT(keymap_bit(b) == want[b], 1);
        CHECK_EQ_INT(keymap_button_in(want[b]), b);
        CHECK_EQ_INT(keymap_button_in(want[b] | (1u << 3) | (1u << 2) | (1u << 20)), b);
        all |= want[b];
    }
    CHECK_EQ_INT(keymap_bit(-1) == 0 && keymap_bit(KEYMAP_BUTTONS) == 0, 1);
    /* START, SELECT, touch, the Circle Pad and C-stick are never buttons. */
    CHECK_EQ_INT(keymap_button_in(~all), -1);
    CHECK_EQ_INT(keymap_button_in(0), -1);
    /* Two at once: the first in KEYMAP_ order. */
    CHECK_EQ_INT(keymap_button_in(want[KEYMAP_DRIGHT] | want[KEYMAP_L]), KEYMAP_L);
    CHECK_EQ_INT(strcmp(keymap_button_name(KEYMAP_DRIGHT), "D-PAD RIGHT"), 0);
    CHECK_EQ_INT(strcmp(keymap_button_name(KEYMAP_Y), "Y"), 0);
    CHECK_EQ_INT(strcmp(keymap_button_name(KEYMAP_BUTTONS), ""), 0);
    CHECK_EQ_INT(strcmp(keymap_action_name(KEYMAP_SNEAK), "SNEAK OR EXIT"), 0);
    CHECK_EQ_INT(strcmp(keymap_action_name(KEYMAP_CAMERA), "CAMERA VIEW"), 0);
    CHECK_EQ_INT(strcmp(keymap_action_name(KEYMAP_LOOK_UP), "LOOK UP"), 0);
    CHECK_EQ_INT(strcmp(keymap_action_name(-1), ""), 0);
}

static void test_assign(void)
{
    KeyMap m, was;
    int a, b, n;

    keymap_default(&m);
    /* A free button: only that action moves. */
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_BREAK, KEYMAP_DLEFT), 1);
    CHECK_EQ_INT(m.button[KEYMAP_BREAK], KEYMAP_DLEFT);
    CHECK_EQ_INT(m.button[KEYMAP_CAMERA], KEYMAP_DUP);
    CHECK_EQ_INT(m.button[KEYMAP_PLACE], KEYMAP_L);
    /* A taken button: the two swap. */
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_PLACE, KEYMAP_A), 1);
    CHECK_EQ_INT(m.button[KEYMAP_PLACE] == KEYMAP_A && m.button[KEYMAP_LOOK_RIGHT] == KEYMAP_L, 1);
    /* Its own button, or out of range: nothing. */
    was = m;
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_PLACE, KEYMAP_A), 0);
    CHECK_EQ_INT(keymap_assign(&m, -1, KEYMAP_B) || keymap_assign(&m, KEYMAP_ACTIONS, KEYMAP_B),
                 0);
    CHECK_EQ_INT(keymap_assign(&m, KEYMAP_SNEAK, -1) ||
                     keymap_assign(&m, KEYMAP_SNEAK, KEYMAP_BUTTONS), 0);
    CHECK_EQ_INT(memcmp(&m, &was, sizeof m), 0);
    /* Every action to every button, from every start: always a whole map. */
    n = 0;
    for (a = 0; a < KEYMAP_ACTIONS; a++)
        for (b = 0; b < KEYMAP_BUTTONS; b++) {
            keymap_assign(&m, a, b);
            n += m.button[a] == b && keymap_valid(m.button);
        }
    CHECK_EQ_INT(n, KEYMAP_ACTIONS * KEYMAP_BUTTONS);
}

static void test_apply(void)
{
    KeyMap m;
    uint32_t start = 1u << 3, touch = 1u << 20;

    keymap_default(&m);
    keymap_assign(&m, KEYMAP_BREAK, KEYMAP_A);    /* look right takes R */
    keymap_assign(&m, KEYMAP_SNEAK, KEYMAP_DLEFT); /* D-pad Down now free */
    /* A breaks: it reads as R, the button break had. R looks right: as A. */
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_A) == KEYMAP_BIT_R, 1);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_R) == KEYMAP_BIT_A, 1);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_DLEFT) == KEYMAP_BIT_DDOWN, 1);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_DUP) == KEYMAP_BIT_DUP, 1); /* the camera view */
    /* A free button means nothing; others come through as they are. */
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_DDOWN), 0);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_DRIGHT), 0);
    CHECK_EQ_INT(keymap_apply(&m, start | touch) == (start | touch), 1);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_X | start) == (KEYMAP_BIT_X | start), 1);
    CHECK_EQ_INT(keymap_apply(&m, KEYMAP_BIT_A | KEYMAP_BIT_R | KEYMAP_BIT_DDOWN) ==
                     (KEYMAP_BIT_A | KEYMAP_BIT_R), 1);
}

static void test_valid(void)
{
    uint8_t k[KEYMAP_ACTIONS] = { 0, 1, 2, 3, 4, 5, 9, 8, 10, 11 };

    CHECK_EQ_INT(keymap_valid(k), 1);
    k[6] = KEYMAP_BUTTONS;
    CHECK_EQ_INT(keymap_valid(k), 0);
    k[6] = 255;
    CHECK_EQ_INT(keymap_valid(k), 0);
    k[6] = 0; /* two actions on A */
    CHECK_EQ_INT(keymap_valid(k), 0);
    k[6] = 6;
    CHECK_EQ_INT(keymap_valid(k), 1);
}

/* Row 7-08: a settings.dat from before the camera view knew 7 actions. */
static void test_settle(void)
{
    KeyMap m;
    uint8_t k[KEYMAP_ACTIONS];

    keymap_default(&m);
    memcpy(k, m.button, sizeof k);
    k[KEYMAP_CAMERA] = 0xEE;
    keymap_settle(k, KEYMAP_CAMERA); /* its own button, D-pad Up, free */
    CHECK_EQ_INT(memcmp(k, m.button, sizeof k), 0);
    k[KEYMAP_SNEAK] = KEYMAP_DUP; /* sneak was moved to D-pad Up */
    k[KEYMAP_CAMERA] = 0xEE;
    keymap_settle(k, KEYMAP_CAMERA); /* the first free: D-pad Down */
    CHECK_EQ_INT(k[KEYMAP_CAMERA], KEYMAP_DDOWN);
    CHECK_EQ_INT(keymap_valid(k), 1);
    k[KEYMAP_LOOK_UP] = KEYMAP_DLEFT; /* X free now, D-pad Down still free */
    k[KEYMAP_SNEAK] = KEYMAP_DDOWN;
    k[KEYMAP_LOOK_RIGHT] = KEYMAP_DUP; /* A free, and first */
    keymap_settle(k, KEYMAP_CAMERA);
    CHECK_EQ_INT(k[KEYMAP_CAMERA], KEYMAP_A);
    CHECK_EQ_INT(keymap_valid(k), 1);
    k[KEYMAP_BREAK] = 200; /* a bad button stays bad */
    keymap_settle(k, KEYMAP_CAMERA);
    CHECK_EQ_INT(keymap_valid(k), 0);
    keymap_settle(k, KEYMAP_ACTIONS); /* all known: nothing changes */
    CHECK_EQ_INT(k[KEYMAP_CAMERA], KEYMAP_A);
}

void test_keymap(void)
{
    test_settle();
    test_defaults();
    test_bits();
    test_assign();
    test_apply();
    test_valid();
}
