#include "invsort.h"

#include "block.h"
#include "font.h"
#include "item.h"
#include "saveui.h"
#include "tool.h"

/* UI-4: sort and quick move (invsort.h). */

#define SORT_MAX 64 /* the most slots sorted at once (a chest's 27) */

static bool stacks(int id)
{
    return id != BLOCK_AIR && !tool_is(id) && item_count_max(id) > 1;
}

void inv_sort(int block[], int count[], int n)
{
    int id[SORT_MAX], num[SORT_MAX], k = 0, i, j;

    if (n > SORT_MAX)
        return;
    for (i = 0; i < n; i++) { /* gathered, stacks of a kind filled up as they come */
        int left = count[i];

        if (block[i] == BLOCK_AIR || left <= 0)
            continue;
        for (j = 0; j < k && left > 0 && stacks(block[i]); j++) {
            int room = item_count_max(id[j]) - num[j];

            if (id[j] == block[i] && room > 0) {
                room = room < left ? room : left;
                num[j] += room;
                left -= room;
            }
        }
        if (left > 0) {
            id[k] = block[i];
            num[k++] = left;
        }
    }
    for (i = 1; i < k; i++) { /* id order, kept stable: insertion */
        int a = id[i], b = num[i];

        for (j = i - 1; j >= 0 && id[j] > a; j--) {
            id[j + 1] = id[j];
            num[j + 1] = num[j];
        }
        id[j + 1] = a;
        num[j + 1] = b;
    }
    for (i = 0; i < n; i++) {
        block[i] = i < k ? id[i] : BLOCK_AIR;
        count[i] = i < k ? num[i] : 0;
    }
}

bool inv_move_into(int *id, int *n, int block[], int count[], int n_slots)
{
    int i, was = *n;

    if (*id == BLOCK_AIR || *n <= 0)
        return false;
    for (i = 0; i < n_slots && *n > 0 && stacks(*id); i++) {
        int room = item_count_max(*id) - count[i];

        if (block[i] == *id && room > 0) {
            room = room < *n ? room : *n;
            count[i] += room;
            *n -= room;
        }
    }
    for (i = 0; i < n_slots && *n > 0; i++)
        if (block[i] == BLOCK_AIR) {
            block[i] = *id;
            count[i] = *n;
            *n = 0;
        }
    if (*n == 0)
        *id = BLOCK_AIR;
    return *n != was;
}

static bool in(int x, int y, int x0, int y0, int w, int h)
{
    return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h;
}

bool invsort_bag_hit(int x, int y)
{
    return in(x, y, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H);
}

bool invsort_chest_hit(int x, int y)
{
    return in(x, y, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H);
}

bool invsort_chest_moves(const Chest *c)
{
    return c->open && !c->oven && !c->table && !c->anvil && !c->brew && !c->other;
}

bool invsort_chest_sorts(const Chest *c)
{
    return c->open && (c->bag_view || invsort_chest_moves(c));
}

void invsort_button_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh, bool move)
{
    const char *word = move ? "MOVE" : "SORT";

    bag_rect_bgr8(buf, w, h, x0, y0, bw, bh, SAVEUI_R, SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(buf, w, h, x0 + (bw - font_text_width(word, 2)) / 2, y0 + (bh - FONT_H * 2) / 2, word, 2,
                   255, 255, 255);
}
