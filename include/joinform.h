#ifndef JOINFORM_H
#define JOINFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "hostaddr.h"
#include "invite.h"
#include "net_msg.h"

/* Row 9-15: what the JOIN SERVER screen asks for, checked, and kept for
 * next time in SAVE_ROOT/join.dat (the lasting id, the name tag, the
 * code). Pure C. */

#define JOINFORM_TEXT HOSTADDR_TEXT /* room for what is typed: a code, a.b.c.d:port or host.name:port */

typedef struct {
    uint8_t id[NET_ID_BYTES]; /* who we are to servers, for good (bans, our bag) */
    char name[NET_NAME_MAX + 1];
    char code[JOINFORM_TEXT];
} JoinForm;

/* A typed name tag into out (cleaned as netname.h does): NULL if good,
 * else what is wrong, to show. Longer than NET_NAME_MAX is turned away,
 * not cut short behind the player's back. */
const char *joinform_name(const char *typed, char out[NET_NAME_MAX + 1]);
/* A typed invite code or a.b.c.d[:port]: NULL if good (*ip, *port set),
 * else what is wrong. */
const char *joinform_code(const char *typed, uint32_t *ip, int *port);
/* The same, and host.name:port too (a server behind a tunnel): NULL if
 * good (*a set), else what is wrong. join.dat keeps the typed text as it
 * is, so older files read the same. */
const char *joinform_target(const char *typed, HostAddr *a);

/* The file at path into f: false (f empty, a fresh id from seed) if there
 * is none or it is not one. */
bool joinform_read(JoinForm *f, const char *path, uint32_t seed);
bool joinform_write(const JoinForm *f, const char *path);

/* The way in (joinform_draw.c): JOIN on the world list's title row and
 * on the new-world screen (D-pad Left on both), clear of the frame
 * counter in the corner. */
#define JOINFORM_LIST_X 50
#define JOINFORM_LIST_Y 6
#define JOINFORM_LIST_W 34
#define JOINFORM_LIST_H 20
#define JOINFORM_NEW_X 4 /* left of SEED, mirroring SCAN QR (seedqr.h) */
#define JOINFORM_NEW_Y 54
#define JOINFORM_NEW_W 94
#define JOINFORM_NEW_H 22

/* The JOIN SERVER screen, laid out as the new-world screen (newworld.h). */
#define JOINFORM_TITLE_Y 32
#define JOINFORM_NAME_LABEL_Y 58
#define JOINFORM_NAME_Y 74
#define JOINFORM_CODE_LABEL_Y 94
#define JOINFORM_CODE_Y 110
#define JOINFORM_TYPE_Y 132 /* "Y  NAME" left half, "X  CODE" right half */
#define JOINFORM_NOTE_Y 172
#define JOINFORM_JOIN_Y 204 /* "A  JOIN" */

typedef enum {
    JOINFORM_NONE,
    JOINFORM_BACK,
    JOINFORM_NAME,
    JOINFORM_CODE,
    JOINFORM_JOIN
} JoinFormButton;

bool joinform_list_button_at(int x, int y);
bool joinform_new_button_at(int x, int y);
void joinform_list_button_draw_bgr8(unsigned char *buf, int w, int h);
void joinform_new_button_draw_bgr8(unsigned char *buf, int w, int h);
/* busy: joining (only BACK works). */
JoinFormButton joinform_button_at(int x, int y, bool busy);
/* The screen: f's name and code, note under them (NULL: none) in red
 * when bad, else gold. */
void joinform_draw_bgr8(unsigned char *buf, int w, int h, const JoinForm *f, const char *note,
                        bool bad, bool busy);
/* After a game on a server ended: why, and "A  OK". */
void joinform_ended_draw_bgr8(unsigned char *buf, int w, int h, const char *why);

#endif
