#ifndef FONT_H_INCLUDED
#define FONT_H_INCLUDED

/* A small 5 x 7 pixel font for on-screen words and numbers (roadmap row
 * 1-11's frame counter, row 2-02's settings screen): the digits, '-', ' '
 * and the capital letters A to Z. Pure C, no 3DS calls, so the PC tests can
 * run it. */

#define FONT_W 5
#define FONT_H 7

/* Width text takes when drawn at this scale: FONT_W + 1 font pixels a
 * letter, less the gap after the last one. */
int font_text_width(const char *text, int scale);

/* Draw text into a BGR8 framebuffer (sizes as for fb_put_bgr8()) with its
 * top-left corner at (x, y), each font pixel a scale x scale square in
 * colour (r, g, b). Only the letters' own pixels are drawn. A character the
 * font lacks draws nothing but still takes its space. */
void font_draw_bgr8(unsigned char *buf, int w, int h, int x, int y, const char *text, int scale,
                    unsigned char r, unsigned char g, unsigned char b);

/* Row 7-10: the font's letters one by one, for drawing them other ways (a
 * sign's words, blocktex_sign.c and sign_mesh.h). There are FONT_GLYPHS:
 * '0' to '9' (0 to 9), '-' (10), 'A' to 'Z' (11 to 36), then '.' (37)
 * and ':' (38). */
#define FONT_GLYPHS 39

/* Which letter c is, or -1 for ' ' and anything the font lacks. */
int font_glyph_index(char c);

/* Letter i's FONT_H rows of FONT_W bits, the leftmost pixel 0x10; NULL if
 * i is not a letter's. */
const unsigned char *font_glyph_rows(int i);

/* FEAT-2, LARGE TEXT: the scale the bottom screen's small HUD words (the
 * XP level, a stack's count) draw at: scale, or twice it with LARGE TEXT
 * on. font_set_big() is told it from the settings (controls.c). */
void font_set_big(int on);
int font_hud(int scale);

#endif
