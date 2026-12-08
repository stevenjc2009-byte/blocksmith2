#include <3ds.h>
#include <math.h>

#include "block.h"
#include "bottom_dirty.h"
#include "chunk.h"
#include "controls.h"
#include "frame.h"
#include "gpu_pipe.h"
#include "game.h"
#include "game_net.h"
#include "bed.h" /* FEAT-1: bed_night() */
#include "hand.h"
#include "hints.h" /* FEAT-1 */
#include "hopper.h"
#include "sfx.h"
#include "sound.h"
#include "survive.h"
#include "joinscreen.h"
#include "lightning.h" /* LIGHT-5 */
#include "look.h"
#include "mech.h"
#include "mech_rules.h"
#include "potion.h"
#include "meshes.h"
#include "photo_play.h"
#include "savebg.h"
#include "sfx.h"
#include "sky.h"
#include "sound.h"
#include "sneak.h"
#include "survive_world.h" /* PLAY-3: the fires */
#include "under.h" /* PLAY-3: the worlds it rains in (DIM-1: dim.h's rows with a day) */
#include "stats.h"
#include "remoteplayer_draw.h"
#include "survive_chat.h"
#include "survive_life.h"
#include "survive_wp.h" /* UI-1 */
#include "texpack_glue.h"
#include "under_play.h" /* und-; survive_ride.h too */
#include "view.h"
#include "ambient.h"   /* FEAT-9 */
#include "light_sky.h" /* FEAT-9: the sky light at the head */
#include "walk.h"
#include "waypoint.h" /* UI-1 */

/* A game's frames (game.h), moved out of main.c. On a server (row 9-15,
 * g->net) nothing is saved, the server grows the crops, runs the water
 * and keeps the stats, and the game ends back on the start screens. */

static Ambient s_ambient; /* FEAT-9: zeroed, it works as it is */

/* The bottom screen (bottom.h), the save message while it lasts. Its
 * picture stands on its side like the top screen's (gfxGetFramebuffer()
 * calls it 240 wide and 320 tall), so the sizes are passed swapped. OPT-7:
 * drawn (and its cache flushed) only when bottom_dirty.h says it changed. */
/* BUILD-6: what droppers threw out, and the notes played, quieter further
 * from the player. */
static void fired(const Circuits *c, const Player *p)
{
    int i;

    circuit_fired_drops(c, survive_drops());
    for (i = 0; i < c->fired_n; i++)
        if (c->fired[i].block == BLOCK_NOTE_BLOCK) {
            float dx = (float)c->fired[i].at[0] + 0.5f - p->x, dy = (float)c->fired[i].at[1] + 0.5f - p->y,
                  dz = (float)c->fired[i].at[2] + 0.5f - p->z;

            sound_play_rate(SFX_NOTE, note_heard(sqrtf(dx * dx + dy * dy + dz * dz)), note_rate(c->fired[i].id));
        }
}

static void draw_bottom(const Game *g, BottomDirty *d)
{
    u16 fw = 0, fh = 0;
    u8 *fb;
    SaveUiMessage msg = osGetTime() < g->msg_until ? g->msg : SAVEUI_NONE;
    bool always;
    uint32_t key = bottom_key(&g->bp, msg, g->fps.shown, &always);

    if (!bottom_dirty_step(d, key, always))
        return; /* both pictures already show it */
    fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);
    bottom_draw_bgr8(fb, fh, fw, &g->bp, msg, g->fps.shown);
    GSPGPU_FlushDataCache(fb, (u32)fw * fh * 3);
}

