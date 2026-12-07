#include "save.h"
#include "save_io.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>

/* bugs-3: a folder written beside the old one (dir.new), then swapped in,
 * so the old copy stays whole until the new one is written and checked. */

int g_save_fail_after = -1;
bool g_save_fail_dead = false;
bool g_save_fail_once = false;
static int s_ops;
SaveCost g_save_cost;

void save_fail_reset(void)
{
    s_ops = 0;
}

bool save_op_fail(void)
{
    if (g_save_fail_after < 0)
        return false;
    if (g_save_fail_once)
        return s_ops++ == g_save_fail_after;
    return s_ops++ >= g_save_fail_after;
}

bool save_stopped(void)
{
    return g_save_fail_dead && g_save_fail_after >= 0 && s_ops > g_save_fail_after;
}

bool save_rename_dir(const char *from, const char *to)
{
    return !save_op_fail() && rename(from, to) == 0;
}

static bool with(char out[SAVE_PATH_MAX], const char *dir, const char *suffix)
{
    int n = snprintf(out, SAVE_PATH_MAX, "%s%s", dir, suffix);

    return n > 0 && n < SAVE_PATH_MAX;
}

static bool is_dir_path(const char *path)
{
    DIR *d = opendir(path);

    if (d == NULL)
        return false;
    closedir(d);
    return true;
}

/* dir has a world.dat or a world.dat.tmp. */
static bool has_world(const char *dir)
{
    static const char *const name[2] = {"world.dat", "world.dat.tmp"};
    char p[SAVE_PATH_MAX];
    int i;

    for (i = 0; i < 2; i++) {
        FILE *f;

        if (!save_join(p, dir, name[i]))
            return false;
        f = fopen(p, "rb");
        if (f != NULL) {
            fclose(f);
            return true;
        }
    }
    return false;
}

/* Every folder inside dir (one level) with what is in it: a stray folder
 * where a file belongs must not keep the whole folder from going. */
static void delete_subdirs(const char *dir)
{
    char names[8][SAVE_PATH_MAX], sub[SAVE_PATH_MAX];
    DIR *d = opendir(dir);
    struct dirent *e;
    int n = 0, i;

    if (d == NULL)
        return;
    while ((e = readdir(d)) != NULL && n < 8)
        if (e->d_name[0] != '.' && strlen(e->d_name) < SAVE_PATH_MAX - 1 &&
            save_join(sub, dir, e->d_name) && is_dir_path(sub))
            strcpy(names[n++], e->d_name);
    closedir(d);
    for (i = 0; i < n; i++)
        if (save_join(sub, dir, names[i]) && is_dir_path(sub))
            save_dir_delete(sub);
}

bool save_stage_delete(const char *dir)
{
    save_under_delete(dir);
    delete_subdirs(dir);
    return save_dir_delete(dir);
}

bool save_stage_begin(const char *target, char stage[SAVE_PATH_MAX])
{
    return with(stage, target, ".new") && save_stage_delete(stage) && save_make_dirs(stage);
}

bool save_stage_swap(const char *stage, const char *target)
{
    char old[SAVE_PATH_MAX];
    bool had;

    if (!with(old, target, ".old") || !save_stage_delete(old))
        return false;
    had = is_dir_path(target);
    if (had && !save_rename_dir(target, old))
        return false;
    if (!save_rename_dir(stage, target)) {
        if (had)
            save_rename_dir(old, target); /* back: the old copy is whole */
        return false;
    }
    if (save_op_fail()) /* a cut here leaves old/: recover sweeps it */
        return true;
    save_stage_delete(old);
    return true;
}

void save_stage_recover(const char *target)
{
    char stage[SAVE_PATH_MAX], old[SAVE_PATH_MAX];

    if (!with(stage, target, ".new") || !with(old, target, ".old"))
        return;
    if (!has_world(target)) {
        /* cut between the two renames, or the target is gone: the finished
         * new copy first (its world.dat is written last), else the old */
        if (has_world(stage)) {
            save_stage_delete(target);
            if (save_rename_dir(stage, target))
                save_stage_delete(old);
        } else if (has_world(old)) {
            save_stage_delete(target);
            if (save_rename_dir(old, target))
                save_stage_delete(stage);
        }
    }
    if (has_world(target)) {
        save_stage_delete(stage); /* a copy cut short, or one never swapped in */
        save_stage_delete(old);
    }
}

/* Every dir.new and dir.old in parent: the folder dir put right (at most
 * RECOVER_MAX in one go: names are collected first, the folder changes
 * while it is read). */
#define RECOVER_MAX 16
void save_stage_recover_all(const char *parent)
{
    char names[RECOVER_MAX][SAVE_PATH_MAX], target[SAVE_PATH_MAX];
    DIR *d = opendir(parent);
    struct dirent *e;
    int n = 0, i;

    if (d == NULL)
        return;
    while ((e = readdir(d)) != NULL && n < RECOVER_MAX) {
        size_t len = strlen(e->d_name);

        if (len > 4 && len < SAVE_PATH_MAX - 1 &&
            (strcmp(e->d_name + len - 4, ".new") == 0 || strcmp(e->d_name + len - 4, ".old") == 0)) {
            memcpy(names[n], e->d_name, len - 4);
            names[n][len - 4] = '\0';
            n++;
        }
    }
    closedir(d);
    for (i = 0; i < n; i++)
        if (save_join(target, parent, names[i]))
            save_stage_recover(target);
}
