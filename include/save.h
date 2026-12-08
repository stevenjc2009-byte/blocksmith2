#ifndef SAVE_H
#define SAVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bag.h"
#include "chunk.h"
#include "gamemode.h"
#include "hotbar.h"
#include "save_pend.h"
#include "weather.h"
#include "world.h"
#include "worldname.h"

/* Saving and loading worlds (roadmap row 2-04, kickoff P-9). Plain C file
 * calls (stdio and dirent), no 3DS calls, so the PC tests run it on a
 * folder of their own. Packing is in save.c, the SD card in save_files.c.
 *
 * Everything lives under one root folder (SAVE_ROOT on the SD card):
 *   settings.dat               the view distance and the world played last
 *   worlds/<n>/world.dat       world n's seed, where the player stands and
 *                              looks, the hotbar, the time of day, the
 *                              weather, the game mode and death rule,
 *                              the bag, health and food, and how
 *                              many each slot holds
 *   worlds/<n>/name.dat        world n's name, if it was given one
 *   worlds/<n>/r<rx>z<rz>.reg  the changed chunks of world n's region
 *                              (rx, rz), 4 by 4 chunks (OPT-14, save_region.h)
 *   worlds/<n>/x<cx>z<cz>.chk  chunk (cx, cz) as v0.3.1 kept it, read until
 *                              its region file is next written, then gone
 *   backups/<n>/               world n's backup (row 2-07): its world.dat,
 *                              name.dat and chunk files as they were
 * Only chunks that were changed get a file: every other chunk is made again
 * from the seed, the same every time. Worlds are numbered from 1; a new
 * world takes the lowest number with no folder.
 *
 * Every file starts with a 4-letter mark and a version and ends with a
 * CRC-32 of everything before it. It is written whole to <name>.tmp first,
 * then put in place of the old file (the old one removed, then the new one
 * renamed: the 3DS's SD card cannot rename over a file). Reading takes
 * <name>, or <name>.tmp when <name> is missing or damaged, so a save cut
 * short (power gone, card pulled) leaves the last good copy readable. A
 * chunk file that cannot be read counts as never saved: that chunk comes
 * back as the seed made it. */

#define SAVE_ROOT "sdmc:/3ds/blocksmith2"
#define SAVE_PATH_MAX 160
#define SAVE_WORLDS_MAX 9999         /* world numbers 1 .. SAVE_WORLDS_MAX */
#define SAVE_AUTOSAVE_MS 180000u     /* autosave every 3 minutes */

#define SAVE_CHUNK_BLOCKS (WORLD_HEIGHT * CHUNK_SIZE * CHUNK_SIZE)
/* A chunk's blocks, packed: runs of one block, each 2 bytes (how many, 1 to
 * 255, then the block), in the order they are kept in memory ([y][z][x]).
 * At worst every block differs from the one before: 2 bytes each. */
#define SAVE_RLE_MAX (2 * SAVE_CHUNK_BLOCKS)