GameEnd game_loop(Game *g)
{
    Player *player = &g->player;
    Camera *cam = &g->cam;
    const SurviveParts *sp = &g->sp;
    u64 last, saved_at;
    uint32_t stale;
    bool ok, wanted = false; /* wanted: SAVE or the autosave, to start */
    bool sneak = false; /* D-pad Down: sneaking (row 5-11, sneak.h) */
    bool run = false;   /* sprinting this frame (MECH-7) */
    int grown[3];       /* farm_grow()'s crop */
    int view, vstep;    /* IMP-1: the setting less the steps taken down by itself; what vauto did */
    BottomDirty bottom; /* OPT-7 */

    /* Making the world took a while: time, frame pacing and the frame count
     * start again from now. A (PLAY or OPEN) also turns right, so keys
     * still held from the start screens do nothing until they are let go. */
    last = osGetTime();
    saved_at = last;
    g->paced = svcGetSystemTick();
    fps_init(&g->fps, g->paced);
    vauto_init(&g->vauto); /* IMP-1: a new game starts from the player's own view */
    hints_init(hints_live()); /* FEAT-1: a bed the world already has is not news */
    bottom_dirty_init(&bottom);
    hidScanInput();
    stale = keys_held();
    while (aptMainLoop()) {
        LookInput in;
        float yaw_rate, pitch_rate, vx, vz, dt;
        u32 hits = 0; /* row 9-15: the keys down in play, for the server */
        u64 now;

        gpu_overlap(g->settings.overlap); /* OPT-3: comes in between frames */
        hidScanInput();
        stale &= keys_held(); /* a key let go is no longer left out */
        if (hidKeysDown() & KEY_START)
            return g->net ? GAME_TITLE : GAME_EXIT; /* a server: leave it (game.c) */
        if (hidKeysDown() & KEY_SELECT)
            settings_select(&g->settings); /* row 7-11: in photo mode, leaves it */

        /* Turn and walk by time passed, so the speed is the same at any
         * frame rate. A long pause (the Home Menu) counts as at most a tenth
         * of a second. */
        now = osGetTime();
        dt = (float)(now - last) / 1000.0f;
        last = now;
        if (dt > 0.1f) {
            dt = 0.1f;
            bottom_dirty_force(&bottom); /* OPT-7: after a pause the screen may be another's */
        }
        g->daytime = sky_advance(g->daytime, mech_time(photo_time(&g->settings.photo, dt))); /* frozen? MECH-27 */
        mech_weather(&g->weather, dt);
        mech_rain(mech_live(), g->weather.strength >= 0.5f && dim_info(g->world.dim)->weather); /* MECH-16, DIM-9 */
        if (lightning_step(lightning_live(), g->weather.strength, dim_info(g->world.dim)->weather, dt))
            sound_play(SFX_THUNDER, 1.0f); /* LIGHT-5 */
        if (ambient_due(&s_ambient, dt)) { /* FEAT-9: drips, wind, birds, crickets */
            float vol = 0.0f;
            int id = ambient_pick(&s_ambient,
                                  light_sky_world(&g->world, (int)floorf(player->x),
                                                  (int)floorf(player->y + PLAYER_EYE), (int)floorf(player->z)),
                                  g->daytime, g->weather.strength, g->world.dim == UNDER_OVER, &vol);

            if (id >= 0)
                sound_play(id, vol);
        }
        run = false;
        hand_step(&g->world, dt);
        hand_rain(&g->world, dim_info(g->world.dim)->weather ? g->weather.strength : 0.0f,
                  player->x, player->z, dt); /* LIGHT-14 */
        hand_air(&g->world, dim_info(g->world.dim)->specks, player->x, player->y + PLAYER_EYE, player->z, dt);
        if (photo_step(sp, &g->settings, &stale, dt)) { /* row 7-11: photo mode, photo_play.h */
        } else if (g->settings.open) {
            /* The settings screen: the player stands still; a drag into
             * the crafting grid ends. */
            g->craft.drag = CRAFT_NONE;
            read_settings(&g->settings);
        } else if (bottom_dead(&g->bp)) {
            player_step(player, &g->world, 0.0f, 0.0f, dt); /* dead: still, but falls */
        } else {
            read_look(&in, stale);
            in.dead = g->settings.dead; /* FEAT-3 */
            look_rates(&in, settings_look_deg(&g->settings), g->settings.invert, &yaw_rate,
                       &pitch_rate);
            camera_turn(cam, yaw_rate * dt, pitch_rate * dt);
            view_switch(&g->settings); /* row 7-08: first person, behind, in front */
            if (!survive_ride(sp, dt)) { /* row 6-06c: a boat or cart moves the player */
                read_walk(cam, player, &g->world, dt, &sneak, &vx, &vz);
                run = read_sprint(sp->survival, sp->rules, !sneak && !player_in_water(&g->world, player, NULL), dt, &vx, &vz); /* PLAY-5 */
                vx *= potion_speed(potion_live()); /* PLAY-8: swiftness */
                vz *= potion_speed(potion_live());
                game_net_knock(&vx, &vz, dt); /* mp-: a monster's push on a server */
                survive_knock(&vx, &vz, dt); /* and offline, the same push */
                player_step(player, &g->world, vx, vz, dt);
            }
        }
        cam->x = player->x;
        cam->y = player->y + sneak_eye(sneak && !survive_riding());
        cam->z = player->z;
        mech_noise(mech_live(), run, sneak && !survive_riding()); /* MECH-7 */
        if (!g->net) {
            stats_frame(dt, player->x, player->z, survive_riding()); /* row 7-06 (stats.h) */
            stats_altitude(player->y); /* MECH-24 */
        }
        view = vauto_view(&g->vauto, g->settings.view, STREAM_VIEW_MIN);
        /* New chunks and meshes round where the player now is, 7 ms a frame (fps-). */
        if (!meshes_stream(&g->world, block_to_chunk((int)floorf(player->x)),
                           block_to_chunk((int)floorf(player->z)), view, MESHES_FRAME))
            break; /* out of memory for a mesh */
        if (!g->settings.open && !g->settings.photo.on) {
            hits = keys_down() & ~stale;
            if (!bottom_dead(&g->bp) && !survive_hands(sp, keys_down(), keys_held() & ~stale, dt))
                break; /* out of memory for a mesh */
            {
                touchPosition touch;
                BottomTap tap;

                hidTouchRead(&touch); /* a tap, or a drag into the crafting grid */
                tap = bottom_input(&g->bp, hidKeysDown() & KEY_TOUCH, hidKeysHeld() & KEY_TOUCH,
                                   touch.px, touch.py);
                if (!survive_map_edits(sp, &g->map))
                    break; /* out of memory for a mesh */
                if (g->map.wp_ask) { /* UI-1: a column tapped in waypoint mode */
                    survive_wp_ask(&g->map, g->world.dim, g->net);
                    bottom_dirty_force(&bottom); /* OPT-7: the keyboard was over it */
                    stale = keys_held(); /* keys that shut the keyboard press nothing */
                }
                if (tap == BOTTOM_SAVE && !g->net) {
                    wanted = true;
                    saved_at = osGetTime();
                } else if (tap == BOTTOM_CHAT) {
                    survive_chat_edit(g->net); /* mp-: the CHAT button, a server's SAVE spot */
                    bottom_dirty_force(&bottom); /* OPT-7: the keyboard was over it */
                    stale = keys_held(); /* keys that shut the keyboard press nothing */
                } else if (tap == BOTTOM_RESPAWN) {
                    if (!(g->net ? game_net_respawn(sp, view) /* und-: spills, and up first */
                                 : under_respawn(sp, &g->flow, &g->circ, view)))
                        break; /* out of memory for a mesh */
                }
            }
        }
        if (g->net)
            survive_step(sp, dt); /* falls, food (settings open too) */
        else if (under_step(sp, &g->flow, &g->circ, dt)) /* und-: survive_step(), then a rift crossed */
            game_save(g, false);
        if (g->net) { /* row 9-15: the server's news, then ours */
            if (!game_net_frame(sp, sneak, hits, dt)) {
                joinscreen_left(game_net_reason());
                return GAME_TITLE;
            }
            texpack_glue_remotes(remote_players()); /* the others' looks into the atlas */
        } else {
            g->farm.rain = g->weather.raining; /* rain waters the farmland */
            if (farm_grow(&g->farm, &g->world, block_to_chunk((int)floorf(player->x)),
                          block_to_chunk((int)floorf(player->z)), dt, grown) &&
                !meshes_rebuild_grown(&g->world, grown)) /* blk-: or a tree (sapling.h) */
                break; /* out of memory for a mesh */
            water_flow_update(&g->flow, &g->world, dt); /* settings open too, like the sky */
            if (!meshes_water_changed(&g->world, g->flow.changed, g->flow.changed_n))
                break; /* out of memory for a mesh */
            if (!meshes_water_changed(&g->world, g->circ.changed, circuit_update(&g->circ, &g->world, dt)))
                break; /* circ-: as the water's */
            fired(&g->circ, player); /* BUILD-6 */
            if (!meshes_water_changed(&g->world, g_survive_world.fires.changed,
                                      fire_update(&g_survive_world.fires, &g->world,
                                                  g->weather.raining && dim_info(g->world.dim)->weather, dt)))
                break; /* PLAY-3: the blocks burned away, as the water's */
            if (save_due(osGetTime(), saved_at) ||
                (g->saving && save_pend_due(save_here(&g->save)) && osGetTime() - saved_at >= 10000)) {
                wanted = true; /* OPT-14b: or the chunks put away since past their cap: an early autosave */
                saved_at = osGetTime();
            }
            if (savebg_poll(&g->world, &ok)) /* a save written on the second thread */
                game_show_saved(g, ok);
            if (wanted && game_save(g, true))
                wanted = false;
            if (lidsave_back(&g->lid, &ok)) { /* back from the lid closed or HOME */
                game_show_saved(g, ok);
                saved_at = osGetTime();
            }
            if (g->world.lost) { /* a changed chunk put away could not be saved */
                g->world.lost = 0;
                game_show_saved(g, false);
            }
        }

        maptab_follow(&g->map, player->x, player->z, cam->yaw);
        maptab_height(&g->map, player->y);
        g->map.others = g->net ? remote_players() : NULL; /* FEAT-10: the others as dots */
        maptab_mark(&g->map, mech_live()->has_death && mech_live()->death_dim == g->world.dim, mech_live()->death_x, mech_live()->death_z); /* MECH-10 */
        waypoints_live()->dim = (uint8_t)g->world.dim; /* UI-1: this world's waypoints drawn */
        { /* FEAT-1: a first-time hint, kept with the settings at the next save */
            HintsFrame hf = { g->rules.mode == GAMEMODE_SURVIVAL, g->bag.open, g->craft.open, g->survival.bed,
                              g->world.dim == UNDER_OVER && bed_night(g->daytime) };
            hints_step(hints_live(), &g->settings.hints, &hf, dt);
        }
        draw_bottom(g, &bottom); /* flushes what it draws (OPT-7) */

        mat4_persp_tilt(&g->proj, settings_fov_rad(&g->settings), 400.0f / 240.0f, 0.1f, 160.0f); /* FEAT-11: as chosen now */
        view_draw(sp, &g->proj, g->daytime, &g->weather, &g->settings, view, sneak, dt); /* row 7-08 */
        if (g->settings.fps) /* PERF-1: only when it is shown */
            fps_sample(&g->fps, meshes_drawn(), meshes_held(), (int)(linearSpaceFree() >> 20));
        /* IMP-1: late frames, not while chunks are still being made, step the view down; good ones give it back. */
        vstep = vauto_frame(&g->vauto, svcGetSystemTick(), meshes_busy(&g->world), g->settings.view, STREAM_VIEW_MIN);
        if (vstep != VAUTO_SAME)
            game_show_view(g, vstep == VAUTO_RAISE);
        frame_end(&g->fps, &g->paced);
    }
    return GAME_EXIT; /* the system closing the game, or out of memory for a mesh */
}
