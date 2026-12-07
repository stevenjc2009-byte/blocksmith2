#ifndef BUILD_H
#define BUILD_H

#include <stdbool.h>
#include <stdint.h>

#include "gamemode.h"
#include "world.h"

/* Row 9-12, creative build tools: in a creative world the player marks two
 * corners (MARK A, MARK B: the block under the crosshair) and can FILL the
 * box between them with the held block, build only its four WALLs (full
 * height), draw a LINE of the held block from A to B, COPY the box (air
 * too) and PASTE it with its low corner at the block above the crosshair's
 * target, or CLEAR the marks. A box is refused over BUILD_MAX_BLOCKS blocks.
 * An edit is a job run BUILD_BATCH cells a frame (build_step()) through
 * world_set(), so the chunks save as for any edit and the caller rebuilds
 * the meshes a batch touched. In a survival world nothing here acts.
 * Blocks only: a shaped block's state (stairs' way, open or shut) is not
 * copied, and cells in a chunk not loaded are skipped. Pure C, no 3DS
 * calls, so the PC tests run it (buildui.h draws the panel). */

#define BUILD_MAX_BLOCKS 32768
#define BUILD_BATCH 1024
#define BUILD_NOTE_SECS 3.0f

typedef enum {
    BREQ_NONE,
    BREQ_MARK_A,
    BREQ_MARK_B,
    BREQ_FILL,
    BREQ_WALL,
    BREQ_LINE,
    BREQ_COPY,
    BREQ_PASTE,
    BREQ_CLEAR,
    BREQ_UNDO, /* BUILD-1 */
    BREQ_SPHERE, /* BUILD-3 */
    BREQ_HOLLOW,
    BREQ_CIRCLE,
    BREQ_REPLACE,
    BREQ_MIRROR,
    BREQ_SAVE, /* BUILD-2 */
    BREQ_LOAD,
    BREQ_SLOT,
    BREQ_COUNT /* one past the last */
} BuildReq;

typedef enum {
    BNOTE_NONE,
    BNOTE_TOO_BIG,    /* "TOO BIG MAX 32768" */
    BNOTE_NEED_MARKS, /* "MARK A AND B FIRST" */
    BNOTE_NEED_BLOCK, /* "HOLD A BLOCK" (an item is held) */
    BNOTE_BUSY,       /* "STILL WORKING" */
    BNOTE_NO_AIM,     /* "LOOK AT A BLOCK" */
    BNOTE_EMPTY_CLIP, /* "NOTHING COPIED YET" */
    BNOTE_COPIED,     /* "COPIED n BLOCKS" */
    BNOTE_MARKED,     /* "MARKED A" or "MARKED B" (note_n 0, 1) */
    BNOTE_NO_UNDO,    /* "NOTHING TO UNDO" (BUILD-1) */
    BNOTE_MIRRORED,   /* "MIRRORED FRONT TO BACK" (BUILD-3) */
    BNOTE_SAVED,      /* "SAVED TO SLOT n" (BUILD-2; note_n the slot, from 1) */
    BNOTE_LOADED,     /* "LOADED SLOT n" */
    BNOTE_NO_BUILD,   /* "NO BUILD IN SLOT n" (none, or one the game will not take) */
    BNOTE_SAVE_FAILED, /* "COULD NOT SAVE" */
    BNOTE_SLOT        /* "SLOT n" */
} BuildNote;

typedef enum {
    BOP_NONE,
    BOP_FILL,
    BOP_WALL,
    BOP_LINE,
    BOP_PASTE,
    BOP_UNDO,
    BOP_SPHERE, /* BUILD-3 */
    BOP_HOLLOW,
    BOP_CIRCLE,
    BOP_REPLACE
} BuildOp;

/* The block under the crosshair, if one is in reach; axis (0 x, 2 z) the
 * one the player faces more along (BUILD-3's MIRROR). */
typedef struct {
    bool hit;
    int x, y, z;
    int axis;
} BuildAim;

/* An edit under way: cells pos of total done. FILL, WALL and PASTE walk the
 * box lo..hi (y innermost, then x, then z; PASTE's is the clipboard's size
 * at org); LINE walks the points a to b. */
typedef struct {
    BuildOp op;
    int lo[3], hi[3];
    int a[3], b[3];
    int block;
    int pos, total;
    int r;    /* BUILD-3: a sphere's or circle's radius (its centre a) */
    int from; /* BUILD-3: the block REPLACE takes away */
} BuildJob;

/* BUILD-1, undo: every cell a tool's edit really changed keeps what was
 * there before (block and cell state), as offsets from the edit's anchor
 * (an edit spans at most BUILD_MAX_BLOCKS along any axis, so they fit 16
 * bits). The last BUILD_UNDO_STEPS edits are kept, BUILD_UNDO_CELLS cells
 * in all (two full-size edits: 512 KB); an edit that needs the room drops
 * the oldest. UNDO puts the last edit's cells back, newest first, as a job
 * through the same path (chunks saved, meshes rebuilt, sent to a server),
 * and forgets it. An edit made in the other dimension (World.dim) is
 * forgotten, never written into this one. Undo itself is not undone. */