#define SAVE_INFO_SIZE 185    /* world.dat (version 12, MECH-1/27: difficulty and rules) */
#define SAVE_INFO_SIZE_V11 183 /* world.dat saved before MECH-1 (version 11, sto-: experience) */
#define SAVE_INFO_SIZE_V10 179 /* world.dat saved before sto- (version 10, overnight 11-30: ids in 16 bits) */
#define SAVE_INFO_SIZE_V9 143 /* world.dat saved before overnight 11-30 (version 9, row 5-10) */
#define SAVE_INFO_SIZE_V8 130 /* world.dat saved before row 5-10 (version 8, row 5-09; version 7, row 5-05, the same) */
#define SAVE_INFO_SIZE_V6 94  /* world.dat saved before row 5-05 */
#define SAVE_INFO_SIZE_V5 88  /* world.dat saved before row 5-04 */
#define SAVE_INFO_SIZE_V4 61  /* world.dat saved before row 5-02 */
#define SAVE_INFO_SIZE_V3 59  /* world.dat saved before row 5-01 */
#define SAVE_INFO_SIZE_V2 50  /* world.dat saved before row 3-06 */
#define SAVE_INFO_SIZE_V1 46  /* world.dat saved before row 3-02 */
#define SAVE_SETTINGS_SIZE 56 /* settings.dat (version 7, row 7-09) */
#define SAVE_SETTINGS_SIZE_V6 49 /* settings.dat saved before row 7-09 (row 7-12) */
#define SAVE_SETTINGS_SIZE_V5 33 /* settings.dat saved before row 7-12 (row 7-13) */
#define SAVE_SETTINGS_SIZE_V4 30 /* settings.dat saved before row 7-13 (row 7-08) */
#define SAVE_SETTINGS_SIZE_V3 28 /* settings.dat saved before row 7-08 */
#define SAVE_SETTINGS_SIZE_V2 21 /* settings.dat saved before row 7-03 */
#define SAVE_SETTINGS_SIZE_V1 17 /* settings.dat saved before row 7-02 */
#define SAVE_NAME_SIZE 28     /* name.dat */
#define SAVE_CHUNK_HEAD 20    /* a chunk file before its runs */
/* The biggest: shp- adds the cells' states after the runs (save_shape.h:
 * 2 + 3 * CHUNK_STATE_MAX bytes at most). */
#define SAVE_CHUNK_FILE_MAX (SAVE_CHUNK_HEAD + SAVE_RLE_MAX + 2 + 3 * CHUNK_STATE_MAX + 4)

/* What world.dat holds. */
typedef struct {
    uint32_t seed;
    float x, y, z;                /* the player's feet (player.h) */
    float yaw, pitch;             /* where the camera looks (camera.h) */
    uint16_t hotbar[HOTBAR_SLOTS]; /* each slot's block or item (overnight 11-30: past 255) */
    uint8_t chosen;               /* the chosen slot */
    float daytime;                /* the time of day, 0 .. 1 (sky.h) */
    Weather weather;              /* raining, left and rng are kept (weather.h) */
    GameRules rules;              /* the game mode and death rule (gamemode.h) */
    uint16_t bag[BAG_SLOTS];      /* each bag slot's block or item (row 5-02, bag.h) */
    uint8_t health, food;         /* 0 .. SURVIVAL_MAX (row 5-04, survival.h) */
    float hunger;                 /* seconds towards the next food lost */
    uint8_t hotbar_count[HOTBAR_SLOTS]; /* how many each slot holds (row 5-05) */
    uint8_t bag_count[BAG_SLOTS];
    uint8_t bed;                  /* 1: a bed to come back to (row 5-10, survival.h) */
    int bed_x, bed_y, bed_z;      /* that bed's half L was pressed on; 0 with none */
    uint16_t xp_level, xp_points; /* sto-: experience (xp.h); 0 before version 11 */
    uint8_t diff, rules_off;      /* MECH-1/27 (mech_rules.h): the difficulty, the rules switched off; NORMAL, none before version 12 */
    uint8_t version;              /* the version read; save_info_pack() ignores it */
} SaveInfo;

