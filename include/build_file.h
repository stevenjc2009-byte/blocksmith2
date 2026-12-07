#ifndef BUILD_FILE_H
#define BUILD_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "build.h"
#include "save.h"

/* BUILD-2: a build (the clipboard, build.h) kept on the card, to be
 * loaded in another world or copied to another card to share: one file a
 * slot, "<root>/builds/build<slot + 1>.dat". The file: mark "BS2B",
 * version, the x, y and z sizes (each 1 .. BUILD_MAX_BLOCKS, their
 * product at most BUILD_MAX_BLOCKS), the blocks in the clipboard's order,
 * CRC-32 (save_internal.h). A file damaged, of another version, of a size
 * that does not add up or holding an id that is not a block's is refused
 * whole and the clipboard left as it was. Pure C. */

#define BUILD_SLOTS 4
#define BUILD_FILE_VERSION 1
#define BUILD_FILE_HEAD 20
#define BUILD_FILE_MAX (BUILD_FILE_HEAD + BUILD_MAX_BLOCKS + 4)

/* Write the clipboard as a file into out (BUILD_FILE_MAX bytes); its size. */
size_t build_file_pack(const Build *bd, uint8_t *out);

/* Take the file in (n bytes) as the clipboard; false (nothing changed) if
 * refused. */
bool build_file_unpack(Build *bd, const uint8_t *in, long n);

/* The file of slot (0 .. BUILD_SLOTS - 1) under root; false for no such
 * slot or a path too long. */
bool build_file_path(char out[SAVE_PATH_MAX], const char *root, int slot);

/* Save the clipboard to slot (its folder made); false if there is none or
 * the card would not take it. */
bool build_file_save(const Build *bd, const char *root, int slot);

/* Load slot's build as the clipboard; false (nothing changed) if there is
 * no file or it is refused. */
bool build_file_load(Build *bd, const char *root, int slot);

#endif
