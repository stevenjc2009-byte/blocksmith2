#include "keymap.h"

/* Which button does each action (keymap.h). */

static const uint32_t BITS[KEYMAP_BUTTONS] = {
    KEYMAP_BIT_A,  KEYMAP_BIT_B,     KEYMAP_BIT_X,     KEYMAP_BIT_Y,     KEYMAP_BIT_L,
    KEYMAP_BIT_R,  KEYMAP_BIT_DUP,   KEYMAP_BIT_DDOWN, KEYMAP_BIT_DLEFT, KEYMAP_BIT_DRIGHT,
    KEYMAP_BIT_ZL, KEYMAP_BIT_ZR,
};
#define ALL_BITS                                                                              \
    (KEYMAP_BIT_A | KEYMAP_BIT_B | KEYMAP_BIT_X | KEYMAP_BIT_Y | KEYMAP_BIT_L | KEYMAP_BIT_R |  \
     KEYMAP_BIT_DUP | KEYMAP_BIT_DDOWN | KEYMAP_BIT_DLEFT | KEYMAP_BIT_DRIGHT |              \
     KEYMAP_BIT_ZL | KEYMAP_BIT_ZR)

static const uint8_t DEFAULTS[KEYMAP_ACTIONS] = {
    KEYMAP_X, KEYMAP_B, KEYMAP_Y, KEYMAP_A, KEYMAP_R, KEYMAP_L, KEYMAP_DDOWN, KEYMAP_DUP, KEYMAP_ZL,
    KEYMAP_ZR,
};

static const char *const ACTION_NAMES[KEYMAP_ACTIONS] = {
    "LOOK UP", "LOOK DOWN", "LOOK LEFT", "LOOK RIGHT", "BREAK OR HIT", "PLACE OR USE",
    "SNEAK OR EXIT", "CAMERA VIEW", "PREVIOUS SLOT", "NEXT SLOT",
};

static const char *const BUTTON_NAMES[KEYMAP_BUTTONS] = {
    "A", "B", "X", "Y", "L", "R", "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT", "ZL", "ZR",
};

void keymap_default(KeyMap *m)
{
    int a;

    for (a = 0; a < KEYMAP_ACTIONS; a++)
        m->button[a] = DEFAULTS[a];
}

void keymap_settle(uint8_t button[KEYMAP_ACTIONS], int known)
{
    unsigned used = 0;
    int a, b;

    for (a = 0; a < known && a < KEYMAP_ACTIONS; a++)
        if (button[a] < KEYMAP_BUTTONS) /* a bad one is left for keymap_valid */
            used |= 1u << button[a];
    for (; a < KEYMAP_ACTIONS; a++) {
        b = DEFAULTS[a];
        if (used & (1u << b))
            for (b = 0; b < KEYMAP_BUTTONS && (used & (1u << b)); b++)
                ;
        button[a] = (uint8_t)b;
        used |= 1u << b;
    }
}

uint32_t keymap_bit(int b)
{
    return b >= 0 && b < KEYMAP_BUTTONS ? BITS[b] : 0u;
}

int keymap_button_in(uint32_t down)
{
    int b;

    for (b = 0; b < KEYMAP_BUTTONS; b++)
        if (down & BITS[b])
            return b;
    return -1;
}

bool keymap_assign(KeyMap *m, int a, int b)
{
    int other;

    if (a < 0 || a >= KEYMAP_ACTIONS || b < 0 || b >= KEYMAP_BUTTONS || m->button[a] == b)
        return false;
    for (other = 0; other < KEYMAP_ACTIONS; other++)
        if (m->button[other] == b)
            m->button[other] = m->button[a];
    m->button[a] = (uint8_t)b;
    return true;
}

uint32_t keymap_apply(const KeyMap *m, uint32_t raw)
{
    uint32_t out = raw & ~ALL_BITS;
    int a;

    for (a = 0; a < KEYMAP_ACTIONS; a++)
        if (raw & keymap_bit(m->button[a]))
            out |= BITS[DEFAULTS[a]];
    return out;
}

bool keymap_valid(const uint8_t button[KEYMAP_ACTIONS])
{
    unsigned seen = 0;
    int a;

    for (a = 0; a < KEYMAP_ACTIONS; a++) {
        if (button[a] >= KEYMAP_BUTTONS || (seen & (1u << button[a])))
            return false;
        seen |= 1u << button[a];
    }
    return true;
}

const char *keymap_action_name(int a)
{
    return a >= 0 && a < KEYMAP_ACTIONS ? ACTION_NAMES[a] : "";
}

const char *keymap_button_name(int b)
{
    return b >= 0 && b < KEYMAP_BUTTONS ? BUTTON_NAMES[b] : "";
}
