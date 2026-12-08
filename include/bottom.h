#ifndef BOTTOM_H
#define BOTTOM_H

#include "fps.h"
#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "box.h"
#include "chest.h"
#include "craft.h"
#include "gamemode.h"
#include "hotbar.h"
#include "maptab.h"
#include "picker.h"
#include "saveui.h"
#include "settings.h"
#include "survival.h"

/* The bottom screen while playing: what it shows and what a tap on it does
 * (moved out of main.c, 400-line rule, row 5-04). Pure C, no 3DS calls,
 * so the PC tests run it.
 *
 * With the settings screen open it shows that (settings.h). Else, once a
 * survival player is dead, the death screen (deathui.h). Else in photo
 * mode its how-to and boxes (photo.h, row 7-11). Else grass green
 * with the hotbar along its foot, the bag's tab (the block picker's in a
 * creative world, picker.h) and the bag while open, the hearts and food in
 * a survival world (hud.h), CRAFT and the crafting grid while open in a
 * survival world (craft.h, row 5-06; it and the bag are never open
 * together), a chest's screen while one is open (chest.h, row 5-09: it has
 * every tap but SAVE's and CRAFT's, which shuts it), SAVE and the save
 * message, and the MAP tab and the map while open (maptab.h, row 7-04: it shuts
 * the bag, the grid, the picker and a chest, and they shut it). The frame
 * counter is in the
 * top-left corner over all of them. */

typedef struct {
    Settings *settings;
    const GameRules *rules;
    Hotbar *hotbar;
    Bag *bag;
    Picker *picker;
    Survival *survival; /* sto-: an enchanting takes levels from it */
    const uint32_t *atlas; /* the block tiles (blocktex.h), for the slots */
    Craft *craft;          /* the crafting grid (survival) */
    Chest *chest;          /* the chest open (survival, row 5-09); NULL: none */
    Boxes *boxes;          /* what the world's chests hold */
    MapTab *map;           /* the MAP tab and the live map (row 7-04); NULL: none */
    bool online;           /* row 9-15: a server game: nothing saved, no SAVE button */
    /* mp-: on a server, does the chest open wait for its slots from it
     * (netbox_waiting())? Then it takes only CLOSE (and CRAFT shuts it):
     * a move made on what it showed before would be lost under them.
     * NULL: never (a game of one's own). */
    bool (*box_wait)(const Chest *ch);
    const struct ChatLog *chat; /* mp-: a server's chat (netchat.h), shown when nothing is open; NULL: none */
    const FpsStats *fps_stats;  /* PERF-1: the stats line under the counter (SHOW FPS); NULL: none */
    const float *daytime;       /* ITM-3: the time of day (sky.h), for a held clock; NULL: none */
} BottomParts;

typedef enum {
    BOTTOM_NONE,   /* nothing more for the caller to do */
    BOTTOM_SAVE,   /* SAVE was tapped */
    BOTTOM_RESPAWN, /* RESPAWN was tapped on the death screen */
    BOTTOM_CHAT    /* mp-: CHAT was tapped (a server game: the SAVE spot) */
} BottomTap;

/* Is the player dead: a survival world, health 0 (survival.h)? */
bool bottom_dead(const BottomParts *bp);

/* A tap at (x, y), the settings screen shut: on the death screen, RESPAWN
 * or nothing; else SAVE, or the picker (creative) or CRAFT, the crafting
 * grid and the bag (survival; CRAFT shuts the bag, BAG shuts the grid), or
 * a hotbar slot. */
BottomTap bottom_touch(const BottomParts *bp, int x, int y);

/* The touch screen this frame, the settings screen shut: down if the
 * finger touched it this frame (a tap, bottom_touch()), else held if it is
 * still down at (x, y) (a drag moving, craft_move()), else it let go (a
 * drag ending, craft_release()). Dead, any drag is dropped. FEAT-4: a
 * finger put down on the hotbar with nothing open over it (no bag, CRAFT,
 * chest, picker, tools or trade: those drag stacks from it) chooses each
 * slot it slides over (hotbar_slide()) until it lets go. */
BottomTap bottom_input(const BottomParts *bp, bool down, bool held, int x, int y);

/* Draw the screen (w by h; main.c passes the framebuffer's sizes swapped),
 * the save message msg, fps_shown frames a second in the corner. */
void bottom_draw_bgr8(unsigned char *buf, int w, int h, const BottomParts *bp, SaveUiMessage msg,
                      int fps_shown);

#endif
