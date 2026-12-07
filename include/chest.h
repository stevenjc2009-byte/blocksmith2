#ifndef CHEST_H
#define CHEST_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "box.h"
#include "hotbar.h"
#include "saveui.h"

/* A chest's screen (roadmap row 5-09), on the bottom screen in the bag's
 * place. Pure C, so the PC tests run it.
 *
 * L on a chest in a survival world opens it (use_open_chest(), use.h):
 * its 27 slots (box.h) show where the bag's do, on a wooden panel, with
 * CHEST over them and a CLOSE button. BAG shows the bag there instead,
 * and again the chest. Stacks move as in the bag (bag_touch()): a tap
 * holds a slot (the chest's, the bag's or the hotbar's), a second tap
 * moves its stack there, and the held slot stays held while BAG switches
 * between them, so a stack goes from the chest to the bag that way. UI-4
 * (invsort.h): on a chest's or barrel's screen SORT sorts the slots shown;
 * with a slot held it reads MOVE and moves that stack across.
 *
 * It shuts on CLOSE, CRAFT, L again, dying, the chest going, or the
 * player walking more than CHEST_REACH blocks away (chest_gone()). A chest
 * shut empty lets its Box go (box.h).
 *
 * A furnace's screen is this one too (oven set: furnace_ui.h), its three
 * slots shown instead of a chest's 27, under FURNACE. Moves into or out of
 * them go only as furnace_slot_ok() (furnace.h) lets them: no other slot's
 * move happens.
 *
 * sto-: two chests side by side are one double chest (chest_join(),
 * chest_pair.h): each half keeps its own Box, so saves are as before and
 * breaking one half drops only its own; the screen shows the half with
 * the lower place (x, then z) first and the other behind MORE (BACK goes
 * back), so either half opens the same view. A barrel's screen (barrel
 * set) is a chest's under BARREL; an enchanting table's (table set) holds
 * one tool, its offers drawn and tapped by enchant_ui.h. */

#define CHEST_REACH 8.0f /* blocks from the player's middle to the chest's */
#define CHEST_NONE (-1)
/* A held slot: 0 .. BOX_SLOTS - 1 the chest's, BOX_SLOTS .. 2 * BOX_SLOTS - 1
 * a double chest's other half's (sto-), CHEST_HOTBAR + k the hotbar's slot
 * k, CHEST_BAG + s the bag's slot s; or CHEST_NONE. */
#define CHEST_HOTBAR (2 * BOX_SLOTS)
#define CHEST_BAG (2 * BOX_SLOTS + HOTBAR_SLOTS)

/* CLOSE, at the right in the gap between the hearts and the slots, under
 * SAVE; CHEST (or BAG) at the left. */
#define CHEST_CLOSE_X 238 /* where SAVE was before row 7-04: this screen keeps its place */
#define CHEST_CLOSE_W 76
#define CHEST_CLOSE_Y 63
#define CHEST_CLOSE_H 20
#define CHEST_LABEL_X 10
#define CHEST_LABEL_Y 66
#define CHEST_MORE_X 154 /* sto-: MORE (BACK) for a double chest's other half */
#define CHEST_MORE_W 78
#define CHEST_MORE_Y CHEST_CLOSE_Y
#define CHEST_MORE_H CHEST_CLOSE_H
#define CHEST_WOOD_R 120 /* the chest's panel */
#define CHEST_WOOD_G 82
#define CHEST_WOOD_B 44

typedef struct {
    bool open;
    bool bag_view; /* the bag shown in the chest's place (BAG) */
    bool oven;     /* a furnace's screen (set after chest_open()), not a chest's */
    int held;      /* CHEST_NONE, or a slot (above) */
    int x, y, z;   /* the chest open (a double chest's lower half) */
    bool barrel;   /* sto-: a barrel's screen (set after chest_open()) */
    bool table;    /* sto-: an enchanting table's (enchant_ui.h) */
    bool anvil;    /* PLAY-9: an anvil's (anvil_ui.h) */
    bool brew;     /* PLAY-8: a brewing stand's (brew_ui.h) */
    bool twin;     /* sto-: a double chest: its other half at (tx, ty, tz) */
    int tx, ty, tz;
    int page;      /* sto-: 0 the half at (x, y, z) shown, 1 the other */
    int taken;     /* sto-: things taken out of a furnace, for experience (xp.h);
                    * kept by chest_close() and chest_open(), the caller zeroes it */
    int other;     /* BUILD-6: BLOCK_HOPPER's or BLOCK_DROPPER's screen (set after chest_open()), else 0 */
} Chest;

/* Shut, nothing held. */
void chest_init(Chest *c);

/* Open the chest at (x, y, z), its Box made if it had none: false (still
 * shut) if BOX_MAX chests hold something already. */
bool chest_open(Chest *c, Boxes *bs, int x, int y, int z);

/* Shut it (if open), letting its Box (both, a double chest's) go if it
 * holds nothing. */
void chest_close(Chest *c, Boxes *bs);

/* Should the open chest shut: the block at its place (block_there) no
 * longer a chest (a furnace, for a furnace's screen), or the player (feet at px, py, pz) more than CHEST_REACH
 * blocks from it? False when shut. */
bool chest_gone(const Chest *c, float px, float py, float pz, int block_there);

/* sto-: should the open double chest shut, its other half's place
 * (twin_there the block there) no longer a chest? False if not a double
 * chest. */
bool chest_twin_gone(const Chest *c, int twin_there);

/* mp-: is (x, y) on CLOSE? */
bool chest_close_hit(int x, int y);

/* A tap at (x, y) while open: BAG, CLOSE, MORE (BACK) for a double chest,
 * or a slot of the panel or the hotbar (or nowhere: let go). True if open
 * (every tap is its own then). */
bool chest_touch(Chest *c, Boxes *bs, Bag *bag, Hotbar *hb, int x, int y);

/* Draw it while open (w by h, as bag_draw_bgr8()): over the bag's tab
 * (lit while the bag shows), its label, CLOSE, and the chest's slots or the
 * bag's, with the held slot framed in gold. */
void chest_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs, const Bag *bag,
                     const uint32_t *atlas);

#endif
