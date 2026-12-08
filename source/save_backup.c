#include "save.h"
#include "save_achieve.h"
#include "save_boxes.h"
#include "save_creatures.h"
#include "save_map.h"
#include "save_signs.h"
#include "save_armor.h"
#include "save_stats.h"
#include "save_vehicles.h"
#include "save_waypoints.h"
#include "save_io.h"
#include "save_region.h"
#include "dim.h"
#include "under_link.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* World backups (roadmap row 2-07, save.h): a world's files copied to its
 * backup folder, and back. */

/* Every file copied goes through here, one at a time (a chunk file is the
 * biggest there is, but for map.dat, which gets a buffer of its own while it
 * is copied). */
static uint8_t s_copy[SAVE_CHUNK_FILE_MAX];
_Static_assert(SAVE_BOXES_MAX <= SAVE_CHUNK_FILE_MAX && SAVE_CREATURES_MAX <= SAVE_CHUNK_FILE_MAX &&
                   SAVE_SIGNS_MAX <= SAVE_CHUNK_FILE_MAX,
               "every file fits s_copy");
_Static_assert(SAVE_STATS_SIZE <= SAVE_CHUNK_FILE_MAX, "stats.dat fits s_copy");
_Static_assert(SAVE_WP_SIZE <= SAVE_CHUNK_FILE_MAX, "waypoints.dat fits s_copy");

/* OPT-14: a chunk file is checked by unpacking it here, as the game
 * would (its runs, then the shaped cells' states, shp-). */
static Chunk s_check;

/* Is buf (n bytes) a whole file of the kind its name (arg) says, as the
 * game would take it: world.dat, name.dat and a chunk file (for the chunk
 * in its name) unpack. */
static bool whole(const uint8_t *buf, long n, void *arg)
{
    const char *name = arg;
    char word[WORLDNAME_SIZE];
    SaveInfo info;
    int cx, cz;

    if (strcmp(name, "world.dat") == 0)
        return n >= 0 && save_info_unpack(buf, (size_t)n, &info);
    if (strcmp(name, "name.dat") == 0)
        return n == SAVE_NAME_SIZE && save_name_unpack(buf, word);
    if (strcmp(name, "boxes.dat") == 0) /* row 5-09 */
        return save_boxes_ok(buf, n);
    if (strcmp(name, "creatures.dat") == 0) /* row 6-01 */
        return save_creatures_ok(buf, n);
    if (strcmp(name, "vehicles.dat") == 0) /* row 6-06c */
        return save_vehicles_ok(buf, n);
    if (strcmp(name, "signs.dat") == 0) /* row 7-10 */
        return save_signs_ok(buf, n);
    if (strcmp(name, "map.dat") == 0) /* row 7-04 */
        return save_map_ok(buf, n);
    if (strcmp(name, "armor.dat") == 0) /* PLAY-1 */
        return save_armor_ok(buf, n);
    if (strcmp(name, "stats.dat") == 0) /* row 7-06 */
        return save_stats_ok(buf, n);
    if (strcmp(name, "achievements.dat") == 0) /* row 7-07 */
        return save_achieve_ok(buf, n);
    if (strcmp(name, "waypoints.dat") == 0) /* UI-1 */
        return save_waypoints_ok(buf, n);
    if (strcmp(name, "under.dat") == 0) { /* und- (row 9-21) */
        UnderLink l;

        return under_link_unpack(buf, n, &l);
    }
    /* OPT-14: unpacked, not its runs' length == the rest, which dropped
     * every chunk with a shaped cell (its states follow the runs) */
    return save_chunk_name_parse(name, &cx, &cz) && save_chunk_unpack(buf, n, cx, cz, &s_check);
}

static bool exists(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (f == NULL)
        return false;
    fclose(f);
    return true;
}

/* from/name (or from/name.tmp, as the game reads it) to to/name, if either
 * is whole; false only if it could not be written. */
static bool copy_file(const char *from, const char *to, const char *name)
{
    char src[SAVE_PATH_MAX], dst[SAVE_PATH_MAX];
    uint8_t *buf = s_copy;
    size_t cap = sizeof s_copy;
    long n;
    bool ok;

    if (!save_join(src, from, name) || !save_join(dst, to, name))
        return false;
    if (strcmp(name, "map.dat") == 0) { /* row 7-04: up to SAVE_MAP_FILE_MAX, more than a chunk */
        cap = SAVE_MAP_FILE_MAX;
        buf = malloc(cap);
        if (buf == NULL)
            return false;
    }
    n = save_read_file(src, buf, cap, whole, (void *)name);
    ok = n < 0 || save_write_file(dst, buf, (size_t)n);
    if (buf != s_copy)
        free(buf);
    return ok;
}

/* Copy from's name.dat, chunk and region files to to (world.dat is the caller's,
 * last). One there only as <name>.tmp (a save cut short) is copied from
 * that; other files are left. False if any could not be written. */
