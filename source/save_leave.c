#include "save_leave.h"
#include "save_io.h"
#include "save_signs.h"

/* The world left by rift, packed then written (save_leave.h). */

void save_leave_take(SaveJob *j, World *w, const Creatures *cs, const Rides *rides, SaveWorld *here)
{
    j->n = 0;
    j->failed = 0;
    save_job_take_dim(j, w, cs, rides, here);
    save_signs_job_add(j, &w->signs, here);
}

bool save_leave_end(SaveJob *j)
{
    int i;

    for (i = 0; i < j->n; i++) {
        SaveJobFile *f = &j->file[i];

        if (!f->written && f->data != NULL && save_write_file(f->path, f->data, f->n)) {
            f->written = true;
            j->failed--;
        }
        f->chunk = false; /* its slot is another world's now */
    }
    return save_job_end(j, NULL);
}
