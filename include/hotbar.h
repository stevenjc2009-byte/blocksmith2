#ifndef HOTBAR_H
#define HOTBAR_H

#include <stdbool.h>
#include <stdint.h>

/* The hotbar (roadmap row 1-10): nine block slots in a row along the
 * bottom of the bottom screen (kickoff SC-2). Tapping a slot chooses it
 * (C-5); L places the chosen slot's block. Pure C, no 3DS calls, so the PC
 * tests can run it.
 *
 * Bottom-screen points are as the touch screen reports them: x 0..319 from
 * the left, y 0..239 from the top. */

#define HOTBAR_SLOTS 9
#define HOTBAR_PITCH 34 /* each slot's width and height, its frame included */
#define HOTBAR_ICON 32  /* a 16-pixel block tile drawn at twice the size */
#define HOTBAR_X0 ((320 - HOTBAR_SLOTS * HOTBAR_PITCH) / 2) /* 7: centred */
#define HOTBAR_Y0 (240 - HOTBAR_PITCH - 6)                  /* 200 */

/* Row 5-05: a slot holds a stack of up to STACK_MAX of one block or item.
 * Its count is 0 for an empty slot (BLOCK_AIR), else 1 .. STACK_MAX; it is
 * drawn small in the slot's bottom right when more than 1. A creative
 * world's slots hold 1 each (nothing is used up there). */
#define STACK_MAX 64
#define HOTBAR_WEAR_W 26 /* a tool's wear bar, from (x0 + 4, y0 + 27) of its slot (row 5-08) */

typedef struct {
    int block[HOTBAR_SLOTS]; /* BLOCK_AIR: an empty slot */
    int count[HOTBAR_SLOTS]; /* how many (row 5-05) */
    int chosen;              /* 0 .. HOTBAR_SLOTS - 1 */
} Hotbar;

/* Grass, dirt, stone, a torch (row 3-03) and sand (row 4-01) in the first
 * five slots, one of each, the rest empty, the first slot chosen. */
void hotbar_init(Hotbar *hb);

/* The hotbar a saved world kept: its slots' blocks and chosen slot (checked
 * by save.c), one of each (playsave.c then sets the counts). Water in a
 * slot is taken out (row 4-01: it cannot be held).
 * A world saved before torches came (row 3-03) gets one in its first empty
 * slot, so every world can have them, and then the same for sand (row
 * 4-01); a hotbar that already holds one, or has no empty slot, is kept as
 * it was. */
void hotbar_load(Hotbar *hb, const uint16_t blocks[HOTBAR_SLOTS], int chosen);

/* The hotbar a world saved with its bag kept (row 5-02, world.dat version
 * 5 on): as it was, water taken out, nothing added (a torch or sand moved
 * into the bag stays there). */
void hotbar_set(Hotbar *hb, const uint16_t blocks[HOTBAR_SLOTS], int chosen);

/* The slot under bottom-screen point (x, y), or -1 if none. */
int hotbar_slot_at(int x, int y);

/* A tap at (x, y): chooses the slot there, if any. True if it hit one. */
bool hotbar_tap(Hotbar *hb, int x, int y);

/* FEAT-4: a finger put down on the hotbar and slid along it chooses the
 * slot it is over, while it is no higher than HOTBAR_SLIDE_UP over the
 * slots' top (a thumb drifts). True if the chosen slot changed. */
#define HOTBAR_SLIDE_UP 20
bool hotbar_slide(Hotbar *hb, int x, int y);

/* Row 7-13: the keys pressed this frame as the game reads them
 * (keymap_apply()): PREVIOUS SLOT (KEYMAP_BIT_ZL) chooses the slot left of
 * the chosen one, NEXT SLOT (KEYMAP_BIT_ZR) the one right of it, round
 * from one end to the other; both at once, neither. True if the chosen
 * slot changed. */
bool hotbar_keys(Hotbar *hb, uint32_t down);

/* The chosen slot's block (BLOCK_AIR if that slot is empty). */
int hotbar_block(const Hotbar *hb);

/* Take one from the chosen slot's stack (row 5-05: placed or eaten in a
 * survival world); the last one taken empties it. Nothing for an empty
 * slot. */
void hotbar_take(Hotbar *hb);

/* Draw the hotbar into the bottom screen's picture: BGR8, w x h seen
 * (320 x 240), kept the way fb_put_bgr8() describes. atlas is the block
 * picture from blocktex_build(). Each slot has a dark frame round its
 * block's side tile (an empty slot is plain grey inside); the chosen slot
 * gets a white frame 2 pixels thick round it. Nothing outside the slots and
 * that white frame is touched. */
void hotbar_draw_bgr8(unsigned char *buf, int w, int h, const Hotbar *hb, const uint32_t *atlas);

/* One slot as the hotbar draws them, HOTBAR_PITCH across from (x0, y0):
 * its dark frame and block (row 5-02: the bag's slots too). */
void hotbar_slot_draw_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int block,
                           const uint32_t *atlas);

/* A stack's count over the slot at (x0, y0), as hotbar_slot_draw_bgr8()
 * draws it (row 5-05): white digits at scale 1 with a dark edge all round
 * and a shadow, in the slot's bottom right. Nothing for a count of 1 or less. */
void hotbar_count_draw_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int count);

/* What a slot at (x0, y0) holding count of id shows over its picture (row
 * 5-08): for a tool (tool.h), whose count is its uses left, a wear bar
 * along the slot's bottom once it has been used, HOTBAR_WEAR_W across and
 * 4 pixels high, black with a bar 2 pixels high over its top half as long
 * as the share of uses left, green when new through yellow to red, and
 * for an upgraded tool (row 6-07) its level as pips in the top left, 5
 * pixels square from (3, 3): one cyan for +1, two gold for +2; for
 * anything else hotbar_count_draw_bgr8(). sto-: an enchanted tool
 * (enchant.h) also has a violet mark, HOTBAR_GLINT pixels square at
 * (HOTBAR_GLINT_X, 3), its middle pixel white. */
#define HOTBAR_GLINT 5
#define HOTBAR_GLINT_X 26
#define HOTBAR_GLINT_R 200
#define HOTBAR_GLINT_G 90
#define HOTBAR_GLINT_B 255
void hotbar_stack_draw_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int id, int count);
/* MECH-3: a tool with HOTBAR_FLASH_USES or fewer uses left blinks its wear bar
 * white, HOTBAR_FLASH_FRAMES frames on, as many off. The beat is the number of
 * hotbar_draw_bgr8 calls; hotbar_flash_set sets it (tests), hotbar_flash_on
 * says whether the white half is showing. */
#define HOTBAR_FLASH_USES 3
#define HOTBAR_FLASH_FRAMES 8
void hotbar_flash_set(int tick);
bool hotbar_flash_on(void);

#endif
