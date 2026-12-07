#include "build.h"

#include <stdio.h>
#include <string.h>

#include "block.h"
#include "build_file.h"

/* The build tools' state and buttons (build.h, row 9-12). */

static Build s_build;

Build *build_get(void)
{
    return &s_build;
}

void build_init(Build *bd)
{
    memset(bd, 0, sizeof *bd);
    bd->root = SAVE_ROOT; /* BUILD-2 */
}

bool build_busy(const Build *bd)
{
    return bd->job.op != BOP_NONE;
}

bool build_box(const Build *bd, int lo[3], int hi[3])
{
    int k;

    if (!bd->has_a || !bd->has_b)
        return false;
    for (k = 0; k < 3; k++) {
        lo[k] = bd->a[k] < bd->b[k] ? bd->a[k] : bd->b[k];
        hi[k] = bd->a[k] < bd->b[k] ? bd->b[k] : bd->a[k];
    }
    return true;
}

long long build_volume(const int lo[3], const int hi[3])
{
    return ((long long)hi[0] - lo[0] + 1) * ((long long)hi[1] - lo[1] + 1) *
           ((long long)hi[2] - lo[2] + 1);
}

static void note(Build *bd, BuildNote n, int arg)
{
    bd->note = n;
    bd->note_n = arg;
    bd->note_age = 0.0f;
}

void build_tick(Build *bd, float dt)
{
    if (bd->note != BNOTE_NONE) {
        bd->note_age += dt;
        if (bd->note_age >= BUILD_NOTE_SECS)
            bd->note = BNOTE_NONE;
    }
}

void build_note_text(const Build *bd, char out[32])
{
    out[0] = '\0';
    switch (bd->note) {
    case BNOTE_TOO_BIG:
        snprintf(out, 32, "TOO BIG MAX %d", BUILD_MAX_BLOCKS);
        break;
    case BNOTE_NEED_MARKS:
        snprintf(out, 32, "MARK A AND B FIRST");
        break;
    case BNOTE_NEED_BLOCK:
        snprintf(out, 32, "HOLD A BLOCK");
        break;
    case BNOTE_BUSY:
        snprintf(out, 32, "STILL WORKING");
        break;
    case BNOTE_NO_AIM:
        snprintf(out, 32, "LOOK AT A BLOCK");
        break;
    case BNOTE_EMPTY_CLIP:
        snprintf(out, 32, "NOTHING COPIED YET");
        break;
    case BNOTE_COPIED:
        snprintf(out, 32, "COPIED %d BLOCKS", bd->note_n & 0xFFFF);
        break;
    case BNOTE_MARKED:
        snprintf(out, 32, "MARKED %c", bd->note_n ? 'B' : 'A');
        break;
    case BNOTE_NO_UNDO:
        snprintf(out, 32, "NOTHING TO UNDO");
        break;
    case BNOTE_MIRRORED:
        snprintf(out, 32, "MIRRORED FRONT TO BACK");
        break;
    case BNOTE_SAVED:
        snprintf(out, 32, "SAVED TO SLOT %d", bd->note_n & 0xFF);
        break;
    case BNOTE_LOADED:
        snprintf(out, 32, "LOADED SLOT %d", bd->note_n & 0xFF);
        break;
    case BNOTE_NO_BUILD:
        snprintf(out, 32, "NO BUILD IN SLOT %d", bd->note_n & 0xFF);
        break;
    case BNOTE_SAVE_FAILED:
        snprintf(out, 32, "COULD NOT SAVE");
        break;
    case BNOTE_SLOT:
        snprintf(out, 32, "SLOT %d", bd->note_n & 0xFF);
        break;
    default:
        break;
    }
}

/* May block be written by a fill, wall or line: a block (air erases), not
 * an item or water. */
static bool placeable(int block)
{
    return block_id_ok(block) && !block_is_water(block);
}

static void copy_box(Build *bd, const World *w, const int lo[3], const int hi[3])
{
    int dx = hi[0] - lo[0] + 1, dy = hi[1] - lo[1] + 1, dz = hi[2] - lo[2] + 1;
    int x, y, z;

    for (z = 0; z < dz; z++)
        for (x = 0; x < dx; x++)
            for (y = 0; y < dy; y++)
                bd->clip[(z * dx + x) * dy + y] =
                    (uint8_t)world_get(w, lo[0] + x, lo[1] + y, lo[2] + z);
    bd->clip_dim[0] = dx;
    bd->clip_dim[1] = dy;
    bd->clip_dim[2] = dz;
    bd->has_clip = true;
    note(bd, BNOTE_COPIED, dx * dy * dz);
}

static void start_box(Build *bd, const World *w, BuildOp op, const int lo[3], const int hi[3], int block)
{
    BuildJob *j = &bd->job;

    memset(j, 0, sizeof *j);
    j->op = op;
    memcpy(j->lo, lo, sizeof j->lo);
    memcpy(j->hi, hi, sizeof j->hi);
    j->block = block;
    j->total = (int)build_volume(lo, hi);
    build_undo_begin(bd, w, lo, j->total);
}

