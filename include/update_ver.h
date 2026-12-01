#ifndef UPDATE_VER_H
#define UPDATE_VER_H

#include <stdbool.h>
#include <stddef.h>

/* Row 7-14: version numbers for the update check (update.h). The game's
 * own version is the Makefile's VERSION_MAJOR, VERSION_MINOR and
 * VERSION_MICRO, passed in as -D defines to both the 3DS build and the PC
 * tests (the same numbers makerom puts in the .cia). Pure C, no 3DS calls,
 * so the PC tests run it. */

#if !defined(VERSION_MAJOR) || !defined(VERSION_MINOR) || !defined(VERSION_MICRO)
#error "VERSION_MAJOR, VERSION_MINOR and VERSION_MICRO come from the Makefile (-D)"
#endif

#define UPD_VERSION_PART_MAX 9999 /* a part bigger than this does not read */
#define UPD_VERSION_TEXT 24       /* room for "V9999.9999.9999" and its end */

typedef struct {
    int major, minor, micro;
} UpdVersion;

/* Read a release tag: "X.Y.Z" or "X.Y" (micro 0), with or without a 'v'
 * or 'V' in front; each part digits only, 0 .. UPD_VERSION_PART_MAX.
 * Anything else (NULL, empty, "v", "1", "1.2.3.4", "1.2.3-beta", " 1.2")
 * does not read: false, *out left as it was. */
bool upd_version_parse(const char *s, UpdVersion *out);

/* Negative if a is older than b, 0 if the same, positive if newer:
 * major first, then minor, then micro. */
int upd_version_cmp(const UpdVersion *a, const UpdVersion *b);

/* The game's own version, from the Makefile. */
void upd_version_game(UpdVersion *out);

/* "V<major>.<minor>.<micro>" into out (n bytes, cut short to fit). */
void upd_version_text(const UpdVersion *v, char *out, size_t n);

#endif
