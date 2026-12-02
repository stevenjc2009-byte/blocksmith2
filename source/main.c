#include <3ds.h>
#include <math.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "camera.h"
#include "chunk.h"
#include "controls.h"
#include "fps.h"
#include "frame.h"
#include "gpu.h"
#include "farm.h"
#include "hand.h"
#include "hotbar.h"
#include "lidsave.h"
#include "look.h"
#include "maptab.h"
#include "mat4.h"
#include "meshes.h"
#include "photo_play.h"
#include "build.h"
#include "picker.h"
#include "player.h"
#include "playsave.h"
#include "save.h"
#include "savebg.h"
#include "saveui.h"
#include "settings.h"
#include "sky.h"
#include "sneak.h"
#include "sound.h"
#include "start.h"
#include "survival.h"
#include "survive_ride.h"
#include "use.h"
#include "view.h"
#include "terrain.h"
#include "texpack_glue.h"
#include "walk.h"
#include "circuit.h" /* circ-; and water_flow.h */
#include "weather.h"
#include "world.h"

/* Roadmap row 3-06: the endless world, a settings screen, a seed for each new world, saving, a
 * list of the saved worlds, and day and night. With worlds saved the game starts on the world list
 * (worldlist.h), under the title (title.h), the world played last chosen: A (or OPEN) opens the
 * chosen world (its changed chunks, where the player stood and looked, the hotbar), Y (or RENAME)
 * gives it a new name, L (or DELETE) deletes it after asking, and X (or NEW) goes to the new-world
 * screen (newworld.h), which is where the game starts with no worlds saved. It shows the new
 * world's seed, random at first: X (or its button) rolls a new random seed, Y (or its button)
 * opens the 3DS keyboard to type one (a whole number is that seed, words become one, seed.h), A
 * (or PLAY) makes a new world from that seed, in the next free folder on the SD card (save.h), and
 * B (or BACK) goes back to the list. The settings and the world played last are kept too. A
 * new player starts in chunk (0, 0) of the seed's gentle hills, facing north. The ground is made
 * as the player walks (stream.h): the chunks out to the view distance round the player's chunk are
 * drawn (3 at start: 7 x 7), one mesh each, and one more ring round them is kept; one chunk or
 * mesh is made each frame, nearest first, and chunks further away are put away, changed ones saved
 * to the SD card as they go (and loaded from it when they come back). SELECT opens and closes the
 * settings screen on the bottom screen (settings.h, row 7-02): view distance, music and sound
 * volumes, the frame counter, look speed, invert look and a page of the controls; while it is open the player stands still and R, L, SAVE
 * and the hotbar do nothing, but the world goes on being made and drawn, so a new view distance
 * shows at once. The Circle Pad walks, by where the camera faces; gravity holds the player on the
 * ground, blocks stop them, and walking into a one-block step hops up it (no jump button). A B X Y
 * look around, and so does the C-stick on a New 3DS (an Old 3DS has none). D-pad Down turns
 * sneaking on and off (row 5-11, sneak.h): slower, the eye lower, never off an edge. A crosshair
 * marks the middle of the top screen; R breaks the block under it, up to 5 blocks away, at once
 * (timed mining comes with tools, kickoff P-4), throwing its bits, and L puts the chosen block
 * against the face looked at, never inside the player; the chosen block shows in the bottom right
 * and swings with R and L (hand.c, row 3-05). The meshes of the chunks a change touches are
 * rebuilt. The bottom screen is grass green with nine block slots along its foot (grass, dirt,
 * stone, then empty); tapping a slot chooses it. BAG, left of SAVE, opens the bag (bag.h, row
 * 5-02): 27 more slots above the hotbar, and two taps swap any two slots' blocks. In a creative
 * world it reads BLOCKS and opens the block picker instead (picker.h, row 5-03): a tap puts a
 * block in the chosen slot. In a survival world CRAFT, left of BAG, opens a 3 by 3 crafting grid
 * (craft.h, row 5-06). MAP, left of CRAFT, opens the live map of where the player has been (maptab.h, row 7-04). SAVE in its top-right corner saves the world (saveui.h), and so does an
 * autosave every 3 minutes, closing the lid and HOME (lidsave.h); a message says how it went,
 * after the lid or HOME once the game is back. The game shows a new picture every second screen
 * refresh, 30 a second, and a counter in the bottom screen's top-left corner shows the frames a
 * second (SHOW FPS in the settings turns it off). START saves and quits; on the start screens
 * it just quits. A day and night takes 20 minutes (sky.h): the sun rises in the east and sets in
 * the west, the sky glows orange round both, the moon crosses the night sky and the world grows
 * dim; the time of day is saved with the world. Every 10 to 25 minutes it rains for 3 to 6
 * minutes, snow in cold places, the sky grey and the world darker (weather.h); the weather is
 * saved too. The chunk meshes are in meshes.c, the start screens' loop in start.c, frame pacing
 * and the crosshair in frame.c, the Circle Pad and look keys read in controls.c, the sky drawn in
 * skydraw.c. Water let out (a bank broken) runs downhill and spreads, a cell every quarter second
 * (row 4-04, water_flow.h). A survival world has 10 hearts and 10 food on the bottom screen (row
 * 5-04, survival.h): falls of more than 3 blocks hurt, food runs down and heals, L eats an apple
 * (oak leaves R breaks may drop one), and at 0 health the death screen shows (deathui.h): RESPAWN
 * at the spawn, or GAME OVER in a ONE CHANCE world (survive.c). L on water with a boat in the hand
 * puts it there, and a minecart goes on a rail; L on one gets in, the Circle Pad drives it and
 * D-pad Down gets out; R hits one, three hits breaking it (row 6-06c, survive_ride.h). D-pad
 * Up goes round first person, behind and in front (row 7-08, camview.h); the top screen is drawn
 * in view.c. */

