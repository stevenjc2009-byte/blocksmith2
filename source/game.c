#include <3ds.h>
#include <math.h>

#include "block.h"
#include "build.h"
#include "chunk.h"
#include "controls.h"
#include "game.h"
#include "game_net.h"
#include "gen_core.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "mech_rules.h"
#include "meshes.h"
#include "netsock.h"
#include "save_prefs.h"
#include "savebg.h"
#include "sky.h"
#include "start.h"
#include "stats.h"
#include "survive_ride.h"
#include "survive_world.h"
#include "terrain.h"
#include "texpack_glue.h"
#include "use.h"
#include "view.h"
#include "worldthumb.h"

/* The game, made once, then each game played (game.h); the frames are in
 * game_loop.c. */

#define PI 3.14159265f

/* The game as it stands (ctx: the Game), for lidsave.h to save when the
 * lid closes or HOME is pressed (libctru calls it from aptMainLoop(),
 * between frames). */
/* FEAT-6: the world's picture (worldthumb.h) from the top screen's last
 * frame, kept in its folder dir. */
static void save_thumb(const char *dir)
{
    static uint32_t px[WORLDTHUMB_PX];
    u16 fw = 0, fh = 0;
    u8 *fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh);

    GSPGPU_InvalidateDataCache(fb, (u32)fw * fh * 3);
    worldthumb_make(fb, fh, fw, px); /* on its side: fh is its width */
    worldthumb_save(dir, px);
}

static bool save_live(void *ctx)
{
    return game_save(ctx, false);
}

bool game_save(Game *g, bool bg)
{
    SaveInfo info;
    SaveWorld *sw = g->saving ? &g->save : NULL;

    playsave_gather(&g->live, g->world.seed, &info);
    settings_keep(&g->settings, &g->kept);
    return bg ? savebg_start(&g->world, survive_animals(), sw, &info, &g->kept)
              : savebg_now(&g->world, survive_animals(), sw, &info, &g->kept);
}

void game_show_saved(Game *g, bool ok)
{
    g->msg = ok ? SAVEUI_SAVED : SAVEUI_FAILED;
    if (!ok) /* FEAT-1: prefs.dat may not have got there */
        save_prefs_forget();
    g->msg_until = osGetTime() + SAVEUI_MSG_MS;
}

void game_show_view(Game *g, bool up)
{
    g->msg = up ? SAVEUI_VIEW_UP : SAVEUI_VIEW;
    g->msg_until = osGetTime() + SAVEUI_MSG_MS;
}

bool game_boot(Game *g)
{
    PlayParts live = { &g->player, &g->cam,   &g->hotbar,   &g->bag,
                       &g->daytime, &g->weather, &g->rules, &g->survival,
                       &g->craft };
    BottomParts bp = { &g->settings, &g->rules, &g->hotbar, &g->bag,         &g->picker, &g->survival,
                       g->atlas,     &g->craft, &g->chest,  &g->world.boxes, &g->map, false, NULL, NULL, NULL, NULL };
    SurviveParts sp = { &g->world, &g->cam,      &g->player, &g->hotbar, &g->bag,
                        &g->rules, &g->survival, &g->craft,  &g->chest,  &g->daytime };

    g->live = live;
    g->bp = bp;
    g->sp = sp;
    gfxInitDefault();
    settings_init(&g->settings);
    controls_use(&g->settings.keys); /* row 7-03: the game reads its buttons through these */
    /* The kept settings and the world played last, from the SD card. */
    settings_keep(&g->settings, &g->kept); /* last: 0 */
    save_root_make(SAVE_ROOT);
    if (save_settings_read(SAVE_ROOT, &g->kept))
        settings_take(&g->settings, &g->kept);
    settings_live(&g->settings); /* the volumes and NEW 3DS SPEED (row 7-13) */
    if (!gpu_init() || !texpack_glue_start(g->atlas, &g->settings)) { /* row 7-12: the atlas */
        gpu_exit();
        gfxExit();
        return false;
    }
    g->paced = svcGetSystemTick();
    fps_init(&g->fps, g->paced);
    vauto_init(&g->vauto);
    return true;
}

/* Row 9-15: the server's world: its seed and rules, where it says the
 * player is (game_net_play()); nothing saved, so no folder. */
static void net_rules(uint32_t *seed, GameRules *rules)
{
    const NetWelcome *wl = game_net_welcome();

    *seed = wl->seed;
    rules->mode = wl->mode < GAMEMODE_COUNT ? (GameMode)wl->mode : GAMEMODE_SURVIVAL;
    rules->death = wl->death < DEATH_COUNT ? (DeathRule)wl->death : DEATH_NORMAL;
}

/* The world chosen on the start screens, its folder open (or a new one). */
static bool open_world(Game *g, StartChoice start, int world, uint32_t *seed, GameRules *rules,
                       SaveInfo *info)
{
    bool cont = false;

    if (start == START_OPEN) {
        cont = save_world_open(&g->save, SAVE_ROOT, world, false) &&
               save_world_read(&g->save, info);
        if (cont) {
            *seed = info->seed;
            *rules = info->rules;
        } else {
            save_world_close(&g->save); /* a new world from the seed shown, then */
        }
    }
    if (cont) {
        g->saving = true;
        g->kept.last = world;
    } else {
        int id = save_free_id(SAVE_ROOT);

        g->saving = id > 0 && save_world_open(&g->save, SAVE_ROOT, id, true);
        if (g->saving)
            g->kept.last = id;
    }
    return cont;
}

