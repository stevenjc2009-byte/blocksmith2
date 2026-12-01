#include "qr.h"

/* The standard's four penalty rules, for choosing a code's mask. */

static bool at(const QrCode *q, int i, int j, bool row)
{
    return row ? qr_dark(q, j, i) : qr_dark(q, i, j);
}

/* Rules 1 and 3 along one row (row true) or column i: runs of five or
 * more, and the finder-like 1011101 with four light modules beside it. */
static int line_score(const QrCode *q, int i, bool row)
{
    static const int pat[11] = { 1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0 }; /* and its reverse */
    int n = q->size, run = 1, score = 0, j, k;

    for (j = 1; j < n; j++) {
        if (at(q, i, j, row) == at(q, i, j - 1, row)) {
            run++;
            if (run == 5)
                score += 3;
            else if (run > 5)
                score++;
        } else {
            run = 1;
        }
    }
    for (j = -4; j + 11 <= n + 4; j++) { /* the quiet zone counts as light */
        bool fwd = true, rev = true;

        for (k = 0; k < 11; k++) {
            fwd = fwd && at(q, i, j + k, row) == (bool)pat[k];
            rev = rev && at(q, i, j + k, row) == (bool)pat[10 - k];
        }
        if (fwd)
            score += 40;
        if (rev)
            score += 40;
    }
    return score;
}

int qr_penalty(const QrCode *q)
{
    int n = q->size, score = 0, dark = 0, x, y, steps;

    for (y = 0; y < n; y++) {
        score += line_score(q, y, true) + line_score(q, y, false);
        for (x = 0; x < n; x++) {
            bool c = qr_dark(q, x, y);

            dark += c;
            if (qr_dark(q, x + 1, y) == c && qr_dark(q, x, y + 1) == c &&
                qr_dark(q, x + 1, y + 1) == c && x + 1 < n && y + 1 < n)
                score += 3; /* a 2 x 2 block */
        }
    }
    steps = dark * 100 / (n * n) - 50;
    steps = (steps < 0 ? -steps : steps) / 5;
    return score + 10 * steps;
}
