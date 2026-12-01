#ifndef TEXPACK_H
#define TEXPACK_H

#include <stdbool.h>
#include <stdint.h>

#include "save.h"

/* Row 7-12: texture packs from the SD card (kickoff idea I-5). A pack is a
 * folder under the game's folder,
 *
 *   <root>/packs/<name>/atlas.png
 *
 * one picture the same size and layout as the game's own block picture
 * (blocktex.h): 256 x 512, two pages of a 16 x 16 grid of 16 x 16 tiles
 * (page 2 under page 1), tile i in column i % 16 and row i / 16. A 256 x
 * 256 picture (a pack made before row 9-02) is also read: it is page 1,
 * tiles 0 .. 255, in the same places. Each tile of the pack takes the place of
 * the game's, except a tile left wholly see-through (every texel's alpha
 * 0), which keeps the game's own. MAKE TEMPLATE writes the game's own
 * picture out as packs/template/atlas.png, to paint over
 * (tools/texture-pack-README.txt says how). A pack that cannot be used
 * (missing, too big, not a PNG this game reads, the wrong size) leaves the
 * game's own picture, and says why. Pure C file calls (stdio, dirent), no
 * 3DS calls, so the PC tests run it on a folder of their own. */

#define TEXPACK_DIR "packs"
#define TEXPACK_FILE "atlas.png"
#define TEXPACK_TEMPLATE "template" /* the folder MAKE TEMPLATE writes */
#define TEXPACK_NAME_MAX SAVE_PACK_MAX /* a folder name's most characters */
#define TEXPACK_NAME_SIZE (TEXPACK_NAME_MAX + 1)
#define TEXPACK_MAX 8                  /* packs listed, the first by name */
#define TEXPACK_FILE_MAX (1024 * 1024) /* atlas.png's most bytes */

/* What texpack_build() or texpack_write_template() did. */
enum {
    TEXPACK_BUILTIN,    /* the game's own picture, as asked */
    TEXPACK_LOADED,     /* the pack's picture, over the game's */
    TEXPACK_MISSING,    /* no atlas.png in the pack's folder */
    TEXPACK_TOO_BIG,    /* atlas.png is past TEXPACK_FILE_MAX bytes */
    TEXPACK_BAD,        /* not a PNG, damaged, or a kind not read (png.h) */
    TEXPACK_WRONG_SIZE, /* not 256 x 512 or 256 x 256 */
    TEXPACK_NO_MEMORY,
    TEXPACK_SAVED,      /* the template was written */
    TEXPACK_NOT_SAVED,  /* it could not be */
    TEXPACK_STATUSES
};

/* A pack's folder name: 1 to TEXPACK_NAME_MAX letters (either case),
 * digits, '-' or '_'. Anything else is not listed or kept. */
bool texpack_name_valid(const char *name);

/* The packs under root: the folders in <root>/packs with a valid name,
 * sorted (letters' case ignored), at most cap of them (the first by name).
 * Returns how many. A folder with no atlas.png is listed too: choosing it
 * says it is missing. */
int texpack_list(const char *root, char names[][TEXPACK_NAME_SIZE], int cap);

/* Lay a decoded pack picture (BLOCKTEX_TEXELS, 0xRRGGBBAA, 256 across) over
 * atlas, tile by tile: every tile not wholly see-through is copied.
 * Returns how many tiles were. */
int texpack_overlay(uint32_t *atlas, const uint32_t *pack);

/* The game's picture into atlas (blocktex_build()), then pack name's laid
 * over it; name "" is the game's own. Returns TEXPACK_BUILTIN,
 * TEXPACK_LOADED or why the pack was not used (atlas is then the game's
 * own, whole). Allocates while it works and frees it all. */
int texpack_build(const char *root, const char *name, uint32_t *atlas);

/* The game's own picture as <root>/packs/template/atlas.png (folders made
 * as needed): TEXPACK_SAVED or TEXPACK_NOT_SAVED. */
int texpack_write_template(const char *root);

/* The words for a status on the textures page, capital letters, digits,
 * '-' and spaces only (font.h), at most 25 characters. */
const char *texpack_status_text(int status);

#endif
