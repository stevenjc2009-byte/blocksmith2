#ifndef UPDATE_JSON_H
#define UPDATE_JSON_H

#include <stdbool.h>
#include <stddef.h>

/* Row 7-14: the little of JSON the update check needs from GitHub's
 * "latest release" reply (update.h): no JSON library, one walk over the
 * text that knows strings (and their escapes), objects and arrays. Pure C,
 * no 3DS calls, so the PC tests run it. All take the text as s, n bytes
 * (no '\0' needed). */

/* Is s one whole JSON object: '{' first (after white space), every string
 * closed, every '{' and '[' closed by its own kind, nothing but white space
 * after the last '}'? False for a reply cut short. */
bool upd_json_complete(const char *s, size_t n);

/* The string value of key in the top-level object (not in one inside it),
 * its escapes undone, into out (out_n bytes with the '\0'). False if there
 * is no such key there, its value is not a string, or it does not fit. */
bool upd_json_string(const char *s, size_t n, const char *key, char *out, size_t out_n);

/* The first "browser_download_url" (at any depth: in the release's
 * "assets") whose value ends ".cia" (any case) and fits out, into out as
 * above. False if none does. */
bool upd_json_cia_url(const char *s, size_t n, char *out, size_t out_n);

#endif