/* What settings.dat holds (row 7-02: the settings screen's rows, settings.h). */
#define SAVE_VOLUME_MAX 10
#define SAVE_LOOK_MIN 1
#define SAVE_LOOK_MAX 10
#define SAVE_LOOK_DEFAULT 5
#define SAVE_KEY_ACTIONS 10 /* actions a button can be given (row 7-03, keymap.h) */
#define SAVE_KEY_ACTIONS_V4 8 /* ...before row 7-13 added the hotbar's two */
#define SAVE_KEY_ACTIONS_V3 7 /* ...before row 7-08 added the camera view */
#define SAVE_KEY_BUTTONS 12 /* buttons they can be given (row 7-13: ZL and ZR too) */
#define SAVE_KEY_BUTTONS_V4 10 /* ...before row 7-13 */
#define SAVE_CAMERA_MODES 3 /* row 7-08: first person, behind, in front (camview.h) */
#define SAVE_PACK_MAX 16    /* a texture pack's name's most characters (row 7-12, texpack.h) */
#define SAVE_OUTFIT_PARTS 7 /* row 7-09: the look's choices (OUTFIT_PARTS, outfit.h) */
typedef struct {
    int view;          /* the view distance, STREAM_VIEW_MIN .. STREAM_VIEW_MAX_NEW */
    int last;          /* the world played last, 0 for none */
    int music, sound;  /* volumes, 0 .. SAVE_VOLUME_MAX */
    int look;          /* look speed, SAVE_LOOK_MIN .. SAVE_LOOK_MAX */
    bool fps, invert;  /* the frame counter shown; up and down looking swapped */
    bool speed;        /* NEW 3DS SPEED (row 7-13, n3ds.h) */
    bool overlap;      /* OPT-3: OVERLAP (gpu.h) */
    uint8_t keys[SAVE_KEY_ACTIONS]; /* each action's button (row 7-03, keymap.h) */
    int camera;        /* row 7-08: the camera view, 0 .. SAVE_CAMERA_MODES - 1 */
    char pack[SAVE_PACK_MAX + 1];   /* the texture pack in use, "" for the game's own (row 7-12) */
    uint8_t outfit[SAVE_OUTFIT_PARTS]; /* row 7-09: the player's look (outfit.h) */
    uint8_t hints;     /* FEAT-1: the first-time hints seen (hints.h); in prefs.dat (save_prefs.h) */
    uint8_t big_text;  /* FEAT-2: LARGE TEXT on (1) or off; in prefs.dat */
    uint8_t fov;       /* FEAT-11: FIELD OF VIEW, degrees; in prefs.dat */
    uint8_t dead;      /* FEAT-3: the C-stick's DEAD ZONE; in prefs.dat */
} SaveSettings;

/* A set of chunk positions: which chunks of a world have a file. */
typedef struct {
    int32_t *xz;   /* cap pairs (cx, cz) */
    uint8_t *used; /* cap flags: that pair is in the set */
    int count, cap;
} SaveChunkSet;

/* An open world folder. store hands it to the world (world_set_store()),
 * so chunks come from their files as they load and changed chunks go to
 * their files as they are put away; its ctx points at this SaveWorld, which
 * must stay where it is while open. */
typedef struct SaveWorld {
    char dir[SAVE_PATH_MAX]; /* the world's folder */
    int id;                  /* its number */
    SaveChunkSet saved;      /* chunks with a file */
    /* OPT-14: chunks with a v0.3.1 file of their own not yet put in their
     * region file (save_region.h), and the regions that may have a file. */
    SaveChunkSet legacy, regions;
    SavePendTable pend; /* OPT-14b: changed chunks put away, not yet written (save_pend.h) */
    WorldStore store;
    /* und- (row 9-21): while the player is in the underworld (under.h), its
     * own folder (worlds/<id>/under), which holds its chunks, boxes.dat,
     * creatures.dat, vehicles.dat and signs.dat; NULL: this one holds them. */
    struct SaveWorld *chunks;
} SaveWorld;

/* The SaveWorld holding sw's chunks and the files that go with them now. */
static inline SaveWorld *save_here(const SaveWorld *sw)
{
    return sw->chunks != NULL ? sw->chunks : (SaveWorld *)sw;
}

/* --- Packing (no files) --- */

/* The standard CRC-32 (the one zip uses): "123456789" gives 0xCBF43926. */
uint32_t save_crc32(const void *data, size_t n);

/* Pack a chunk's blocks into out (SAVE_RLE_MAX bytes); returns the bytes
 * used, always even. */
size_t save_rle_pack(const Chunk *c, uint8_t *out);

/* Unpack n bytes of runs into c. False, with c part written, unless the
 * runs fill the chunk exactly with BLOCK_* values and no run is empty. */
bool save_rle_unpack(const uint8_t *in, size_t n, Chunk *c);

