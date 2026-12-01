#ifndef OUTFIT_H
#define OUTFIT_H

#include <stdbool.h>
#include <stdint.h>

#include "skin.h"

/* Row 7-09: pick your character's look. A look is chosen as one number
 * per part, each an index into that part's short list (a skin tone, a hair
 * colour, a hair style, eye, shirt, trousers and shoe colours);
 * outfit_look() turns the numbers into the colours skin.h paints from.
 * The numbers are what settings.dat keeps (save.h, SAVE_OUTFIT_PARTS
 * bytes), so the lists may grow at their ends but never reorder. The
 * choices out of the box give exactly skin_default. Pure C, no 3DS calls. */

enum {
    OUTFIT_SKIN,
    OUTFIT_HAIR,
    OUTFIT_STYLE, /* SKIN_STYLE_* (skin.h) */
    OUTFIT_EYES,
    OUTFIT_SHIRT,
    OUTFIT_TROUSERS,
    OUTFIT_SHOES,
    OUTFIT_PARTS
};

/* The choices out of the box (skin_default's colours) into choice. */
void outfit_default(uint8_t choice[OUTFIT_PARTS]);

/* How many choices part has; 0 for a part out of range. */
int outfit_count(int part);

/* Every choice is within its part's list. */
bool outfit_valid(const uint8_t choice[OUTFIT_PARTS]);

/* Part's choice moved by `by` (any sign), round its list's ends. */
void outfit_step(uint8_t choice[OUTFIT_PARTS], int part, int by);

/* The look the choices make (a choice out of range: the default's). */
void outfit_look(const uint8_t choice[OUTFIT_PARTS], SkinLook *look);

/* Part's name on the look page ("SKIN" .. "SHOES"), capitals. */
const char *outfit_part_name(int part);

/* A hair style's name ("SHORT" ..), capitals; "" out of range. */
const char *outfit_style_name(int style);

/* Part's choice's colour, 0xRRGGBB (the style row: the hair's). */
uint32_t outfit_colour(const uint8_t choice[OUTFIT_PARTS], int part);

#endif