static bool copy_files(const char *from, const char *to)
{
    char name[SAVE_PATH_MAX], plain[SAVE_PATH_MAX], dst[SAVE_PATH_MAX];
    DIR *d = opendir(from);
    struct dirent *e;
    bool ok = true;
    int cx, cz;
    bool tmp;

    if (d == NULL)
        return false;
    while ((e = readdir(d)) != NULL) {
        size_t n = strlen(e->d_name);

        if (n >= sizeof name)
            continue;
        memcpy(name, e->d_name, n + 1);
        if (n > 4 && strcmp(name + n - 4, ".tmp") == 0) {
            name[n - 4] = '\0';
            /* the file itself is there too: copied when its name comes */
            if (!save_join(plain, from, name) || exists(plain))
                continue;
        }
        n = strlen(name);
        if (n > 4 && strcmp(name + n - 4, ".tmp") == 0)
            continue;
        if (strcmp(name, "name.dat") == 0 || strcmp(name, "boxes.dat") == 0 ||
            strcmp(name, "creatures.dat") == 0 || strcmp(name, "vehicles.dat") == 0 ||
            strcmp(name, "signs.dat") == 0 || strcmp(name, "map.dat") == 0 ||
            strcmp(name, "armor.dat") == 0 || strcmp(name, "stats.dat") == 0 || strcmp(name, "achievements.dat") == 0 ||
            strcmp(name, "under.dat") == 0 || strcmp(name, "waypoints.dat") == 0 || save_chunk_name_parse(name, &cx, &cz))
            ok = copy_file(from, to, name) && ok;
        else if (save_region_name_parse(name, &cx, &cz, &tmp) && /* OPT-14 */
                 save_join(plain, from, name) && save_join(dst, to, name))
            ok = save_region_copy(plain, dst, cx, cz) && ok;
    }
    closedir(d);
    return ok;
}

bool save_under_delete(const char *dir)
{
    char under[SAVE_PATH_MAX];
    bool ok = true;
    int k;

    for (k = 1; k < DIM_COUNT; k++) /* DIM-5: every dimension's folder, not only under/ */
        ok = save_join(under, dir, dim_info(k)->folder) && save_dir_delete(under) && ok;
    return ok;
}

/* und- (row 9-21): from's folder for dimension k (under/ the underworld's
 * files), if it has one, copied to to's, any there before gone first. */
static bool copy_dim(const char *from, const char *to, int k)
{
    char a[SAVE_PATH_MAX], b[SAVE_PATH_MAX];
    DIR *d;

    if (!save_join(a, from, dim_info(k)->folder) || !save_join(b, to, dim_info(k)->folder))
        return false;
    save_dir_delete(b);
    d = opendir(a);
    if (d == NULL)
        return true; /* never there */
    closedir(d);
    return save_make_dirs(b) && copy_files(a, b);
}

/* DIM-5: every dimension's folder (copy_dim()). */
static bool copy_under(const char *from, const char *to)
{
    bool ok = true;
    int k;

    for (k = 1; k < DIM_COUNT; k++)
        ok = copy_dim(from, to, k) && ok;
    return ok;
}

static bool dirs(const char *root, int id, char world[SAVE_PATH_MAX], char backup[SAVE_PATH_MAX])
{
    return id >= 1 && id <= SAVE_WORLDS_MAX && save_world_dir(world, root, id) &&
           save_backup_dir(backup, root, id);
}

/* Does dir hold a world.dat that reads? */
static bool dir_reads(const char *dir)
{
    char path[SAVE_PATH_MAX];

    return save_join(path, dir, "world.dat") &&
           save_read_file(path, s_copy, SAVE_INFO_SIZE, whole, "world.dat") >= 0;
}

bool save_backup_exists(const char *root, int id)
{
    char world[SAVE_PATH_MAX], backup[SAVE_PATH_MAX];

    return dirs(root, id, world, backup) && dir_reads(backup);
}

/* bugs-3: from's files into a new folder beside the target (target.new),
 * world.dat last; only a whole copy that reads is swapped in for the old
 * one. Any failure: the new folder goes (unless the power did), the target
 * stays as it was. */
static bool refill(const char *from, const char *target)
{
    char stage[SAVE_PATH_MAX];
    bool ok = save_stage_begin(target, stage) && copy_files(from, stage) &&
              copy_under(from, stage) && copy_file(from, stage, "world.dat") &&
              dir_reads(stage) && save_stage_swap(stage, target);

    if (!ok && !save_stopped())
        save_stage_delete(stage);
    return ok;
}

void save_backup_recover(const char *root)
{
    char dir[SAVE_PATH_MAX];

    if (save_join(dir, root, "worlds"))
        save_stage_recover_all(dir);
    if (save_join(dir, root, "backups"))
        save_stage_recover_all(dir);
}

bool save_backup_make(const char *root, int id)
{
    char world[SAVE_PATH_MAX], backup[SAVE_PATH_MAX];

    if (!dirs(root, id, world, backup) || !save_world_exists(root, id))
        return false;
    return refill(world, backup) && save_backup_exists(root, id);
}

bool save_backup_restore(const char *root, int id)
{
    char world[SAVE_PATH_MAX], backup[SAVE_PATH_MAX];

    if (!dirs(root, id, world, backup) || !save_backup_exists(root, id))
        return false;
    return refill(backup, world) && save_world_exists(root, id);
}

bool save_backup_delete(const char *root, int id)
{
    char world[SAVE_PATH_MAX], backup[SAVE_PATH_MAX];

    if (!dirs(root, id, world, backup))
        return false;
    save_under_delete(backup); /* und-: its folder first, or the backup's will not go */
    return save_dir_delete(backup);
}
