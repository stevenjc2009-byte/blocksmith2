#include "hotbar.h"

#include "block.h"
#include "blocktex.h"
#include "dye.h"
#include "enchant.h"
#include "font.h"
#include "framebuffer.h"
#include "item.h"
#include "keymap.h"
#include "shape.h"
#include "tool.h"

#define FRAME_GREY 24 /* each slot's 1-pixel frame */
#define EMPTY_GREY 60 /* inside an empty slot */

void hotbar_init(Hotbar *hb)
{
    int i;

    for (i = 0; i < HOTBAR_SLOTS; i++)
        hb->block[i] = BLOCK_AIR;
    hb->block[0] = BLOCK_GRASS;
    hb->block[1] = BLOCK_DIRT;
    hb->block[2] = BLOCK_STONE;
    hb->block[3] = BLOCK_TORCH;
    hb->block[4] = BLOCK_SAND; /* row 4-01 */
    for (i = 0; i < HOTBAR_SLOTS; i++)
        hb->count[i] = hb->block[i] != BLOCK_AIR;
    hb->chosen = 0;
}

/* Put block b in the first empty slot, unless a slot holds it already or
 * none is empty. */
static void add_if_missing(Hotbar *hb, int b)
{
    int i, empty = -1;

    for (i = 0; i < HOTBAR_SLOTS; i++) {
        if (hb->block[i] == b)
            return;
        if (hb->block[i] == BLOCK_AIR && empty < 0)
            empty = i;
    }
    if (empty >= 0) {
        hb->block[empty] = b;
        hb->count[empty] = 1;
    }
}

void hotbar_set(Hotbar *hb, const uint16_t blocks[HOTBAR_SLOTS], int chosen)
{
    int i;

    for (i = 0; i < HOTBAR_SLOTS; i++) { /* water cannot be held (rows 4-01, 4-04) */
        hb->block[i] = block_is_water(blocks[i]) ? BLOCK_AIR : blocks[i];
        hb->count[i] = hb->block[i] != BLOCK_AIR;
    }
    hb->chosen = chosen;
}

void hotbar_load(Hotbar *hb, const uint16_t blocks[HOTBAR_SLOTS], int chosen)
{
    hotbar_set(hb, blocks, chosen);
    add_if_missing(hb, BLOCK_TORCH); /* worlds from before row 3-03 */
    add_if_missing(hb, BLOCK_SAND);  /* and before row 4-01 */
}

int hotbar_slot_at(int x, int y)
{
    if (y < HOTBAR_Y0 || y >= HOTBAR_Y0 + HOTBAR_PITCH || x < HOTBAR_X0 ||
        x >= HOTBAR_X0 + HOTBAR_SLOTS * HOTBAR_PITCH)
        return -1;
    return (x - HOTBAR_X0) / HOTBAR_PITCH;
}

bool hotbar_tap(Hotbar *hb, int x, int y)
{
    int s = hotbar_slot_at(x, y);

    if (s < 0)
        return false;
    hb->chosen = s;
    return true;
}

bool hotbar_slide(Hotbar *hb, int x, int y)
{
    int s = hotbar_slot_at(x, HOTBAR_Y0);
    int was = hb->chosen;

    if (s < 0 || y < HOTBAR_Y0 - HOTBAR_SLIDE_UP || y >= HOTBAR_Y0 + HOTBAR_PITCH)
        return false;
    hb->chosen = s;
    return s != was;
}

bool hotbar_keys(Hotbar *hb, uint32_t down)
{
    int by = ((down & KEYMAP_BIT_ZR) != 0) - ((down & KEYMAP_BIT_ZL) != 0);

    if (by == 0)
        return false;
    hb->chosen = (hb->chosen + by + HOTBAR_SLOTS) % HOTBAR_SLOTS;
    return true;
}

int hotbar_block(const Hotbar *hb)
{
    return hb->block[hb->chosen];
}

void hotbar_take(Hotbar *hb)
{
    int s = hb->chosen;

    if (hb->block[s] == BLOCK_AIR)
        return;
    if (--hb->count[s] <= 0) {
        hb->block[s] = BLOCK_AIR;
        hb->count[s] = 0;
    }
}

