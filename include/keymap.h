#ifndef KEYMAP_H
#define KEYMAP_H

#include <stdbool.h>
#include <stdint.h>

#include "save.h"

/* Row 7-03: which button does each action while playing. Ten actions
 * share twelve buttons (A B X Y L R, the D-pad's four, and ZL and ZR,
 * which only a New 3DS has: row 7-13); each action has
 * one, and a button has at most one action, so giving an action a button
 * another action had swaps the two: nothing is ever left without a button.
 * START (save and quit), SELECT (settings) and the Circle Pad, C-stick and
 * touch screen never move, so the settings can always be reached again.
 *
 * The game reads its keys through keymap_apply(): the buttons pressed, as
 * if each action's button were the one it has out of the box. So the rest
 * of the game keeps asking for KEY_R to break, and gets whichever button
 * breaks now. The menus (start screens, settings) read the buttons as they
 * are. Pure C, no 3DS calls, so the PC tests run it.
 *
 * Row 7-13: PREVIOUS SLOT and NEXT SLOT choose the hotbar slot left or
 * right of the chosen one (hotbar_keys(), hotbar.h); out of the box they
 * are ZL and ZR, so on an old 3DS they need a button given to them. */

enum {
    KEYMAP_LOOK_UP,
    KEYMAP_LOOK_DOWN,
    KEYMAP_LOOK_LEFT,
    KEYMAP_LOOK_RIGHT,
    KEYMAP_BREAK,
    KEYMAP_PLACE,
    KEYMAP_SNEAK,
    KEYMAP_CAMERA, /* row 7-08: first person, behind, in front */
    KEYMAP_SLOT_PREV, /* row 7-13 */
    KEYMAP_SLOT_NEXT,
    KEYMAP_ACTIONS = SAVE_KEY_ACTIONS
};

enum {
    KEYMAP_A,
    KEYMAP_B,
    KEYMAP_X,
    KEYMAP_Y,
    KEYMAP_L,
    KEYMAP_R,
    KEYMAP_DUP,
    KEYMAP_DDOWN,
    KEYMAP_DLEFT,
    KEYMAP_DRIGHT,
    KEYMAP_ZL, /* row 7-13: New 3DS only */
    KEYMAP_ZR,
    KEYMAP_BUTTONS = SAVE_KEY_BUTTONS
};

/* libctru's key bits (3ds/services/hid.h), the ones keymap moves;
 * controls.c checks they agree. */
#define KEYMAP_BIT_A (1u << 0)
#define KEYMAP_BIT_B (1u << 1)
#define KEYMAP_BIT_DRIGHT (1u << 4)
#define KEYMAP_BIT_DLEFT (1u << 5)
#define KEYMAP_BIT_DUP (1u << 6)
#define KEYMAP_BIT_DDOWN (1u << 7)
#define KEYMAP_BIT_R (1u << 8)
#define KEYMAP_BIT_L (1u << 9)
#define KEYMAP_BIT_X (1u << 10)
#define KEYMAP_BIT_Y (1u << 11)
#define KEYMAP_BIT_ZL (1u << 14)
#define KEYMAP_BIT_ZR (1u << 15)

typedef struct {
    uint8_t button[KEYMAP_ACTIONS]; /* each action's button, KEYMAP_A .. */
} KeyMap;

/* Out of the box: look X B Y A, break R, place L, sneak D-pad Down,
 * camera view D-pad Up, previous slot ZL, next slot ZR. */
void keymap_default(KeyMap *m);

/* Row 7-08: an older settings.dat knew only the first `known` actions.
 * Each action after those gets its own out-of-the-box button if no known
 * action has it, else the first button still free. The known ones must
 * already be valid buttons with no two the same. */
void keymap_settle(uint8_t button[KEYMAP_ACTIONS], int known);

/* The key bit of button b. */
uint32_t keymap_bit(int b);

/* The first of the twelve buttons in down (key bits), or -1 for none. */
int keymap_button_in(uint32_t down);

/* Give action a button b; the action that had b (if any) takes a's old
 * button. True if anything changed. */
bool keymap_assign(KeyMap *m, int a, int b);

/* raw key bits as the game reads them: the twelve buttons moved to where
 * each action had them out of the box, every other bit as it is. */
uint32_t keymap_apply(const KeyMap *m, uint32_t raw);

/* True if each of the KEYMAP_ACTIONS bytes is a button and no two match. */
bool keymap_valid(const uint8_t button[KEYMAP_ACTIONS]);

/* Names for the controls page: "LOOK UP", "D-PAD DOWN". */
const char *keymap_action_name(int a);
const char *keymap_button_name(int b);

#endif
