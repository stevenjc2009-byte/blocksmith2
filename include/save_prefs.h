#ifndef SAVE_PREFS_H
#define SAVE_PREFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "save.h"

/* v0.4.0 (FEAT-1 ..): prefs.dat, beside settings.dat in the root folder,
 * keeps the settings that came after settings.dat's version 7, so that
 * file and every test that makes one stay as they were. Mark "BS2P",
 * version 1; byte 8 the hints seen (FEAT-1, hints.h); bytes 9 .. 15 spare,
 * written 0 and not read (a later setting takes one, 0 meaning the setting
 * out of the box); the CRC (16 .. 19). A file that is not there, or does
 * not read, leaves every one of them out of the box: a card from before
 * prefs.dat loads as it always did. */

#define SAVE_PREFS_SIZE 20
#define SAVE_PREFS_VERSION 1u

/* Pack s's prefs into out. */
void save_prefs_pack(const SaveSettings *s, uint8_t out[SAVE_PREFS_SIZE]);

/* in is n bytes. False (s untouched) unless it is SAVE_PREFS_SIZE bytes
 * with the mark, version and CRC right. */
bool save_prefs_unpack(const uint8_t *in, size_t n, SaveSettings *s);

/* s's prefs as out of the box. */
void save_prefs_default(SaveSettings *s);

/* root's prefs.dat into s (as out of the box if it is not there or does
 * not read: true then too, as there is nothing wrong to tell); and s's
 * prefs to it. */
void save_prefs_read(const char *root, SaveSettings *s);
bool save_prefs_write(const char *root, const SaveSettings *s);

/* So a save costs the card nothing more while the prefs stand still (the
 * OPT-14 costs): are s's prefs not the ones last read or written (as out
 * of the box before either)? save_prefs_read() and save_prefs_write() keep
 * track; save_prefs_mark() says s's are on their way to the card. */
bool save_prefs_changed(const SaveSettings *s);
void save_prefs_mark(const SaveSettings *s);
/* A save failed: what is on the card is not known, so the next save writes
 * prefs.dat unless they are as out of the box. */
void save_prefs_forget(void);

#endif