/* A square outline n pixels across from (x0, y0), t pixels thick. */
static void ring(unsigned char *buf, int w, int h, int x0, int y0, int n, int t, unsigned char v)
{
    int i, k;

    for (k = 0; k < t; k++)
        for (i = k; i < n - k; i++) {
            fb_put_bgr8(buf, w, h, x0 + i, y0 + k, v, v, v);
            fb_put_bgr8(buf, w, h, x0 + i, y0 + n - 1 - k, v, v, v);
            fb_put_bgr8(buf, w, h, x0 + k, y0 + i, v, v, v);
            fb_put_bgr8(buf, w, h, x0 + n - 1 - k, y0 + i, v, v, v);
        }
}

/* The inside of a slot from (x0, y0): the block's side tile at twice the
 * size (an item's own tile, row 5-04), or plain grey for an empty slot (or
 * anything with no tile). */
static void icon(unsigned char *buf, int w, int h, int x0, int y0, int block, const uint32_t *atlas)
{
    int tile = item_is(block)         ? item_tile(block)
               : block_is_door(block) ? block_door_icon(block) /* row 5-10: the whole door */
               : block_is_bed(block)  ? TILE_BED_ICON  /* and the whole bed */
                                      : block_face_tile(block, FACE_POS_X);
    uint32_t tint = dye_rgb(block); /* dye-: the grey dye in its own colour; 0xFFFFFF else */
    int u, v;

    for (v = 0; v < HOTBAR_ICON; v++)
        for (u = 0; u < HOTBAR_ICON; u++) {
            if (tile < 0 || tile >= BLOCKTEX_TILES || !shape_icon_texel(block, u / 2, v / 2)) { /* shp-: its outline */
                fb_put_bgr8(buf, w, h, x0 + u, y0 + v, EMPTY_GREY, EMPTY_GREY, EMPTY_GREY);
            } else {
                int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + u / 2;
                int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + v / 2;
                uint32_t c = atlas[ty * BLOCKTEX_SIZE + tx]; /* 0xRRGGBBAA */

                if ((c & 0xFF) < 0x80) /* a plant's see-through part (row 5-03) */
                    fb_put_bgr8(buf, w, h, x0 + u, y0 + v, EMPTY_GREY, EMPTY_GREY, EMPTY_GREY);
                else
                    fb_put_bgr8(buf, w, h, x0 + u, y0 + v, (unsigned char)((c >> 24) * (tint >> 16) / 255),
                                (unsigned char)(((c >> 16) & 0xFF) * ((tint >> 8) & 0xFF) / 255),
                                (unsigned char)(((c >> 8) & 0xFF) * (tint & 0xFF) / 255));
            }
        }
}

void hotbar_slot_draw_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int block,
                           const uint32_t *atlas)
{
    ring(buf, w, h, x0, y0, HOTBAR_PITCH, 1, FRAME_GREY);
    icon(buf, w, h, x0 + 1, y0 + 1, block, atlas);
}

void hotbar_count_draw_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int count)
{
    char text[4];
    int x, y, sc = font_hud(1); /* FEAT-2 */

    if (count <= 1)
        return;
    text[0] = (char)('0' + count / 10 % 10);
    text[1] = (char)('0' + count % 10);
    text[2] = 0;
    x = x0 + HOTBAR_PITCH - 3 - font_text_width(count >= 10 ? text : text + 1, sc);
    y = y0 + HOTBAR_PITCH - 3 - FONT_H * sc;
    /* a dark edge all round, so the white digits read on snow and white wool */
    static const int edge[5][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {1, 1}};
    const char *shown = count >= 10 ? text : text + 1;
    int i;

    for (i = 0; i < 5; i++)
        font_draw_bgr8(buf, w, h, x + edge[i][0], y + edge[i][1], shown, sc, 0, 0, 0);
    font_draw_bgr8(buf, w, h, x, y, shown, sc, 255, 255, 255);
}

