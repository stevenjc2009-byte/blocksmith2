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
    BREQ_CLEAR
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
    BNOTE_MARKED      /* "MARKED A" or "MARKED B" (note_n 0, 1) */
} BuildNote;

typedef enum { BOP_NONE, BOP_FILL, BOP_WALL, BOP_LINE, BOP_PASTE } BuildOp;

/* The block under the crosshair, if one is in reach. */
typedef struct {
    bool hit;
    int x, y, z;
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
} BuildJob;

typedef struct {
    bool open;    /* the TOOLS panel is showing (buildui.h) */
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

/* Age the note. */
void build_tick(Build *bd, float dt);

/* The note's words (up to 31 chars), or "" once it has faded. */
void build_note_text(const Build *bd, char out[32]);

#endif