static void start_line(Build *bd, const World *w, int block)
{
    BuildJob *j = &bd->job;

    memset(j, 0, sizeof *j);
    j->op = BOP_LINE;
    memcpy(j->a, bd->a, sizeof j->a);
    memcpy(j->b, bd->b, sizeof j->b);
    j->block = block;
    j->total = build_line_len(bd->a, bd->b);
    build_undo_begin(bd, w, bd->a, j->total);
}

/* PASTE: the clipboard's box, its low corner at the block above the aim. */
static void start_paste(Build *bd, const World *w, BuildAim aim)
{
    int lo[3] = { aim.x, aim.y + 1, aim.z }, hi[3], k;

    for (k = 0; k < 3; k++)
        hi[k] = lo[k] + bd->clip_dim[k] - 1;
    start_box(bd, w, BOP_PASTE, lo, hi, BLOCK_AIR);
}

void build_act(Build *bd, const World *w, GameMode mode, BuildAim aim, int held)
{
    BuildReq req = bd->req;
    int lo[3], hi[3];

    bd->req = BREQ_NONE;
    if (mode != GAMEMODE_CREATIVE || req == BREQ_NONE)
        return;
    if (req == BREQ_CLEAR) {
        bd->has_a = bd->has_b = false;
        bd->note = BNOTE_NONE;
        return;
    }
    if (req == BREQ_MARK_A || req == BREQ_MARK_B) {
        int *m = req == BREQ_MARK_B ? bd->b : bd->a;

        if (!aim.hit) {
            note(bd, BNOTE_NO_AIM, 0);
            return;
        }
        m[0] = aim.x;
        m[1] = aim.y;
        m[2] = aim.z;
        if (req == BREQ_MARK_B)
            bd->has_b = true;
        else
            bd->has_a = true;
        note(bd, BNOTE_MARKED, req == BREQ_MARK_B);
        return;
    }
    if (req == BREQ_SLOT) { /* BUILD-2 */
        bd->slot = (bd->slot + 1) % BUILD_SLOTS;
        note(bd, BNOTE_SLOT, bd->slot + 1);
        return;
    }
    if (build_busy(bd)) {
        note(bd, BNOTE_BUSY, 0);
        return;
    }
    if (req == BREQ_SAVE) {
        if (!bd->has_clip)
            note(bd, BNOTE_EMPTY_CLIP, 0);
        else
            note(bd, build_file_save(bd, bd->root, bd->slot) ? BNOTE_SAVED : BNOTE_SAVE_FAILED, bd->slot + 1);
        return;
    }
    if (req == BREQ_LOAD) {
        note(bd, build_file_load(bd, bd->root, bd->slot) ? BNOTE_LOADED : BNOTE_NO_BUILD, bd->slot + 1);
        return;
    }
    if (req == BREQ_UNDO) {
        if (!build_undo_start(bd, w))
            note(bd, BNOTE_NO_UNDO, 0);
        return;
    }
    if (req == BREQ_MIRROR) {
        if (!bd->has_clip) {
            note(bd, BNOTE_EMPTY_CLIP, 0);
        } else {
            build_mirror(bd, aim.axis == 2 ? 2 : 0);
            note(bd, BNOTE_MIRRORED, 0);
        }
        return;
    }
    if (req == BREQ_SPHERE || req == BREQ_HOLLOW || req == BREQ_CIRCLE) {
        if (!placeable(held))
            note(bd, BNOTE_NEED_BLOCK, 0);
        else
            build_shape_start(bd, w, req == BREQ_SPHERE ? BOP_SPHERE : req == BREQ_HOLLOW ? BOP_HOLLOW : BOP_CIRCLE,
                              held);
        return;
    }
    if (req == BREQ_PASTE) {
        if (!bd->has_clip)
            note(bd, BNOTE_EMPTY_CLIP, 0);
        else if (!aim.hit)
            note(bd, BNOTE_NO_AIM, 0);
        else
            start_paste(bd, w, aim);
        return;
    }
    if (!build_box(bd, lo, hi)) {
        note(bd, BNOTE_NEED_MARKS, 0);
        return;
    }
    if (build_volume(lo, hi) > BUILD_MAX_BLOCKS) {
        note(bd, BNOTE_TOO_BIG, 0);
        return;
    }
    if (req == BREQ_COPY) {
        copy_box(bd, w, lo, hi);
    } else if (!placeable(held)) {
        note(bd, BNOTE_NEED_BLOCK, 0);
    } else if (req == BREQ_LINE) {
        start_line(bd, w, held);
    } else if (req == BREQ_REPLACE) {
        if (!aim.hit) {
            note(bd, BNOTE_NO_AIM, 0);
            return;
        }
        start_box(bd, w, BOP_FILL, lo, hi, held);
        bd->job.op = BOP_REPLACE;
        bd->job.from = world_get(w, aim.x, aim.y, aim.z);
    } else {
        start_box(bd, w, req == BREQ_WALL ? BOP_WALL : BOP_FILL, lo, hi, held);
    }
}