void save_info_pack(const SaveInfo *info, uint8_t out[SAVE_INFO_SIZE]);
/* world.dat version 10 (overnight 11-30: ids) is version 9 with each
 * slot's id in 16 bits: its low byte where version 9 kept the id, its high
 * byte in the HOTBAR_SLOTS + BAG_SLOTS bytes after the bed's.
 * Read world.dat's n bytes: version 10 (SAVE_INFO_SIZE bytes), version 9
 * (SAVE_INFO_SIZE_V9, saved before overnight 11-30 with a byte for each
 * slot's id and the items from ITEM_FIRST_V9: they read as today's,
 * item.h), version 8
 * (SAVE_INFO_SIZE_V8, saved before row 5-10 with no bed, which reads as
 * none; its items from ITEM_FIRST_V9 too), version 7 (the same size, saved
 * before row 5-09 with the items from
 * ITEM_FIRST_V7: they read as today's, item.h), version 6
 * (SAVE_INFO_SIZE_V6, saved before row 5-05 with no stack counts, which
 * read as STACK_MAX for every slot that holds something), version 5
 * (SAVE_INFO_SIZE_V5, saved before row 5-04 with no health or food,
 * which read as full, the hunger clock at 0), version 4
 * (SAVE_INFO_SIZE_V4, saved before row 5-02 with no bag, which reads as an
 * empty one), version 3
 * (SAVE_INFO_SIZE_V3, saved before row 5-01 with no game mode, which reads
 * as survival with the NORMAL death rule), version 2 (SAVE_INFO_SIZE_V2,
 * saved before row 3-06 with no weather either, which reads as a new
 * world's, weather_init()) or version 1 (SAVE_INFO_SIZE_V1, saved before
 * row 3-02 with no time of day either, which reads as SKY_NEW_WORLD). The
 * weather reads as full rain or clear, as it was heading, its clock at 0;
 * the rules as gamerules_settle() leaves them. False if the size, mark,
 * version or CRC is wrong, a number is not finite, the time of day is not
 * from 0 up to 1, the weather's spell is not over 0 and at most its
 * longest, the chosen slot is past the last, a slot holds no BLOCK_*, or
 * there is no such game mode or death rule, or a bag slot holds no
 * BLOCK_*, or health or food is past SURVIVAL_MAX, or the hunger clock
 * is not from 0 up to SURVIVAL_HUNGER_S, or a count is past STACK_MAX,
 * or 0 for a slot that holds something, or not 0 for an empty one, or
 * the bed's flag is past 1, or its height outside the world. A
 * slot of the hotbar or bag may
 * hold an item (item.h) as well as a block. info->version says which
 * version was read. */
bool save_info_unpack(const uint8_t *in, size_t n, SaveInfo *info);

/* settings.dat: mark, version 7, view (byte 8), last world (9), music
 * (13), sounds (14), look speed (15), a byte of flags (16; 1: show fps, 2:
 * invert look, 4: OVERLAP, OPT-3; no new version: a version 7 file without
 * it reads as OVERLAP off), the first SAVE_KEY_ACTIONS_V4 actions' buttons (17 .. 24),
 * the camera view (25, row 7-08), NEW 3DS SPEED (26: 0 or 1, row 7-13),
 * the last two actions' buttons (27, 28: PREVIOUS SLOT and NEXT SLOT, row
 * 7-13), the texture pack's name (29 .. 44, SAVE_PACK_MAX bytes, the rest
 * '\0'; row 7-12; all '\0', the game's own, for a name that would not read
 * back), the look's choices (45 .. 51, row 7-09, outfit.h; written as
 * the look out of the box when outfit_valid() turns them down), CRC (52 ..
 * 55). Bytes 0 .. 44 are laid out as in version 6, 0 .. 28 as in 5. */
