#ifndef SIGN_H
#define SIGN_H

#include <stdbool.h>

/* The words on a world's signs (roadmap row 7-10). Pure C, so the PC tests
 * run it.
 *
 * A sign (BLOCK_SIGN, block.h) shows up to SIGN_LINES lines of up to
 * SIGN_LINE_MAX letters on its board, drawn in the font's letters
 * (font.h): the capitals, the digits, '-' and the space. Its words are a
 * Sign, found by where the sign stands, as a chest's things are a Box
 * (box.h): made when words are first written on it, let go when they are
 * all rubbed out or the sign breaks, up to SIGN_MAX in a world. The World
 * holds its Signs (world.h); they are saved in the world's signs.dat
 * (save_signs.h). */

#define SIGN_LINES 4
#define SIGN_LINE_MAX 12
#define SIGN_MAX 128
/* The longest text the keyboard is let take (survive_sign.c), and a buffer
 * for sign_text(): every line full, a '\n' between, and the end. */
#define SIGN_TEXT_SIZE (SIGN_LINES * (SIGN_LINE_MAX + 1))

typedef struct {
    bool used;
    int x, y, z;                                /* where the sign stands */
    char line[SIGN_LINES][SIGN_LINE_MAX + 1];   /* each ended by a 0; "" for a blank one */
} Sign;

typedef struct {
    Sign sign[SIGN_MAX];
} Signs;

/* No signs with words. */
void sign_init(Signs *ss);

/* The words of the sign at (x, y, z), or NULL if it has none. */
Sign *sign_at(Signs *ss, int x, int y, int z);

/* Let s go: its lines blank, its place free for another sign. */
void sign_free(Sign *s);

/* How many Signs are in use. */
int sign_used(const Signs *ss);

/* Does a sign keep c as it is: a capital, a digit, '-' or a space? */
bool sign_char_ok(char c);

/* Is s's every line blank? */
bool sign_blank(const Sign *s);

/* typed (as the keyboard gave it) into s's lines: small letters made
 * capitals, anything the font lacks left out, runs of spaces made one and
 * spaces at a line's ends dropped. Each '\n' starts a new line; a line too
 * long for the board goes on to the next at its last space that fits (or
 * is cut at SIGN_LINE_MAX letters if there is none). Lines past SIGN_LINES
 * are lost. */
void sign_set_text(Sign *s, const char *typed);

/* s's lines back into one text for the keyboard to start from: a '\n'
 * between lines, blank lines at the end left off. */
void sign_text(const Sign *s, char out[SIGN_TEXT_SIZE]);

/* typed written on the sign at (x, y, z) (sign_set_text()). Words all
 * rubbed out let its Sign go. False only if it has none, all SIGN_MAX are
 * in use and typed is not blank: nothing is then kept. */
bool sign_write(Signs *ss, int x, int y, int z, const char *typed);

/* The block at (x, y, z) has gone, or a new one is put there: if block (what
 * was there, or what goes there) is a sign, any words there are let go, so
 * a sign never shows words that were not written on it. */
void sign_broke(Signs *ss, int x, int y, int z, int block);

#endif