#define BUILD_UNDO_STEPS 8
#define BUILD_UNDO_CELLS (2 * BUILD_MAX_BLOCKS)

typedef struct {
    int16_t dx, dz;
    uint8_t y, block, state, pad;
} BuildUndoCell;

typedef struct {
    int anchor[3];
    int dim;   /* World.dim it was made in */
    int start; /* its first cell in undo[] */
    int n;     /* cells it changed */
} BuildUndoStep;

typedef struct {
    bool open;    /* the TOOLS panel is showing (buildui.h) */
    int page;     /* its page of buttons, 0 .. 2 (BUILD-1: MORE / BACK) */
    int slot;     /* BUILD-2: the card slot SAVE and LOAD use, 0 .. BUILD_SLOTS - 1 */
    const char *root; /* BUILD-2: the save root the slots are under (SAVE_ROOT) */
    BuildReq req; /* a button tapped, for build_act() */
    BuildNote note;
    int note_n;
    float note_age;
    bool has_a, has_b;
    int a[3], b[3];
    bool has_clip;
    int clip_dim[3]; /* x, y, z sizes; cell (z * dx + x) * dy + y */
    uint8_t clip[BUILD_MAX_BLOCKS];
    BuildJob job;
    BuildUndoStep steps[BUILD_UNDO_STEPS]; /* oldest first */
    int nsteps;
    bool recording; /* the job's changes go to steps[nsteps - 1] */
    BuildUndoCell undo[BUILD_UNDO_CELLS];
} Build;

/* The game's one Build (so the bottom screen and the world share it). */
Build *build_get(void);

/* Panel shut, nothing marked, nothing copied, no job. */
void build_init(Build *bd);

/* Is an edit still running? */
bool build_busy(const Build *bd);

/* The marked box's corners (low, high, inclusive); false unless both marks. */
bool build_box(const Build *bd, int lo[3], int hi[3]);

/* Blocks in the box lo..hi, as a 64-bit number (no overflow for any ints). */
long long build_volume(const int lo[3], const int hi[3]);

/* Points on the line a to b: max(|dx|, |dy|, |dz|) + 1; point i (0..n-1)
 * into out. Each step moves at most one in each axis: no gaps. */
int build_line_len(const int a[3], const int b[3]);
void build_line_point(const int a[3], const int b[3], int i, int out[3]);

/* Do the tapped button (bd->req, then cleared): aim is what the crosshair
 * is on, held the chosen slot's id. Marks, copies at once, or starts a job.
 * Sets bd->note when it refuses. A survival world: nothing at all. */
void build_act(Build *bd, const World *w, GameMode mode, BuildAim aim, int held);

/* Run up to BUILD_BATCH cells of the job. Each block that really changed
 * goes to out[]; returns how many. Finishes the job when it runs out. */
int build_step(Build *bd, World *w, int out[BUILD_BATCH][3]);

/* BUILD-1: how many edits UNDO can take back now. */
int build_undo_steps(const Build *bd);

/* build_undo.c, for build.c and build_job.c: a new step for an edit of up
 * to `cells` cells anchored at anchor (the oldest dropped for room); keep
 * cell (x, y, z) as it is now, before the edit writes it; end the step
 * (forgotten if it kept nothing). Start the UNDO job (false: nothing to
 * undo here); put back the job's cell pos into world w (1 and the cell in
 * out if it changed, else 0); the job done, forget the step. */
void build_undo_begin(Build *bd, const World *w, const int anchor[3], int cells);
void build_undo_keep(Build *bd, const World *w, int x, int y, int z);
void build_undo_end(Build *bd);
bool build_undo_start(Build *bd, const World *w);
int build_undo_put(Build *bd, World *w, int pos, int out[3]);
void build_undo_done(Build *bd);

/* BUILD-3 (build_shapes.c): SPHERE, HOLLOW and CIRCLE are centred on
 * mark A, their radius the distance to mark B rounded (a circle's across
 * the ground only: flat, at A's height). A cell is in the ball when its
 * distance from the centre is at most r + 1/2; HOLLOW keeps the cells in
 * it with a face on a cell outside, a CIRCLE the ring of its disc's cells
 * with a side on a cell outside: neither has a gap. REPLACE makes the
 * marked box's cells of the aimed block's kind the held block. MIRROR
 * flips the clipboard front to back, along the axis the player faces.
 * Each is refused, as FILL is, over BUILD_MAX_BLOCKS cells (the shape's
 * box), and only in creative. The radius of a and b (flat: y left out). */
int build_radius(const int a[3], const int b[3], bool flat);

/* Start the shape job op (BOP_SPHERE ..) round the marks; false (note
 * set) when refused. */
bool build_shape_start(Build *bd, const World *w, BuildOp op, int held);

/* Is cell c (world) one the job writes? For a shape only. */
bool build_shape_has(const BuildJob *j, const int c[3]);

/* Flip the clipboard along axis 0 (x) or 2 (z). */
void build_mirror(Build *bd, int axis);

/* Age the note. */
void build_tick(Build *bd, float dt);

/* The note's words (up to 31 chars), or "" once it has faded. */
void build_note_text(const Build *bd, char out[32]);

#endif