void save_settings_pack(const SaveSettings *s, uint8_t out[SAVE_SETTINGS_SIZE]);
/* in is n bytes: SAVE_SETTINGS_SIZE; SAVE_SETTINGS_SIZE_V6 for a file
 * from before row 7-09, whose look is then the one out of the box (as it
 * is for every older version); SAVE_SETTINGS_SIZE_V5 for a file
 * from before row 7-12, whose texture pack is then the game's own (as it
 * is for every older version); SAVE_SETTINGS_SIZE_V4 for one
 * from before row 7-13, whose NEW 3DS SPEED is then on and whose last two
 * actions' buttons are settled by keymap_settle() (its own buttons must be
 * among the SAVE_KEY_BUTTONS_V4 it knew); SAVE_SETTINGS_SIZE_V3
 * for one from before row 7-08, whose camera is also first person and
 * whose camera button is settled too; SAVE_SETTINGS_SIZE_V2 for one from
 * before row 7-03, whose buttons are then all as out of the box (and speed
 * on); or
 * SAVE_SETTINGS_SIZE_V1 for one from before row 7-02, whose volumes are
 * also full, look speed SAVE_LOOK_DEFAULT, fps shown, not inverted. False
 * if the size, mark, version or CRC is wrong, or a value is out of range
 * (the world number past SAVE_WORLDS_MAX, a flag past 7, or past 3 before
 * version 7, the speed past 1,
 * a button past the last or two actions on one, a camera view past the
 * last, a pack name texpack_name_valid() turns down or anything after its
 * end, a look outfit_valid() turns down). */
bool save_settings_unpack(const uint8_t *in, size_t n, SaveSettings *s);

/* name.dat: mark, version, the name in WORLDNAME_MAX bytes (the rest
 * '\0'), CRC. */
void save_name_pack(const char *name, uint8_t out[SAVE_NAME_SIZE]);
/* False if the mark, version or CRC is wrong, anything follows the
 * name's end, or the name is not one worldname_clean() makes. */
bool save_name_unpack(const uint8_t in[SAVE_NAME_SIZE], char name[WORLDNAME_SIZE]);

/* A chunk file's name, "x-3z12.chk"; out at least SAVE_CHUNK_NAME_SIZE bytes
 * (the longest, "x-2147483648z-2147483648.chk", needs 29). */
#define SAVE_CHUNK_NAME_SIZE 32
void save_chunk_name(char *out, int cx, int cz);

/* The chunk a file name is for: "x<cx>z<cz>.chk" or "x<cx>z<cz>.chk.tmp",
 * numbers written as save_chunk_name() writes them (no '+', no leading
 * zeros, no "-0"). False for any other name. */
bool save_chunk_name_parse(const char *name, int *cx, int *cz);

/* A whole chunk file for chunk (cx, cz) into out (SAVE_CHUNK_FILE_MAX
 * bytes): mark, version, cx, cz, the runs' length, the runs, the cells'
 * states if any (shp-, save_shape.h), CRC. Returns its size. */
size_t save_chunk_pack(const Chunk *c, int cx, int cz, uint8_t *out);

/* n bytes of a chunk file into c. False (c part written) unless it is a
 * whole, sealed chunk file for chunk (cx, cz) whose runs unpack. */
bool save_chunk_unpack(const uint8_t *buf, long n, int cx, int cz, Chunk *c);

/* --- Chunk sets --- */

void save_set_init(SaveChunkSet *s);
/* Add (cx, cz); false only if out of memory (the set is as it was). */
bool save_set_add(SaveChunkSet *s, int cx, int cz);
bool save_set_has(const SaveChunkSet *s, int cx, int cz);
/* OPT-14: (cx, cz) out of s, if it is in it. */
void save_set_remove(SaveChunkSet *s, int cx, int cz);
void save_set_free(SaveChunkSet *s);

/* --- Files --- */

/* Make the root folder (and the folders above it) and its worlds folder.
 * True if both are there afterwards. */
bool save_root_make(const char *root);

/* The lowest world number with no folder and no backup folder (so a new
 * world never finds an old world's backup), or 0 if all are taken. */
int save_free_id(const char *root);

/* Is world id there with a world.dat that reads? */
bool save_world_exists(const char *root, int id);

/* World id's world.dat into *info, read as save_world_read() reads it
 * (row 5-01: the world list shows each world's game mode). False if it
 * is not there or does not read. */
