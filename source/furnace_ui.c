#include "furnace_ui.h"

#include "furnace.h"

/* A furnace's screen (furnace_ui.h). */

static const int k_cell[FURNACE_SLOTS] = { FURNACE_UI_IN_CELL, FURNACE_UI_FUEL_CELL,
                                           FURNACE_UI_OUT_CELL };

int furnace_ui_slot(int cell)
{
    int s;

    for (s = 0; s < FURNACE_SLOTS; s++)
        if (k_cell[s] == cell)
            return s;
    return -1;
}

int furnace_ui_cell(int s)
{
    return k_cell[s];
}

int furnace_ui_flame(const Box *b)
{
    if (b->burn <= 0 || b->burn_max <= 0)
        return 0;
    if (b->burn >= b->burn_max)
        return FURNACE_UI_FLAME_H;
    return (b->burn * FURNACE_UI_FLAME_H + b->burn_max - 1) / b->burn_max;
}

int furnace_ui_arrow(const Box *b)
{
    if (b->cook <= 0)
        return 0;
    if (b->cook >= furnace_cook_ms(b->block[FURNACE_IN]))
        return FURNACE_UI_ARROW_W;
    return b->cook * FURNACE_UI_ARROW_W / furnace_cook_ms(b->block[FURNACE_IN]);
}

void furnace_ui_draw_bgr8(unsigned char *buf, int w, int h, const Box *b, const uint32_t *atlas)
{
    int s, lit = furnace_ui_flame(b), fill = furnace_ui_arrow(b);

    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD,
                  BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD, FURNACE_UI_R, FURNACE_UI_G, FURNACE_UI_B);
    for (s = 0; s < FURNACE_SLOTS; s++) {
        int c = k_cell[s];
        int x0 = BAG_X0 + (c % BAG_COLS) * HOTBAR_PITCH, y0 = BAG_Y0 + (c / BAG_COLS) * HOTBAR_PITCH;

        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, b->block[s], atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, b->block[s], b->count[s]);
    }
    bag_rect_bgr8(buf, w, h, FURNACE_UI_FLAME_X, FURNACE_UI_FLAME_Y, FURNACE_UI_FLAME_W,
                  FURNACE_UI_FLAME_H, FURNACE_UI_DARK_R, FURNACE_UI_DARK_G, FURNACE_UI_DARK_B);
    if (lit > 0)
        bag_rect_bgr8(buf, w, h, FURNACE_UI_FLAME_X, FURNACE_UI_FLAME_Y + FURNACE_UI_FLAME_H - lit,
                      FURNACE_UI_FLAME_W, lit, FURNACE_UI_FLAME_R, FURNACE_UI_FLAME_G,
                      FURNACE_UI_FLAME_B);
    bag_rect_bgr8(buf, w, h, FURNACE_UI_ARROW_X, FURNACE_UI_ARROW_Y, FURNACE_UI_ARROW_W,
                  FURNACE_UI_ARROW_H, FURNACE_UI_DARK_R, FURNACE_UI_DARK_G, FURNACE_UI_DARK_B);
    if (fill > 0)
        bag_rect_bgr8(buf, w, h, FURNACE_UI_ARROW_X, FURNACE_UI_ARROW_Y, fill, FURNACE_UI_ARROW_H,
                      255, 255, 255);
}
