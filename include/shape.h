#ifndef SHAPE_H
#define SHAPE_H

#include <stdbool.h>

/* shp- group (block.h): shaped blocks, less than a whole cube. Stairs and
 * slabs cut from a material (planks, cobblestone, stone, sandstone), an
 * oak trapdoor, an oak fence and fence gate, and a glass pane. Each is one
 * id whichever way it is turned; which way, which half and open or shut
 * are its cell's state, a few bits kept beside the chunk's blocks
 * (chunk_state.h), 0 when nothing is set. Pure C, so the PC tests run it.
 *
 * A shaped block is solid (block_solid(): water stays out, a torch stands
 * on it) but never opaque: it hides no face of the blocks beside it and
 * lets light through. Its own faces on its cell's sides are hidden only
 * by an opaque block there. The player's body meets its boxes
 * (shape_boxes()), not its whole cell. */

enum {
    SHAPE_NONE,
    SHAPE_STAIRS,
    SHAPE_SLAB,
    SHAPE_TRAPDOOR,
    SHAPE_FENCE,
    SHAPE_GATE,
    SHAPE_PANE,
    SHAPE_CIRC, /* circ-: a circuit part, its boxes from circ.c; walked through */
    SHAPE_HEAD, /* BUILD-5: a piston's head, its boxes from piston.c */
    SHAPE_DECO, /* BUILD-4: a banner, an item frame, its boxes from deco.c; walked through */
    SHAPE_LAYER, /* WORLD-3: snow layers, as many as its state + 1 (snow.h) */
    SHAPE_KINDS
};

/* The state's bits. SHAPE_TURN: k as block_turned()'s (0 .. 3), the
 * block's front, toward the player who put it down, on side +x, +z, -x,
 * -z (k_front order). Stairs climb from the front up to the back; an open
 * trapdoor stands against the back; a gate shuts across the front. */
#define SHAPE_TURN 3
#define SHAPE_TOP 4  /* upside-down stairs, an upper slab, a trapdoor in the cell's top */
#define SHAPE_OPEN 8 /* a trapdoor or a gate standing open */
/* fxs-: on a base block (shape_slab_of() not -1) two slabs made: it
 * breaks into two of its slabs, not into what the base block drops. */
#define SHAPE_DOUBLE 16

/* A box in a cell, from lo to hi, each 0 to 1 across the cell (a fence's
 * and a shut gate's go up to SHAPE_FENCE_HIGH, into the cell above). */
typedef struct {
    float lo[3], hi[3];
} ShapeBox;

#define SHAPE_BOXES_MAX 9  /* a fence joined on all four sides: a post and eight rails */
#define SHAPE_ITEM_BOXES 3 /* the most a held or dropped one is drawn with */
#define SHAPE_FENCE_HIGH 1.5f

/* The kind (SHAPE_*) of block; SHAPE_NONE for anything not shaped. */
int shape_kind(int block);

/* What a shaped block is made of, whose looks, sound, map colour, break
 * time and tool it takes: planks for oak stairs, slab, trapdoor, fence
 * and gate, cobblestone for its stairs and slab, glass for a pane. Any
 * other block: itself. */
int shape_base(int block);

/* The stairs and slab material table: material i (0 .. shape_materials()
 * - 1) is cut from *base into *stairs and *slab. Two slabs of one material
 * in one cell make its base block. A new material is one line in
 * shape.c's k_materials (and its two ids at the end of block.h's list). */
#define SHAPE_MATERIALS_MAX 16 /* room in the recipes' list (recipe_shape.c) */
int shape_materials(void);
void shape_material(int i, int *base, int *stairs, int *slab);

/* The slab cut from base, or -1 if none is. */
int shape_slab_of(int base);

/* The side (FACE_*) a shaped block's front is on, from its state. */
int shape_front(int state);

/* The state block takes when put down by a player looking yaw radians
 * round (camera.h), aimed at face `face` (FACE_*) of the block it goes
 * against, fy (0 to 1) up that face where the aim met it. Stairs, slabs
 * and trapdoors go in the top half when put against a block's bottom, or
 * against a side above its middle; else the bottom half. Stairs, a
 * trapdoor, a gate and a pane are turned to face the player. */
int shape_place_state(int block, float yaw, int face, float fy);

/* Does L on it open and shut it (a trapdoor, a gate)? */
bool shape_opens(int block);

/* Which sides a fence or pane joins (bit 1 << FACE_* for each of the four
 * sides), from the blocks beside it, nb[FACE_*]. A fence joins fences,
 * gates and opaque blocks; a pane panes, glass and opaque blocks. A pane
 * joined to nothing spans its cell across its front. 0 for other kinds. */
int shape_links(int block, int state, const int nb[6]);

/* The boxes block is drawn as, with state and links (shape_links()),
 * written to out; returns how many. */
int shape_parts(int block, int state, int links, ShapeBox out[SHAPE_BOXES_MAX]);

/* The boxes the player's body meets: as drawn, but a fence and a shut
 * gate stand SHAPE_FENCE_HIGH tall and an open gate has none. */
int shape_boxes(int block, int state, int links, ShapeBox out[SHAPE_BOXES_MAX]);

/* circ-: shape.c's box writer: a box in sixteenths, front to +x, turned
 * k quarters round. */
void shape_box16(ShapeBox *b, int k, int x0, int y0, int z0, int x1, int y1, int z1);

/* The boxes a held or dropped one is drawn as (at most SHAPE_ITEM_BOXES). */
int shape_item(int block, ShapeBox out[SHAPE_ITEM_BOXES]);

/* Is texel (x, y) of its hotbar picture (0 .. 15 each, y down) inside its
 * outline seen from the side: the stairs' steps, a slab's lower half, a
 * fence's two posts and rails, a gate's posts and boards? True all over
 * for a trapdoor, a pane and anything not shaped. */
bool shape_icon_texel(int block, int x, int y);

#endif
