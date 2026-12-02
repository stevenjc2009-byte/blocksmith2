#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pica_sim.h"

static int find(const PicaProg *p, const char *name)
{
    int i;

    for (i = 0; i < p->regs; i++) {
        if (strcmp(p->names[i], name) == 0)
            return i;
    }
    return -1;
}

static int find_or_add(PicaProg *p, const char *name)
{
    int i = find(p, name);

    if (i >= 0 || p->regs >= PICA_REGS)
        return i;
    snprintf(p->names[p->regs], sizeof p->names[0], "%s", name);
    return p->regs++;
}

/* "-name[2].xyzw": the register and what comes after the dot. */
static int operand(PicaProg *p, const char *s, bool *neg, char dots[8])
{
    char name[16];
    int n = 0, row = 0, reg;

    *neg = *s == '-';
    s += *neg;
    while (n < 15 && isalnum((unsigned char)*s))
        name[n++] = *s++;
    name[n] = 0;
    if (*s == '[') {
        row = atoi(s + 1);
        while (*s && *s != ']')
            s++;
        s++;
    }
    snprintf(dots, 8, "%.7s", *s == '.' ? s + 1 : "xyzw");
    if (name[0] == 'r' && isdigit((unsigned char)name[1]))
        reg = find_or_add(p, name);
    else
        reg = find(p, name);
    return reg < 0 ? -1 : reg + row;
}

static int lane(char c)
{
    return c == 'x' ? 0 : c == 'y' ? 1 : c == 'z' ? 2 : 3;
}

static bool add_op(PicaProg *p, const char *name, char *args)
{
    PicaOp *o;
    char *tok[4], *c, dots[8];
    bool neg;
    int n = 0, i, k;

    for (c = strtok(args, ", \t\r\n"); c && n < 4; c = strtok(NULL, ", \t\r\n"))
        tok[n++] = c;
    if (n < 2 || p->ops >= PICA_OPS)
        return false;
    o = &p->op[p->ops++];
    memset(o, 0, sizeof *o);
    snprintf(o->name, sizeof o->name, "%.7s", name);
    o->dst = operand(p, tok[0], &neg, dots);
    if (o->dst < 0)
        return false;
    for (i = 0; dots[i]; i++)
        o->mask[lane(dots[i])] = true;
    for (i = 1; i < n; i++) {
        PicaSrc *s = &o->src[i - 1];
        int len;

        s->reg = operand(p, tok[i], &s->neg, dots);
        if (s->reg < 0)
            return false;
        len = (int)strlen(dots);
        for (k = 0; k < 4; k++)
            s->sel[k] = lane(dots[k < len ? k : len - 1]);
    }
    return true;
}

bool pica_load(PicaProg *p, const char *path)
{
    FILE *f = fopen(path, "rb");
    char line[256], word[32], a[16];
    bool ok = f != NULL, in_proc = false;

    memset(p, 0, sizeof *p);
    while (ok && fgets(line, sizeof line, f)) {
        char *at = strchr(line, ';');
        double v[4];

        if (at)
            *at = 0;
        if (sscanf(line, " %31s", word) != 1)
            continue;
        if (word[0] != '.' && in_proc) {
            if (strcmp(word, "end") == 0)
                in_proc = false;
            else
                ok = add_op(p, word, strstr(line, word) + strlen(word));
        } else if (strcmp(word, ".proc") == 0) {
            in_proc = true;
        } else if (strcmp(word, ".end") != 0) {
            int r;

            /* .fvec name or name[4], .constf name(x, y, z, w), .out and
             * .alias name what */
            ok = sscanf(line, " %*s %15[a-z0-9]", a) == 1 && (r = find_or_add(p, a)) >= 0;
            at = strchr(line, '[');
            if (ok && at)
                p->regs += atoi(at + 1) - 1;
            at = strchr(line, '(');
            if (ok && at) {
                ok = sscanf(at, "(%lf, %lf, %lf, %lf)", &v[0], &v[1], &v[2], &v[3]) == 4;
                memcpy(p->start[r], v, sizeof v);
            }
            ok = ok && p->regs < PICA_REGS;
        }
    }
    if (f)
        fclose(f);
    return ok && p->ops > 0;
}

bool pica_set(PicaProg *p, const char *name, int row, const float v[4])
{
    int r = find(p, name), k;

    if (r < 0)
        return false;
    for (k = 0; k < 4; k++)
        p->start[r + row][k] = v[k];
    return true;
}

/* The PICA200's numbers: 17 bits counting the first. */
static double keep(double v, bool exact)
{
    int e;

    if (exact || v == 0.0 || !isfinite(v))
        return v;
    v = frexp(v, &e);
    return ldexp(floor(v * 131072.0 + 0.5), e - 17);
}

static double one(const char *n, double a, double b, double c, double first, double dot, bool exact)
{
    if (strcmp(n, "mov") == 0)
        return a;
    if (strcmp(n, "mul") == 0)
        return a * b;
    if (strcmp(n, "add") == 0)
        return a + b;
    if (strcmp(n, "mad") == 0)
        return keep(a * b, exact) + c;
    if (strcmp(n, "max") == 0)
        return a > b ? a : b;
    if (strcmp(n, "min") == 0)
        return a < b ? a : b;
    if (strcmp(n, "flr") == 0)
        return floor(a);
    if (strcmp(n, "rsq") == 0)
        return 1.0 / sqrt(first);
    if (strcmp(n, "rcp") == 0)
        return 1.0 / first;
    return n[0] == 'd' ? dot : NAN; /* not known: the checks go red */
}

void pica_run(const PicaProg *p, bool exact, const float in[4][4], double out[3][4])
{
    static const char *const ins[4] = { "inpos", "intc0", "inclr", "intorch" };
    static const char *const outs[3] = { "outpos", "outtc0", "outclr" };
    static double r[PICA_REGS][4];
    int i, k, j;

    for (i = 0; i < PICA_REGS; i++) {
        for (k = 0; k < 4; k++)
            r[i][k] = keep(p->start[i][k], exact);
    }
    for (i = 0; i < 4; i++) {
        for (k = 0; k < 4; k++)
            r[find(p, ins[i])][k] = keep(in[i][k], exact);
    }
    for (i = 0; i < p->ops; i++) {
        const PicaOp *o = &p->op[i];
        double s[3][4], d[4], dot = 0.0;

        for (j = 0; j < 3; j++) {
            for (k = 0; k < 4; k++) {
                s[j][k] = r[o->src[j].reg][o->src[j].sel[k]];
                if (o->src[j].neg)
                    s[j][k] = -s[j][k];
            }
        }
        if (strncmp(o->name, "dp", 2) == 0) {
            int lanes = o->name[2] == '3' ? 3 : 4;

            if (o->name[2] == 'h')
                s[0][3] = 1.0;
            for (k = 0; k < lanes; k++)
                dot = keep(dot + keep(s[0][k] * s[1][k], exact), exact);
        }
        for (k = 0; k < 4; k++)
            d[k] = one(o->name, s[0][k], s[1][k], s[2][k], s[0][0], dot, exact);
        for (k = 0; k < 4; k++) {
            if (o->mask[k])
                r[o->dst][k] = keep(d[k], exact);
        }
    }
    for (i = 0; i < 3; i++)
        memcpy(out[i], r[find(p, outs[i])], sizeof out[i]);
}