bool save_world_info(const char *root, int id, SaveInfo *info);

/* Open world id's folder, making it first if make. Every chunk file in it
 * is noted in sw->saved. False if the folder is not there (or out of
 * memory); sw is then closed. */
bool save_world_open(SaveWorld *sw, const char *root, int id, bool make);

/* The same for the folder dir (und-: the underworld's), noted as world id. */
bool save_world_open_dir(SaveWorld *sw, const char *dir, int id, bool make);

/* Forget sw's chunk set (and its chunks' SaveWorld's, und-). Closing a
 * closed SaveWorld does nothing. */
void save_world_close(SaveWorld *sw);

bool save_world_read(const SaveWorld *sw, SaveInfo *info);
bool save_world_write(SaveWorld *sw, const SaveInfo *info);

/* Chunk (cx, cz)'s file, if it has one that reads; false (c part written)
 * if not. */
bool save_chunk_read(const SaveWorld *sw, Chunk *c, int cx, int cz);
bool save_chunk_write(SaveWorld *sw, const Chunk *c, int cx, int cz);

bool save_settings_read(const char *root, SaveSettings *s);
bool save_settings_write(const char *root, const SaveSettings *s);

/* --- The world list (roadmap row 2-05, save_worlds.c) --- */

/* The saved worlds' numbers, lowest first, at most cap of them: every
 * folder in worlds/ named a world number (1 to SAVE_WORLDS_MAX, digits
 * only, no leading zero) whose world.dat reads. Returns how many. */
int save_world_ids(const char *root, int *ids, int cap);

/* World id's name from its name.dat. False if it has none that reads;
 * name is then "WORLD <id>". */
bool save_name_read(const char *root, int id, char name[WORLDNAME_SIZE]);

/* Give world id a name (one worldname_valid() takes). */
bool save_name_write(const char *root, int id, const char *name);

/* Delete world id: its world.dat (and world.dat.tmp) first, so a delete
 * cut short leaves no world that reads, then every other file in its
 * folder, then the folder; then its backup the same way. True if both
 * folders are gone afterwards. */
bool save_world_delete(const char *root, int id);

/* --- World backups (roadmap row 2-07, save_backup.c) --- */

/* Each world has at most one backup, in backups/<id>. A file is copied
 * only if the game would read it (from <name>.tmp if <name> does not
 * read, as the game reads); one that reads neither way is left out, as
 * the game leaves it. world.dat is always copied last. */

/* Has world id a backup whose world.dat reads? */
bool save_backup_exists(const char *root, int id);

/* Back world id up, in place of any backup it had: the world's name.dat
 * and chunk files, its world.dat last, are copied to backups/<id>.new and
 * only a whole copy that reads is swapped in for the old backup (bugs-3:
 * the old one is never touched before). False if world id does not read or
 * a file could not be written (the old backup is then still there). */
bool save_backup_make(const char *root, int id);

/* Put world id back as its backup holds it (the backup is kept): the
 * backup's files are copied to worlds/<id>.new, world.dat last, and only
 * a whole copy that reads is swapped in for the world (bugs-3: the world
 * is never touched before, so a restore cut short leaves it as it was).
 * False if there is no backup or a file could not be written. */
bool save_backup_restore(const char *root, int id);

/* bugs-3: put right a backup or restore the power cut short (a folder
 * left as <id>.new or <id>.old beside worlds/<id> or backups/<id>): the
 * finished new copy, else the old one, is the folder again; what is left
 * over goes. Run by save_root_make(). */
void save_backup_recover(const char *root);

/* Delete world id's backup: its world.dat first, then the rest, then its
 * folder. True if the folder is gone afterwards. */
bool save_backup_delete(const char *root, int id);

/* --- Autosave --- */

/* Is an autosave due, SAVE_AUTOSAVE_MS or more after the last save? Times
 * in milliseconds; a clock that went backwards is not due. */
bool save_due(uint64_t now_ms, uint64_t last_ms);

#endif