GameEnd game_play(Game *g)
{
    /* Facing north, looking a little down; the eye follows the player. */
    Camera cam = { 0.0f, 0.0f, 0.0f, 0.0f, -10.0f * PI / 180.0f };
    SaveInfo info;
    uint32_t seed;
    GameRules rules; /* a new world's, from the new-world screen */
    StartChoice start;
    GameEnd end;
    bool cont = false;
    int world = 0, pcx = 0, pcz = 0, sx = 0, sz = 0;

    start = start_choose_world(&seed, &rules, &g->kept, &world, &g->fps, &g->paced, &g->world);
    if (start == START_QUIT)
        return GAME_EXIT;
    g->cam = cam;
    hotbar_init(&g->hotbar);
    bag_init(&g->bag);
    craft_init(&g->craft);
    chest_init(&g->chest);
    picker_init(&g->picker);
    build_init(build_get()); /* row 9-12 */
    g->daytime = SKY_NEW_WORLD;
    g->saving = false;
    g->net = start == START_JOIN;
    g->bp.online = g->net; /* no SAVE button on a server */
    g->bp.box_wait = g->net ? game_net_box_wait : NULL; /* mp-: a chest waits for the server's slots */
    g->bp.fps_stats = &g->fps.stats;
    g->bp.daytime = &g->daytime; /* ITM-3 */
    g->bp.chat = g->net ? game_net_chat() : NULL;      /* mp-: what the server says */
    if (g->net) {
        net_rules(&seed, &rules);
        mech_rules_reset(); /* MECH-1: a server plays by its own */
    }
    else
        cont = open_world(g, start, world, &seed, &rules, &info);
    g->rules = rules;
    gamerules_settle(&g->rules); /* a broken save's new world: as shown */
    world_release(&g->world);
    world_init(&g->world, seed);
    survive_world_reset(); /* mp-: no drops, digging, fishing line or stats left from the last world */
    maptab_start(&g->map, &g->world); /* before any chunk loads */
    g->settings.stats = stats_live(); /* row 7-06: the STATS page shows this world's */
    farm_clock_init(&g->farm, seed);
    water_flow_init(&g->flow);
    if (!g->net) {
        water_flow_attach(&g->flow, &g->world); /* before any chunk loads */
        circuit_attach(&g->circ, &g->world);    /* circ-: after the water, told after it */
    }
    if (g->saving)
        savebg_init(&g->world, survive_animals(), &g->save);
    if (g->net) {
        weather_init(&g->weather, seed);
        game_net_play(&g->sp, &g->daytime, &g->weather); /* before any chunk loads */
        survival_init(&g->survival, g->player.y);
        pcx = block_to_chunk((int)floorf(g->player.x));
        pcz = block_to_chunk((int)floorf(g->player.z));
    } else if (cont) {
        pcx = block_to_chunk((int)floorf(info.x));
        pcz = block_to_chunk((int)floorf(info.z));
    } else if (terrain_find_spawn(seed, &sx, &sz)) { /* row 4-01: dry land near (0, 0) */
        pcx = block_to_chunk(sx);
        pcz = block_to_chunk(sz);
    }
    if (!meshes_stream(&g->world, pcx, pcz, g->settings.view, MESHES_ALL)) {
        meshes_free();
        if (g->net) {
            game_net_leave();
            game_net_free();
        } else {
            save_world_close(&g->save);
        }
        return GAME_FAIL;
    }
    if (g->net) {
    } else if (cont) {
        playsave_restore(&g->live, &info);
    } else {
        weather_init(&g->weather, g->world.seed);
        player_spawn(&g->player, &g->world, sx, sz);
        survival_init(&g->survival, g->player.y);
        use_new_world(&g->hotbar, &g->bag, &g->rules); /* survival: empty-handed */
        game_save(g, false); /* so the new world can be carried on at once */
    }
    mat4_persp_tilt(&g->proj, settings_fov_rad(&g->settings), 400.0f / 240.0f, 0.1f, 160.0f); /* FEAT-11 */
    if (!g->net) {
        lidsave_init(&g->lid, save_live, g);
        lidsave_hook_start(&g->lid);
    }

    end = game_loop(g);
    gpu_overlap_stop(); /* OPT-3: the title and the other screens draw as before */

    if (g->net) { /* only the settings kept; the server keeps the world */
        game_net_leave(); /* a goodbye, unless the server already ended it */
        game_net_free();
        settings_keep(&g->settings, &g->kept);
        save_settings_write(SAVE_ROOT, &g->kept);
    } else {
        lidsave_hook_stop();
        game_save(g, false); /* START, or the system closing the game */
        if (g->saving)
            save_thumb(g->save.dir); /* FEAT-6 */
        save_world_close(&g->save);
    }
    meshes_free();
    return end;
}

void game_exit(void)
{
    gen_core_exit();
    netsock_exit();
    view_exit(); /* the sky's and the figure's memory */
    hand_exit();
    survive_exit();
    gpu_exit();
    gfxExit();
}
