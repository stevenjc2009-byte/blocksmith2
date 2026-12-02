#ifndef PICA_SIM_H
#define PICA_SIM_H

#include <stdbool.h>

/* OPT-9: runs a vertex shader's own file (picasso's source) on the PC: the
 * operations vshader.v.pica uses, each result kept to the 17 bits the
 * PICA200's numbers hold, or (exact) to a double's. */

#define PICA_OPS 64
#define PICA_REGS 96 /* r0.., v0.., uniforms, constants and outputs, each 4 numbers */

typedef struct {
    int reg;
    int sel[4];
    bool neg;
} PicaSrc;

typedef struct {
    char name[8];
    int dst;
    bool mask[4];
    PicaSrc src[3];
} PicaOp;

typedef struct {
    PicaOp op[PICA_OPS];
    int ops; /* instructions, the end not counted */
    char names[PICA_REGS][16];
    int regs;
    double start[PICA_REGS][4]; /* the uniforms and constants */
} PicaProg;

/* false if the file cannot be read or holds something not known here. */
bool pica_load(PicaProg *p, const char *path);
/* Row `row` of uniform `name`. */
bool pica_set(PicaProg *p, const char *name, int row, const float v[4]);
/* in: v0 to v3; out: outpos, outtc0, outclr. */
void pica_run(const PicaProg *p, bool exact, const float in[4][4], double out[3][4]);

#endif
