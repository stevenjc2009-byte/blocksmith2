#ifndef SAVE_IO_H
#define SAVE_IO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "save.h"

/* The file helpers save_files.c, save_worlds.c and save_backup.c share
 * (save.h is what the game uses). */

/* "<a>/<b>" into out; false if it does not fit. */
bool save_join(char out[SAVE_PATH_MAX], const char *a, const char *b);

/* World id's folder, "<root>/worlds/<id>"; false if it does not fit. */
bool save_world_dir(char out[SAVE_PATH_MAX], const char *root, int id);

/* World id's backup folder, "<root>/backups/<id>"; false if it does not
 * fit. */
bool save_backup_dir(char out[SAVE_PATH_MAX], const char *root, int id);

/* Make path and every folder above it (mkdir failing because one is
 * already there is fine); true if path is a folder afterwards. */
bool save_make_dirs(const char *path);

/* Remove the files in dir, going over it until a pass finds nothing to
 * remove (a card may skip names removed while it lists). keep_world
 * keeps world.dat and world.dat.tmp; without it they go first, so from
 * then on nothing in dir reads as a world. */
void save_dir_clear(const char *dir, bool keep_world);

/* save_dir_clear(dir, false), then the folder. True if it is gone
 * afterwards. */
bool save_dir_delete(const char *dir);

/* und- (row 9-21): dir's under/ folder (the underworld's, under_link.h)
 * deleted with its files; true if it is gone afterwards. */
bool save_under_delete(const char *dir);

/* bugs-3 (save_stage.c): a folder is written as dir.new, checked, then
 * swapped in for dir, so the old one stays whole until then. */
bool save_stage_begin(const char *target, char stage[SAVE_PATH_MAX]); /* dir.new, empty */
bool save_stage_swap(const char *stage, const char *target);          /* dir -> dir.old, stage -> dir */
bool save_stage_delete(const char *dir);                              /* a staged folder and its under/ */
void save_stage_recover(const char *target);     /* put right a swap cut short */
void save_stage_recover_all(const char *parent); /* every dir.new / dir.old in parent */
bool save_rename_dir(const char *from, const char *to);

/* Test hook: from the n-th write or folder rename on, every one fails
 * (g_save_fail_after = n after save_fail_reset(); -1 is off). dead makes
 * it a power cut: save_stopped() then holds and the clean-up must not
 * run either. */
extern int g_save_fail_after;
extern bool g_save_fail_dead;
extern bool g_save_fail_once; /* only the n-th one fails, the rest work */
void save_fail_reset(void);
bool save_op_fail(void);
bool save_stopped(void);

/* OPT-14: what the save code asked of the card, counted (a test sets it to
 * zero, saves, and reads it): files opened (or tried), removed, renamed,
 * folders listed, and the bytes written and read. */
typedef struct {
    long opens, removes, renames, dirs;
    long long wrote, read;
} SaveCost;
extern SaveCost g_save_cost;

/* Write n bytes to path by way of path.tmp. */
bool save_write_file(const char *path, const void *data, size_t n);

/* path, or path.tmp, whichever first reads (at most cap bytes into buf)
 * and passes ok(): how many bytes, or -1 if neither does. */
long save_read_file(const char *path, uint8_t *buf, size_t cap,
                    bool (*ok)(const uint8_t *buf, long n, void *arg), void *arg);

#endif
