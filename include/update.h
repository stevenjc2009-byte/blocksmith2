#ifndef UPDATE_H
#define UPDATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "update_ver.h"

/* Row 7-14 (kickoff T-9): the update button inside the game. SELECT on
 * the start screens (the world list or the new-world screen) opens the
 * update screen on the bottom screen; it asks GitHub for the game's latest
 * release (UPD_RELEASE_URL) at once and says what it found:
 *   "UP TO DATE V0.1.0"         the latest is not newer than the game
 *   "UPDATE V0.2.0 FOUND"       newer, with a .cia: A INSTALL, B NOT NOW
 *   "NO UPDATE FOUND"           no release yet (404), or no .cia in it
 *   "CHECK FAILED"              no connection, another HTTP error, a bad
 *                               reply (cut short, not JSON, no tag)
 * Only A on "UPDATE ... FOUND" installs: the .cia is streamed into the
 * 3DS's own installer (update_net.h) with a percent and a bar, then
 * "INSTALLED" / "RESTART THE GAME" with only START (quit) left (as the
 * .cia: "START OPENS THE NEW ONE", START restarts into it), or
 * "INSTALL FAILED" and the game as it was. No world is open on the start
 * screens, so every world is already saved when an install starts.
 *
 * This file is the part with no 3DS calls (the PC tests run it): reading
 * the reply, the screen's states and words, and the progress maths. The
 * network and the installer are in update_net.c, the screen's loop in
 * update_screen.c, its drawing in update_draw.c. */

#define UPD_RELEASE_URL "https://api.github.com/repos/stevenjc2009-byte/blocksmith2/releases/latest"
#define UPD_URL_MAX 1024 /* the longest .cia link (or redirect) kept */

/* What a check found. */
typedef enum {
    UPD_RESULT_NEWER,  /* a newer release with a .cia */
    UPD_RESULT_SAME,   /* the latest is the game's version, or older */
    UPD_RESULT_NONE,   /* no release yet: HTTP 404 */
    UPD_RESULT_NO_CIA, /* a newer release with no .cia in it */
    UPD_RESULT_NO_NET, /* no reply at all (HTTP status 0) */
    UPD_RESULT_HTTP,   /* any status but 200 and 404 */
    UPD_RESULT_BAD     /* 200, but cut short, not JSON, or no tag that reads */
} UpdResult;

typedef struct {
    UpdResult result;
    int status;             /* the HTTP status, 0 for none */
    UpdVersion found;       /* the release's version (NEWER, SAME, NO_CIA) */
    char url[UPD_URL_MAX];  /* the .cia's link (NEWER), else "" */
} UpdCheck;

/* Read a reply: HTTP status (0: none came) and its body, n bytes, against
 * the game's version. */
void upd_check_reply(UpdCheck *out, int status, const char *body, size_t n,
                     const UpdVersion *game);

/* Is status a redirect to follow (301, 302, 303, 307, 308)? */
bool upd_is_redirect(int status);

/* The update screen's states. */
typedef enum {
    UPD_CHECKING,       /* asking GitHub */
    UPD_UP_TO_DATE,     /* SAME */
    UPD_NO_UPDATE,      /* NONE or NO_CIA */
    UPD_CHECK_FAILED,   /* NO_NET, HTTP or BAD */
    UPD_FOUND,          /* NEWER: waiting for A (install) or B (not now) */
    UPD_INSTALLING,     /* streaming the .cia into the installer */
    UPD_INSTALL_FAILED, /* the install was cancelled: the game as it was */
    UPD_INSTALLED       /* the new version is in: only START (quit) */
} UpdState;

typedef struct {
    UpdState state;
    UpdVersion game;   /* the running game's version */
    UpdCheck check;    /* what the check found, once it has */
    uint32_t done;     /* bytes of the .cia installed so far */
    uint32_t total;    /* its size, 0 if not known */
    bool can_restart;  /* run as the .cia: START on INSTALLED restarts into the new one */
} Update;

/* The keys the screen takes (and the buttons that stand for them). */
typedef enum { UPD_KEY_NONE, UPD_KEY_A, UPD_KEY_B, UPD_KEY_START } UpdKey;

/* What the screen's loop does after a key. */
typedef enum {
    UPD_ACT_NONE,    /* nothing */
    UPD_ACT_INSTALL, /* start the install of u->check.url */
    UPD_ACT_CLOSE,   /* back to the start screen */
    UPD_ACT_QUIT     /* quit the game */
} UpdAction;

/* The screen opened: CHECKING, for a game of version game. */
void upd_open(Update *u, const UpdVersion *game);

/* The check is done: only in CHECKING, which goes to the state its result
 * says; ignored in any other state. */
void upd_checked(Update *u, const UpdCheck *c);

/* A key: A in FOUND is the only way to an install (state INSTALLING,
 * nothing done yet, UPD_ACT_INSTALL). B closes from FOUND (NOT NOW),
 * UP_TO_DATE, NO_UPDATE, CHECK_FAILED and INSTALL_FAILED. START quits from
 * any state but INSTALLING (never mid-install). Anything else: nothing. */
UpdAction upd_key(Update *u, UpdKey k);

/* While INSTALLING: done of total bytes are in (ignored otherwise). */
void upd_progress(Update *u, uint32_t done, uint32_t total);

/* The install ended: INSTALLED if ok, else INSTALL_FAILED (only from
 * INSTALLING). */
void upd_installed(Update *u, bool ok);

/* Percent done, 0 .. 100: 0 with total 0, 100 once done reaches total. */
int upd_percent(uint32_t done, uint32_t total);

/* Pixels of a width-pixel bar filled for done of total, 0 .. width. */
int upd_bar_fill(uint32_t done, uint32_t total, int width);

/* The screen's words for u's state: line (the big line, "UP TO DATE
 * V0.1.0" ...) and detail (the grey line under it, "" for none), each into
 * n bytes. */
void upd_line(const Update *u, char *out, size_t n);
void upd_detail(const Update *u, char *out, size_t n);

/* The buttons shown in u's state, NULL for none: left (blue: "A  INSTALL",
 * "START  QUIT") and right (grey: "B  NOT NOW", "B  BACK"). */
const char *upd_left_button(const Update *u);
const char *upd_right_button(const Update *u);

/* The key the button at bottom-screen point (x, y) stands for in u's
 * state, UPD_KEY_NONE if none is shown there. The buttons stand where the
 * world list's "A  OPEN" and "X  NEW" do (worldlist.h). */
UpdKey upd_button_at(const Update *u, int x, int y);

#endif