#define PI 3.14159265f

static World s_world;
static uint32_t s_atlas[BLOCKTEX_TEXELS]; /* the hotbar's icons */
static Settings s_settings;
static SaveWorld s_save;
static bool s_saving;       /* s_save is open: the world has a folder */
static SaveSettings s_kept; /* settings.dat, as read or last written */
static SaveUiMessage s_msg; /* the save message, shown until s_msg_until */
static u64 s_msg_until;
static LidSave s_lid; /* the lid closing or HOME saves the game */
static float s_daytime = SKY_NEW_WORLD; /* the time of day (sky.h) */
static Weather s_weather; /* rain and snow (weather.h) */
static WaterFlow s_flow;   /* flowing water (row 4-04, water_flow.h) */
static Circuits s_circ;    /* circ-: circuits (circuit.h) */
static GameRules s_rules;  /* the game mode and death rule (row 5-01, gamemode.h) */
static Bag s_bag;          /* the bag (row 5-02, bag.h) */
static Picker s_picker;    /* creative's block picker, in the bag's place (row 5-03) */
static Survival s_survival; /* health and food (row 5-04, survival.h) */
static Craft s_craft;       /* the crafting grid (row 5-06, craft.h) */
static Chest s_chest;       /* the chest open (row 5-09, chest.h) */
static FarmClock s_farm;    /* wheat growing (row 6-03c, farm.h) */
static MapTab s_map;        /* the MAP tab and where the player has been (row 7-04) */

/* The bottom screen (bottom.h), the save message while it lasts. Its
 * picture stands on its side like the top screen's (gfxGetFramebuffer()
 * calls it 240 wide and 320 tall), so the sizes are passed swapped. */
static void draw_bottom(const BottomParts *bp, int fps_shown)
{
    u16 fw = 0, fh = 0;
    u8 *fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);

    bottom_draw_bgr8(fb, fh, fw, bp, osGetTime() < s_msg_until ? s_msg : SAVEUI_NONE, fps_shown);
}