/* Row 6-07: an upgraded tool's level, pips along the slot's top left,
 * each 3 pixels square in a black edge: one cyan for +1, two gold for +2. */
static void pips(unsigned char *buf, int w, int h, int x0, int y0, int level)
{
    int k, x, y;

    for (k = 0; k < level; k++)
        for (y = 0; y < 5; y++)
            for (x = 0; x < 5; x++) {
                bool in = x > 0 && x < 4 && y > 0 && y < 4;

                fb_put_bgr8(buf, w, h, x0 + 3 + k * 5 + x, y0 + 3 + y,
                            (unsigned char)(in ? (level > 1 ? 255 : 40) : 0),
                            (unsigned char)(in ? (level > 1 ? 200 : 220) : 0),
                            (unsigned char)(in ? (level > 1 ? 0 : 255) : 0));
            }
}

static int s_flash_tick; /* frames drawn; MECH-3 blinks the wear bar off it */

void hotbar_flash_set(int tick)
{
    s_flash_tick = tick;
}

bool hotbar_flash_on(void)
{
    return (s_flash_tick / HOTBAR_FLASH_FRAMES) % 2 == 1;
}

void hotbar_stack_draw_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int id, int count)
{
    int uses = tool_uses(id), len, x, y, r, g, b = 0;

    if (uses <= 0) {
        hotbar_count_draw_bgr8(buf, w, h, x0, y0, count);
        return;
    }
    pips(buf, w, h, x0, y0, tool_level(id));
    if (ench_kind(id) != ENCH_NONE) /* sto-: enchanted */
        for (y = 0; y < HOTBAR_GLINT; y++)
            for (x = 0; x < HOTBAR_GLINT; x++) {
                bool mid = x == HOTBAR_GLINT / 2 && y == HOTBAR_GLINT / 2;

                fb_put_bgr8(buf, w, h, x0 + HOTBAR_GLINT_X + x, y0 + 3 + y,
                            mid ? 255 : HOTBAR_GLINT_R, mid ? 255 : HOTBAR_GLINT_G,
                            mid ? 255 : HOTBAR_GLINT_B);
            }
    if (count >= uses || count <= 0)
        return; /* new: no bar */
    len = (count * HOTBAR_WEAR_W + uses / 2) / uses;
    len = len < 1 ? 1 : len;
    /* green (count = uses) to yellow (half) to red (none left) */
    r = count * 2 >= uses ? 255 * 2 * (uses - count) / uses : 255;
    g = count * 2 >= uses ? 255 : 255 * 2 * count / uses;
    if (count <= HOTBAR_FLASH_USES && hotbar_flash_on()) /* MECH-3: nearly broken, blink white */
        r = g = b = 255;
    for (y = 0; y < 4; y++)
        for (x = 0; x < HOTBAR_WEAR_W; x++) {
            bool lit = y < 2 && x < len;

            fb_put_bgr8(buf, w, h, x0 + 4 + x, y0 + 27 + y, (unsigned char)(lit ? r : 0),
                        (unsigned char)(lit ? g : 0), (unsigned char)(lit ? b : 0));
        }
}

void hotbar_draw_bgr8(unsigned char *buf, int w, int h, const Hotbar *hb, const uint32_t *atlas)
{
    int i;

    for (i = 0; i < HOTBAR_SLOTS; i++) {
        hotbar_slot_draw_bgr8(buf, w, h, HOTBAR_X0 + i * HOTBAR_PITCH, HOTBAR_Y0, hb->block[i],
                              atlas);
        hotbar_stack_draw_bgr8(buf, w, h, HOTBAR_X0 + i * HOTBAR_PITCH, HOTBAR_Y0, hb->block[i],
                               hb->count[i]);
    }
    s_flash_tick++;
    /* Last, so it lies over the neighbours' frames. */
    ring(buf, w, h, HOTBAR_X0 + hb->chosen * HOTBAR_PITCH - 1, HOTBAR_Y0 - 1, HOTBAR_PITCH + 2, 2,
         255);
}
