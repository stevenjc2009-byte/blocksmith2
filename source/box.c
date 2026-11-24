#include "box.h"

#include "block.h"

/* What the chests hold (box.h). */

void box_init(Boxes *bs)
{
    int i;

    for (i = 0; i < BOX_MAX; i++)
        box_free(&bs->box[i]);
}

Box *box_at(Boxes *bs, int x, int y, int z)
{
    int i;

    for (i = 0; i < BOX_MAX; i++) {
        Box *b = &bs->box[i];

        if (b->used && b->x == x && b->y == y && b->z == z)
            return b;
    }
    return NULL;
}

Box *box_get(Boxes *bs, int x, int y, int z)
{
    Box *b = box_at(bs, x, y, z);
    int i;

    for (i = 0; b == NULL && i < BOX_MAX; i++)
        if (!bs->box[i].used) {
            b = &bs->box[i];
            box_free(b);
            b->used = true;
            b->x = x;
            b->y = y;
            b->z = z;
        }
    return b;
}

bool box_empty(const Box *b)
{
    int s;

    for (s = 0; s < BOX_SLOTS; s++)
        if (b->block[s] != BLOCK_AIR)
            return false;
    return true;
}

void box_free(Box *b)
{
    int s;

    b->used = false;
    b->x = b->y = b->z = 0;
    for (s = 0; s < BOX_SLOTS; s++) {
        b->block[s] = BLOCK_AIR;
        b->count[s] = 0;
    }
    b->burn = b->burn_max = b->cook = 0;
}

int box_used(const Boxes *bs)
{
    int i, n = 0;

    for (i = 0; i < BOX_MAX; i++)
        n += bs->box[i].used;
    return n;
}