/* Save the game: the world's changed chunks, then world.dat (playsave.h:
 * where the player stands and looks, the hotbar, the bag, ...), then
 * settings.dat. True only if all of it was written; false too when the
 * world has no folder (the settings are still written). With bg the files
 * are written on a second thread (savebg.h): false then means the last
 * save is still to be collected, and nothing was done. */
static bool save_game(const PlayParts *pp, bool bg)
{
    SaveInfo info;
    SaveWorld *sw = s_saving ? &s_save : NULL;

    playsave_gather(pp, s_world.seed, &info);
    settings_keep(&s_settings, &s_kept);
    return bg ? savebg_start(&s_world, survive_animals(), sw, &info, &s_kept)
              : savebg_now(&s_world, survive_animals(), sw, &info, &s_kept);
}

/* Show how a save went, for SAVEUI_MSG_MS. */
static void show_saved(bool ok)
{
    s_msg = ok ? SAVEUI_SAVED : SAVEUI_FAILED;
    s_msg_until = osGetTime() + SAVEUI_MSG_MS;
}

/* The game as it stands (ctx: its PlayParts), for lidsave.h to save when
 * the lid closes or HOME is pressed (libctru calls it from aptMainLoop(),
 * between frames). */
static bool save_live(void *ctx)
{
    return save_game(ctx, false);
}

