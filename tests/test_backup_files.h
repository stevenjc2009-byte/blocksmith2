#ifndef TEST_BACKUP_FILES_H
#define TEST_BACKUP_FILES_H

#include <stddef.h>
#include <stdint.h>

/* Making and removing one folder, on Windows or not. */
#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#define RM_DIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MAKE_DIR(p) mkdir((p), 0777)
#define RM_DIR(p) rmdir(p)
#endif

/* Plain file helpers for test_save_backup.c (moved out of it, 400-line
 * rule, row 5-04): folders and files on the PC under build-host. */

int is_dir(const char *path);              /* a folder that opens? */
void wipe(const char *path);               /* path, and all in it, gone */
int file_write(const char *path, const uint8_t *buf, size_t n);
long file_read(const char *path, uint8_t *buf, size_t cap); /* bytes read, or -1 */
int names_in(const char *dir);             /* names in dir, or -1 */

#endif