int main(void)
{
    /* Facing north, looking a little down; the eye follows the player. */
    Camera cam = { 0.0f, 0.0f, 0.0f, 0.0f, -10.0f * PI / 180.0f };
    Player player;
    Hotbar hotbar;
    PlayParts live = { &player, &cam, &hotbar, &s_bag, &s_daytime, &s_weather, &s_rules, &s_survival,
                       &s_craft };
    BottomParts bp = { &s_settings, &s_rules, &hotbar,  &s_bag,   &s_picker,          &s_survival,
                       s_atlas,     &s_craft, &s_chest, &s_world.boxes, &s_map };
    SurviveParts sp = { &s_world, &cam, &player, &hotbar, &s_bag, &s_rules, &s_survival, &s_craft,
                        &s_chest, &s_daytime };
    FpsCounter fps;
    Mat4 proj;
    SaveInfo info;
    u64 last, paced, saved_at;
    uint32_t seed, stale;
    GameRules rules; /* a new world's, from the new-world screen */
    StartChoice start;
    bool cont = false, ok, wanted = false; /* wanted: SAVE or the autosave, to start */
    bool sneak = false; /* D-pad Down: sneaking (row 5-11, sneak.h) */
    int world = 0, pcx = 0, pcz = 0, sx = 0, sz = 0, grown[3]; /* grown: farm_grow()'s crop */

    gfxInitDefault();
    hotbar_init(&hotbar);
    bag_init(&s_bag);
    craft_init(&s_craft);
    chest_init(&s_chest);
    picker_init(&s_picker);
    build_init(build_get()); /* row 9-12 */
    settings_init(&s_settings);
    controls_use(&s_settings.keys); /* row 7-03: the game reads its buttons through these */
    /* The kept settings and the world played last, from the SD card. */
    settings_keep(&s_settings, &s_kept); /* last: 0 */
    save_root_make(SAVE_ROOT);
    if (save_settings_read(SAVE_ROOT, &s_kept))
        settings_take(&s_settings, &s_kept);
    settings_live(&s_settings); /* the volumes and NEW 3DS SPEED (row 7-13) */
    if (!gpu_init() || !texpack_glue_start(s_atlas, &s_settings)) { /* row 7-12: s_atlas */
        gpu_exit();
        gfxExit();
        return 1;
    }
    paced = svcGetSystemTick();
    fps_init(&fps, paced);
    start = start_choose_world(&seed, &rules, &s_kept, &world, &fps, &paced, &s_world);
    if (start == START_QUIT) {
        gpu_exit();
        gfxExit();
        return 0;
    }
    if (start == START_OPEN) {
        cont = save_world_open(&s_save, SAVE_ROOT, world, false) &&
               save_world_read(&s_save, &info);
        if (cont) {
            seed = info.seed;
            rules = info.rules;
        } else {
            save_world_close(&s_save); /* a new world from the seed shown, then */
        }
    }
    s_rules = rules;
    gamerules_settle(&s_rules); /* a broken save's new world: as shown */
    if (cont) {
        s_saving = true;
        s_kept.last = world;
    } else {
        int id = save_free_id(SAVE_ROOT);

        s_saving = id > 0 && save_world_open(&s_save, SAVE_ROOT, id, true);
        if (s_saving)
            s_kept.last = id;
    }
    world_release(&s_world);
    world_init(&s_world, seed);
    maptab_start(&s_map, &s_world); /* before any chunk loads */
    s_settings.stats = stats_live(); /* row 7-06: the STATS page shows this world's */
    farm_clock_init(&s_farm, seed);
    water_flow_init(&s_flow);
    water_flow_attach(&s_flow, &s_world); /* before any chunk loads */
    circuit_attach(&s_circ, &s_world);    /* circ-: after the water, told after it */
    if (s_saving)
        savebg_init(&s_world, survive_animals(), &s_save);
    if (cont) {
        pcx = block_to_chunk((int)floorf(info.x));
        pcz = block_to_chunk((int)floorf(info.z));
    } else if (terrain_find_spawn(seed, &sx, &sz)) { /* row 4-01: dry land near (0, 0) */
        pcx = block_to_chunk(sx);
        pcz = block_to_chunk(sz);
    }
    if (!meshes_stream(&s_world, pcx, pcz, s_settings.view, MESHES_ALL)) {
        meshes_free();
        save_world_close(&s_save);
        gpu_exit();
        gfxExit();
        return 1;
    }
    if (cont) {
        playsave_restore(&live, &info);
    } else {
        weather_init(&s_weather, s_world.seed);
        player_spawn(&player, &s_world, sx, sz);
        survival_init(&s_survival, player.y);
        use_new_world(&hotbar, &s_bag, &s_rules); /* survival: empty-handed */
        save_game(&live, false); /* so the new world can be carried on at once */
    }
    mat4_persp_tilt(&proj, 60.0f * PI / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);

    /* Making the world took a while: time, frame pacing and the frame count
     * start again from now. A (PLAY or OPEN) also turns right, so keys
     * still held from the start screens do nothing until they are let go. */
    last = osGetTime();
    saved_at = last;
    paced = svcGetSystemTick();
    fps_init(&fps, paced);
    hidScanInput();
    stale = keys_held();
    lidsave_init(&s_lid, save_live, &live);
    lidsave_hook_start(&s_lid);
    while (aptMainLoop()) {
        LookInput in;
        float yaw_rate, pitch_rate, vx, vz, dt;
        u64 now;

        hidScanInput();
        stale &= keys_held(); /* a key let go is no longer left out */
        if (hidKeysDown() & KEY_START)
            break;
        if (hidKeysDown() & KEY_SELECT)
            settings_select(&s_settings); /* row 7-11: in photo mode, leaves it */

        /* Turn and walk by time passed, so the speed is the same at any
         * frame rate. A long pause (the Home Menu) counts as at most a tenth
         * of a second. */
        now = osGetTime();
        dt = (float)(now - last) / 1000.0f;
        last = now;
        if (dt > 0.1f)
            dt = 0.1f;
        s_daytime = sky_advance(s_daytime, photo_time(&s_settings.photo, dt)); /* frozen? */
        weather_step(&s_weather, dt);
        hand_step(&s_world, dt);
        if (photo_step(&sp, &s_settings, &stale, dt)) { /* row 7-11: photo mode, photo_play.h */
        } else if (s_settings.open) {
            /* The settings screen: the player stands still; a drag into
             * the crafting grid ends. */
            s_craft.drag = CRAFT_NONE;
            read_settings(&s_settings);
        } else if (bottom_dead(&bp)) {
            player_step(&player, &s_world, 0.0f, 0.0f, dt); /* dead: still, but falls */
        } else {
            read_look(&in, stale);
            look_rates(&in, settings_look_deg(&s_settings), s_settings.invert, &yaw_rate,
                       &pitch_rate);
            camera_turn(&cam, yaw_rate * dt, pitch_rate * dt);
            view_switch(&s_settings); /* row 7-08: first person, behind, in front */
            if (!survive_ride(&sp, dt)) { /* row 6-06c: a boat or cart moves the player */
                read_walk(&cam, &player, &s_world, dt, &sneak, &vx, &vz);
                player_step(&player, &s_world, vx, vz, dt);
            }
        }
        cam.x = player.x;
        cam.y = player.y + sneak_eye(sneak && !survive_riding());
        cam.z = player.z;
        stats_frame(dt, player.x, player.z, survive_riding()); /* row 7-06 (stats.h) */
        /* New chunks and meshes round where the player now is, 7 ms a frame (fps-). */
        if (!meshes_stream(&s_world, block_to_chunk((int)floorf(player.x)),
                           block_to_chunk((int)floorf(player.z)), s_settings.view, MESHES_FRAME))
            break; /* out of memory for a mesh */
        if (!s_settings.open && !s_settings.photo.on) {
            if (!bottom_dead(&bp) && !survive_hands(&sp, keys_down(), keys_held() & ~stale, dt))
                break; /* out of memory for a mesh */
            {
                touchPosition touch;
                BottomTap tap;

                hidTouchRead(&touch); /* a tap, or a drag into the crafting grid */
                tap = bottom_input(&bp, hidKeysDown() & KEY_TOUCH, hidKeysHeld() & KEY_TOUCH,
                                   touch.px, touch.py);
                if (!survive_map_edits(&sp, &s_map))
                    break; /* out of memory for a mesh */
                if (tap == BOTTOM_SAVE) {
                    wanted = true;
                    saved_at = osGetTime();
                } else if (tap == BOTTOM_RESPAWN && !survive_respawn(&sp, s_settings.view)) {
                    break; /* out of memory for a mesh */
                }
            }
        }
        survive_step(&sp, dt); /* falls, food (settings open too) */
        if (farm_grow(&s_farm, &s_world, block_to_chunk((int)floorf(player.x)),
                      block_to_chunk((int)floorf(player.z)), dt, grown) &&
            !meshes_rebuild_grown(&s_world, grown)) /* blk-: or a tree (sapling.h) */
            break; /* out of memory for a mesh */
        water_flow_update(&s_flow, &s_world, dt); /* settings open too, like the sky */
        if (!meshes_water_changed(&s_world, s_flow.changed, s_flow.changed_n))
            break; /* out of memory for a mesh */
        if (!meshes_water_changed(&s_world, s_circ.changed, circuit_update(&s_circ, &s_world, dt)))
            break; /* circ-: as the water's */
        if (save_due(osGetTime(), saved_at)) {
            wanted = true;
            saved_at = osGetTime();
        }
        if (savebg_poll(&s_world, &ok)) /* a save written on the second thread */
            show_saved(ok);
        if (wanted && save_game(&live, true))
            wanted = false;
        if (lidsave_back(&s_lid, &ok)) { /* back from the lid closed or HOME */
            show_saved(ok);
            saved_at = osGetTime();
        }
        if (s_world.lost) { /* a changed chunk put away could not be saved */
            s_world.lost = 0;
            show_saved(false);
        }

        maptab_follow(&s_map, player.x, player.z, cam.yaw);
        maptab_height(&s_map, player.y);
        draw_bottom(&bp, fps.shown);
        gfxFlushBuffers();

        view_draw(&sp, &proj, s_daytime, &s_weather, &s_settings, sneak, dt); /* row 7-08 */
        frame_end(&fps, &paced);
    }

    lidsave_hook_stop();
    save_game(&live, false); /* START, or the system closing the game */
    save_world_close(&s_save);
    meshes_free();
    view_exit(); /* the sky's and the figure's memory */
    hand_exit();
    survive_exit();
    gpu_exit();
    gfxExit();
    return 0;
}
