#ifndef TEST_H
#define TEST_H

/* Tiny PC test helpers. No libraries: every check is counted, and the run
 * fails if any check fails or if no checks ran at all. */

#include <stdint.h>
#include <stdio.h>

#include "chunk_mesh.h"
#include "item.h"
#include "village.h"
#include "world.h"

extern int g_checks;
extern int g_fails;

#define CHECK_EQ_INT(actual, expected)                                              \
    do {                                                                            \
        int a_ = (actual), e_ = (expected);                                         \
        g_checks++;                                                                 \
        if (a_ != e_) {                                                             \
            g_fails++;                                                              \
            printf("FAIL %s:%d: %s is %d, expected %d\n", __FILE__, __LINE__,       \
                   #actual, a_, e_);                                                \
        }                                                                           \
    } while (0)

/* Float check. Written so that a NaN fails instead of slipping through. */
#define CHECK_NEAR(actual, expected, tol)                                           \
    do {                                                                            \
        double a_ = (actual), e_ = (expected);                                      \
        g_checks++;                                                                 \
        if (!(a_ - e_ <= (tol) && e_ - a_ <= (tol))) {                              \
            g_fails++;                                                              \
            printf("FAIL %s:%d: %s is %g, expected %g\n", __FILE__, __LINE__,       \
                   #actual, a_, e_);                                                \
        }                                                                           \
    } while (0)

/* The small test world most tests use: chunks SMALL_MIN to
 * SMALL_MIN + SMALL_CHUNKS - 1 on x and z (blocks -32 to 31) loaded with the
 * seed's ground, nothing else. In test_world_small.c. */
#define SMALL_MIN (-2)
#define SMALL_CHUNKS 4
void test_world_small(World *w, uint32_t seed);

/* The first seed from 2026 up whose small world is all dry grass land
 * (plains or hills, terrain_column()): for tests about walking on, digging
 * and lighting real ground, which a sea or a river would get in the way of.
 * Found once, then kept (test_world_small.c). */
uint32_t test_land_seed(void);

/* An id no block or item has, for a 16-bit slot's "no such block" check
 * that stays true however many blocks are added (blk-, 11-30): past the
 * blocks, or past the items once the blocks fill all 256 ids. */
#define TEST_NO_BLOCK (BLOCK_COUNT < ITEM_FIRST ? BLOCK_COUNT : ITEM_END)

/* The small test world with every block air (test_world_small.c). */
void test_world_cleared(World *w);

/* Chunk (cx, cz)'s slot in w, loaded or not (test_world_small.c). */
Chunk *test_slot_chunk(World *w, int cx, int cz);

/* One function per test file, called from test_main.c. */
void test_world_coords(void);
void test_framebuffer(void);
void test_mat4(void);
void test_texswizzle(void);
void test_blocktex(void);
void test_mesh(void);
void test_look(void);
void test_camera(void);
void test_chunk(void);
void test_chunk_ref(void);
void test_terrain(void);
void test_world(void);
void test_stream(void);
void test_stream_find(void);   /* opt- group: stream_next picks the same chunk as the whole-square search */
void test_walk(void);
void test_player(void);
void test_raycast(void);
void test_break(void);
void test_place(void);
void test_hotbar(void);
void test_bag(void);
void test_picker(void);
void test_buildtools(void); /* row 9-12: the creative build tools */
void test_buildtools_ui(void); /* row 9-12: the TOOLS panel and its wiring */
void test_build_undo(void); /* BUILD-1: undo for the build tools */
void test_build_shapes(void); /* BUILD-3: sphere, circle, replace, mirror */
void test_build_file(void); /* BUILD-2: builds saved to the card */
void test_picker_items(void); /* row 9-06: every item in the creative picker */
void test_item(void);
void test_survival(void);
void test_hud(void);
void test_bottom(void);
void test_recipe(void);
void test_craft(void);
void test_craft_draw(void);
void test_craft_list(void);
void test_save_life(void);
void test_use(void);
void test_save_bag(void);
void test_playsave(void);
void test_font(void);
void test_fps(void);
void test_sky_enclosed(void); /* PERF-3: shut in, so no sky is drawn */
void test_vauto(void);        /* IMP-1: the view steps down when frames stay late */
void test_fps_stats(void); /* PERF-1: the stats line under the counter */
void test_framepipe(void); /* OPT-3: OVERLAP's bookkeeping */
void test_overlap_set(void); /* OPT-3: the OVERLAP setting */
void test_mapstore(void);
void test_mapfar(void);
void test_mapcolor(void);
void test_maptab(void);
void test_compass(void);
void test_maptouch(void);     /* row 9-11: touch the map to place and break blocks */
void test_save_map(void);
void test_stats(void);
void test_stats_hooks(void);
void test_save_stats(void);
void test_stats_page(void);
void test_sign(void);       /* row 7-10: signs */
void test_save_signs(void); /* row 7-10: signs.dat */
void test_sign_mesh(void);  /* row 7-10: the words drawn */
void test_remoteplayer(void); /* row 9-16: other players moving */
void test_remote_tag(void);   /* row 9-16: their name tags */
void test_achieve(void);       /* row 7-07: achievements */
void test_achieve_hooks(void); /* row 7-07: where each is earned */
void test_save_achieve(void);  /* row 7-07: achievements.dat */
void test_achieve_seed(void);  /* row 7-07: an old world earns its met counts quietly */
void test_achieve_page(void);  /* row 7-07: the page and the banner */
void test_settings(void);
void test_settings_draw(void);
void test_seed(void);
void test_gamemode(void);
void test_newworld(void);
void test_newworld_at(void); /* test_newworld_at.c, called by test_newworld() */
void test_save(void);
void test_save_info(void); /* test_save_info.c, called by test_save() */
void test_save_files(void);
void test_save_free_id_full(void); /* test_save_world.c, called by test_save_files() */
void test_save_world(void);
void test_saveui(void);
void test_worldname(void);
void test_save_names(void);
void test_worldlist(void);
void test_game_update(void);    /* row 7-14, test_update.c */
void test_game_update_ui(void); /* test_update_ui.c, called by test_game_update() */
void test_worldlist_draw(void); /* test_worldlist_draw.c, called by test_worldlist() */
void test_worldlist_ask(void); /* test_worldlist_ask.c, called by test_worldlist_draw() */
void test_lidsave(void);
void test_save_backup(void);
void test_backup_more(void);
void test_ao(void);
void test_sky(void);
void test_light(void);
void test_cloud(void);
void test_cloud_cells(void); /* test_cloud_cells.c, called by test_cloud() */
void test_particles(void);
void test_held(void);
void test_heldpose(void);
void test_heldmove(void);
void test_heldfig(void);
void test_heldfloat(void);
void test_itemmodel(void); /* row 9-05: flat item models held in the hand and the figure */
void test_light_world(void);
void test_weather(void);
void test_weather_drops(void);
void test_weather_climate(void); /* test_weather_climate.c, called by test_weather_drops() */
void test_weather_save(void);
void test_save_job(void);
void test_save_job_store(void); /* the store that waits for a job */
void test_water(void);
void test_water_ref(void);
void test_biome(void);
void test_biome_tables(void); /* test_biome_tables.c, called by test_biome() */
/* A biome's grass tint on a reference grass top face (6 vertices). */
void test_ref_grass_tint(MeshVertex *face, int biome);
/* Row 4-03 (test_trees_ref.c): a reference tint for `count` vertices of a
 * leaf or grass-like plant block; other blocks are left alone. */
int test_ref_tree_tinted(int block);
void test_ref_tree_tint(MeshVertex *face, int count, int block, int biome);
int test_ref_plant(MeshVertex *out, int x, int y, int z, int block, int biome);
void test_trees(void);       /* test_trees.c: where trees and plants are */
void test_trees_place(void); /* test_trees_place.c: seamless, structures, ground */
void test_trees_mesh(void);  /* test_trees_mesh.c: solidity, raycast, meshes */
void test_structure(void);
void test_structure_world(void);
void test_structure_biome(void);
/* Row 4-05's checks of one village built in the world (test_structure_world.c). */
void test_check_village(uint32_t seed, const VillagePlan *p);
void test_flow(void);       /* row 4-04: flowing water */
void test_flow_queue(void);
void test_flow_world(void);
void test_flow_mesh(void);
void test_water_anim(void); /* overnight 11-30: water: the moving tiles */
void test_lava_anim(void);  /* fxi-: lava moves too */
void test_flow_lava(void);  /* fxi-: water hardens lava into obsidian */
void test_lava_flow(void);  /* fxi-: lava flows */
void test_water_look(void); /* overnight 11-30: water: turned tops, draw order, under water */
void test_view_cull(void); /* OPT-1: which chunks the camera can see */
void test_gpu_state(void); /* OPT-2: GPU state sent only when it changes */
void test_crosshair_mesh(void); /* OPT-6: the crosshair drawn by the GPU */
void test_bottom_dirty(void); /* OPT-7: the bottom screen drawn when it changed */
void test_flow_swim(void);
void test_mine(void);        /* row 5-05: mining takes time */
void test_dropped(void);     /* row 5-05: drops to pick up */
void test_drop_gaps(void);   /* row 5-05: drop and count rules the first tests left open */
void test_light_edge(void);  /* row 5-10: glass in the chunk next door, full light queue */
void test_stacks(void);      /* row 5-05: stacks in the slots */
void test_save_stacks(void); /* row 5-05: world.dat version 7 */
void test_tool(void);        /* row 5-08: tools mine faster and wear out */
void test_tool_craft(void);  /* row 5-08: making them, icons, wear bar */
void test_craft_table(void); /* row 5-09: the crafting table */
void test_tool_digits(void); /* row 5-08: no digits on a tool */
void test_save_ids(void); /* row 5-09: items from 128; overnight 11-30: from 256 */
void test_block_ids(void); /* overnight 11-30: block ids up to 255, boxes.dat ids in 16 bits */
void test_chest(void);    /* row 5-09: the chest block, its tiles and recipe */
void test_box(void);      /* row 5-09: what chests hold, boxes.dat */
void test_chest_ui(void); /* row 5-09: a chest's screen: open, shut, moves */
void test_chest_draw(void); /* row 5-09: a chest's screen drawn */
void test_furnace(void);       /* row 5-09: the furnace, its fire and cooking */
void test_furnace_block(void); /* row 5-09: the furnace block, its tiles and recipe, charcoal */
void test_furnace_ui(void);    /* row 5-09: a furnace's screen */
void test_furnace_draw(void);  /* row 5-09: a furnace's screen drawn */
void test_ice_see(void);           /* ice is see-through like glass */
void test_glass(void);         /* row 5-10: glass, see-through but solid */
void test_ladder(void);        /* row 5-10: ladders, hung on walls and climbed */
void test_ladder_use(void);    /* row 5-10: placing, falling, drops and climbing */
void test_door(void);          /* row 5-10: doors, their ids, picture, mesh and recipe */
void test_door_use(void);      /* row 5-10: placing, breaking, opening and walking through */
void test_bed(void);           /* row 5-10: the bed's ids, tiles, mesh and recipe */
void test_bed_use(void);       /* row 5-10: placing, breaking and walking onto a bed */
void test_bed_sleep(void);     /* row 5-10: sleeping, the bed spawn, world.dat version 9 */
void test_sneak(void);         /* row 5-11: sneaking: slow, the eye lower, never off an edge */
void test_craft_page(void);    /* row 5-10: the recipe list's second page */
void test_creature(void);      /* row 6-01: animals made with the land, falling, light */
void test_creature_mesh_farm(void); /* row 6-01: a cow, a sheep, a chicken */
void test_creature_model(void); /* OPT-5: the animals as models made once */
void test_creature_mesh(void); /* row 6-01: a pig's boxes and tiles, which are drawn */
void test_creature_walk(void); /* row 6-01b: animals wander, hop, stop at edges, float */
void test_save_creatures(void); /* row 6-01c: animals saved with the world, creatures.dat */
void test_creature_hit(void);  /* row 6-01d: R hits animals, they die and drop raw pork */
void test_pet(void);   /* pets-: taming, sitting, following, packs, cats, boxes, tiles */
void test_pet_save(void); /* pets-: a tamed pet saved with the world, old files read */
void test_pet_art(void);  /* pets-: tile art and the boxes */
void test_pet_spawn(void); /* pets-: wolf packs, village cats */
void test_underworld(void);    /* und-: the underworld's ground, sky, blocks, rift frame and timer */
void test_under_link(void); /* und-: crossing and coming home, saved apart, old saves */
void test_cross(void); /* cross-: the world left by rift saved on the save thread */
void test_vill(void);  /* vil-: villagers made in villages, home at night, saved */
void test_trade(void); /* vil-: trading with villagers, the trade panel */
void test_vill_work(void); /* vil-: jobs from work blocks, one villager to a block, work blocks in village houses */
void test_emerald(void); /* vil-: emerald ore, deep in mountains, iron pickaxe, one emerald */
void test_creature_squid(void); /* sq-: squid swim in deep water, dry on land, drop ink sacs */
void test_creature_squid_keep(void); /* sq-fix: squid near the player on the game's own load path */
void test_squid_extras(void); /* sq- extras: squid under ice, ink puff, squid sounds */
void test_circuit(void);      /* circ- group: dust falloff, torch, button, repeater, lamp, door */
void test_circuit_save(void); /* circ- group: power saved and reloaded, red ore, drops, recipes */
void test_cocoa(void);         /* cocoa- group: pods grow in 3 stages, ripe drop 3 beans */
void test_monster(void);       /* row 6-02b/c: monsters come in the dark, fade in the sun, chase and hit */
void test_farm(void);          /* row 6-03: farmland, wheat, seeds, bread and hoes */
void test_farm_use(void);      /* row 6-03b: a hoe tills, seeds plant */
void test_farm_grow(void);     /* row 6-03c: wheat grows */
void test_sfx(void);           /* row 6-04a: the sound effects made in code */
void test_sfxcue(void);        /* row 6-04c: footsteps, splashes and growls, when */
void test_music(void);         /* row 6-05: the music made in code */
void test_rail(void);          /* row 6-06a: rails that join up */
void test_vehicle(void);       /* row 6-06b: boats */
void test_cart(void);          /* row 6-06b: minecarts */
void test_ride(void);          /* row 6-06c: putting down, riding, breaking */
void test_upgrade(void);       /* row 6-07: tools upgraded twice at a table */
void test_title(void);         /* row 7-01: the title screen's camera and name */
void test_keymap(void);        /* row 7-03: which button does each action */
void test_n3ds(void);          /* row 7-13: NEW 3DS SPEED, ZL and ZR on the hotbar */
void test_n3ds_budget(void);   /* row 9-10: New 3DS view limit, pools and cache from the memory free */
void test_n3ds_save(void);     /* row 7-13: settings.dat version 4, the greyed row */
void test_vehicle_mesh(void);  /* row 6-06c: what they look like */
void test_save_vehicles(void); /* row 6-06c: vehicles.dat */
void test_camview(void);       /* row 7-08: the three camera views */
void test_figure(void);        /* row 7-08: the player figure and its skin */
void test_light_sky(void);    /* overnight 11-30: sky light */
void test_moon(void);         /* overnight 11-30: the moon's phases and night light */
void test_inflate(void);       /* row 7-12: unpacking zlib data */
void test_png(void);           /* row 7-12: reading PNG pictures */
void test_png_bad(void);       /* row 7-12: PNGs turned down, and the writer */
void test_save_crc(void);      /* fxp-: the table CRC-32 and Adler-32 against the old loops */
void test_texpack(void);       /* row 7-12: texture packs from the SD card */
void test_pack_page(void);     /* row 7-12: the textures page, settings.dat v6 */
void test_shaped(void);        /* shp-: the shaped blocks (stairs, slabs, trapdoor, fence, gate, pane) */
void test_shape_world(void);   /* shp-: and in the world: putting, opening, walking, drawn */
void test_fxs_shape(void);     /* fxs-: shaped blocks' bug sweep: water, resting, aim, bodies, slabs, lantern */
void test_fxs_support(void);   /* fxs-: rails, plants, doors, beds need a whole top under them */
void test_enchant(void);       /* sto-: enchanted tools */
void test_xp(void);            /* sto-: experience, world.dat version 11 */
void test_fish(void);          /* sto-: fishing */
void test_chest_pair(void);    /* sto-: double chests, barrels, furnace experience */
void test_enchant_ui(void);    /* sto-: the enchanting table's screen */
void test_silk(void);          /* Silk Touch: ids, offers, drops, no ore experience, saves */
void test_fix2(void);          /* fix2-: cane on snowy grass and red sand, Silk Touch snowy grass */
void test_swd(void);           /* swd- group: wood and stone swords, cobweb string */
void test_swd_iron(void);      /* swd- group: the iron pickaxe enchanted; saves of the new ids */
void test_sharp(void);         /* row 9-01: Sharpness in half points, a creature keeps the half */
void test_swd_more(void);      /* row 9-08: iron, gold and diamond swords, old saves still load */
void test_sweep(void);          /* row 9-08: a sword's sweep hits the creatures beside the target */
void test_swd_ench(void);      /* swd- group 2: the swords enchanted, two uses a block */
void test_caves(void);         /* cav- group: caves and ore in new chunks */
void test_ores(void);          /* cav- group: the ores' drops, pickaxes, smelting */
void test_gen_golden(void);    /* fxp- group: world_gen_chunk() pinned bit for bit */
void test_lava(void);          /* cav- group: lava's touch, burn and light */
void test_blk(void);           /* blk- group: wood, saplings and decor blocks */
void test_sapling(void);       /* blk- group: saplings drop, go down and grow */
void test_blk_light(void);     /* blk- group: lanterns light and their shape */
void test_light_touch(void);   /* fxp- group: a light's stale chunks, none missed */
void test_water_reuse(void);   /* fxp- group: water mesh on the blocks' light, same verts */
void test_bucket(void);        /* bkt- group: buckets take, pour, stack, creative, aim */
void test_bucket_flow(void);   /* bkt- group: buckets wake the flow, meet, generator, recipe, save, picker */
void test_outfit(void);        /* row 7-09: the look's choices, painted */
void test_outfit_page(void);   /* row 7-09: the character page */
void test_outfit_save(void);   /* row 7-09: the look in settings.dat v7 */
void test_photo(void);         /* row 7-11: photo mode */
void test_photo_file(void);    /* row 7-11: a photo's PNG file */
void test_mesh_pack(void);     /* oom- group: packed chunk meshes, seed 2026's forest fits */
void test_pack_spot(void);     /* OPT-12: packed drops and bits are the same */
void test_water_pack(void);    /* OPT-12: packed water is the same water */
void test_vshader(void);       /* OPT-9: the shorter vertex shader draws what the longer one did */
void test_mesh_pool(void);     /* oom- group: room for the meshes, far ones go first */
void test_update_ca(void);     /* ssl- group: the update check's bundled root certificates, GitHub-only links */
void test_update_pem(void);    /* ssl- group: the roots as PEM for libcurl decode back to the DER */
void test_mesh_job(void);      /* fps- group: a chunk's meshes a piece at a time, the stream within a budget */
void test_mesh_golden(void);   /* opt-mesh: golden hashes of meshes and light, kept by every speed-up */
void test_mesh_onepass(void);  /* opt-mesh: a mesh job builds each band once, counting only when short */
void test_mesh_ao_fast(void);  /* opt-mesh: the corner shadow fast path, the same bytes as the full one */
void test_mesh_edits(void);    /* opt-mesh: an edit rebuilds its own chunk now, the others it touched a frame each */
void test_mesh_idle(void);     /* opt-mesh: the mesh scratch list goes back to the heap after a while idle */
void test_mesh_pool_scan(void); /* opt-mesh: making room asks each slot once, frees the same meshes as before */
void test_chunk_sum(void);    /* opt-mesh: a chunk's light summary, kept till its blocks change */
void test_mesh_sky_edit(void); /* msky- group: sky light of an edit reaches the next chunk */
void test_mesh_edit(void);     /* medit- group: edits while a mesh job is part done */
void test_mesh_bands(void);    /* OPT-4 group: band splicing and the run of bands in view */
void test_mesh_part(void);     /* OPT-4 group: an edit rebuilds only the bands it can change */
void test_mesh_draw(void);     /* OPT-4 group: a chunk drawn as the run of bands seen */
void test_itm(void);          /* itm- group: wool, leather, the new blocks, items and recipes */
void test_atlas2(void);       /* row 9-02: the block picture twice the size, spare tiles, old packs */
void test_cane(void);         /* itm- group: sugar cane's soil, breaking, drops and growth */
void test_itm_gen(void);      /* itm- group: generated sugar cane and cobwebs */
void test_gen_job(void);      /* hitch- group: a new chunk's plans a piece at a time, the same as at once */
void test_gen_work(void);     /* core- group: land made on another core, handed over, dropped, left */
void test_stream_gen(void);   /* core- group: the stream with a worker making the land */
void test_dye(void);          /* dye- group: dye ids, sources, mixes, wool, the new blocks' looks */
void test_dye_use(void);      /* dye- group: lapis, cocoa and lily drops, planting, saving */
void test_dye_gen(void);      /* dye- group: lapis depth, cocoa on jungle logs, lily biomes */
void test_qr(void);            /* qr- group: the QR writer, the seed code, reading it back */
void test_net_msg(void);   /* mp-: every multiplayer message there and back */
void test_net_dim(void);   /* und-: the player's short step, S_DIM, C_DIM, the welcome's world */
void test_net_fuzz(void);  /* mp-: random, cut-short and oversized messages never over-read */
void test_invite(void);    /* mp-: invite codes, typos refused; name tags */
void test_hostaddr(void);  /* host.name:port for a server behind a tunnel */
void test_proxy(void);     /* mp-: PROXY protocol v1/v2 from a local tunnel; loopback never banned or counted */
void test_netclient(void); /* mp-: the client core: join, players, edits, ping, kick */
void test_server(void);       /* mp-: three bots on the server: moves and edits in range only, reach, chest */
void test_server_admin(void); /* mp-: kick, ban, unban and edits kept over a restart */
void test_server_seed(void);  /* mp-: a missing seed is picked and written into server.cfg */
void test_server_things(void); /* mp-: creatures sent only on change, far ones at 5 Hz */
void test_server_circ(void);   /* mp-: a lever one bot throws lights a lamp and opens a door for the other */
void test_survive_world(void); /* mp-: a new world starts with no drops, digging, line or stats from the last */
void test_netchat(void);      /* mp-: a server's chat and signs shown, and a sign rubbed out reaches the others */
void test_chatinput(void);   /* mp-: when the chat keyboard may open, and what a typed line sends */
void test_server_mobs(void); /* mp-: pets and trades run by the server */
void test_remote_skin(void);  /* rem-: other players drawn in their own look: own skin tiles, painted on arrival and change */
void test_melon(void); /* mel-: pumpkin and melon patches, stems, growth, drops, seeds */
void test_server_speed(void); /* mp-: the server's limits on walking, riding, falling and rising: a legal player never pulled back */
void test_server_rift(void); /* und-: the underworld on a server */
void test_knock(void);        /* mp-: a monster's hit on a server knocks the player away from it */
void test_server_box(void);    /* mp-: both halves of a double chest, no taps before they come, a furnace runs on */
void test_netplay(void);  /* join-: two games on the server core: edits both ways, kick, gone */
void test_joinform(void); /* join-: name tags and codes checked, the join form kept */
void test_game_net_mirror(void); /* join-: the server's animals and drops into the game's */
void test_game_net_remotes(void); /* join-: the other players into remoteplayer.h's table */

/* Row 3-03's reference torch light (test_light.c): fills a table for chunk
 * c and its neighbours (nb as chunk_mesh.h, NULL entries air) from the rule
 * in light.h; test_ref_level() reads it for local (x, y, z), x and z from
 * -CHUNK_SIZE to 2 * CHUNK_SIZE - 1 (0 outside, or outside the world). */
void test_ref_light(const Chunk *c, const Chunk *const nb[NB_COUNT]);
int test_ref_level(int x, int y, int z);

/* The reference sky light (test_light_sky.c; overnight 11-30: lighting),
 * from the rule in light_sky.h, as test_ref_light() and test_ref_level():
 * LIGHT_SKY above the world, 0 below it or outside the table. */
void test_ref_sky(const Chunk *c, const Chunk *const nb[NB_COUNT]);
int test_ref_sky_level(int x, int y, int z);

/* Row 3-01's reference corner shadow (test_ao.c): the level (0 to
 * MESH_AO_OPEN) of corner `corner` of face `face` of the block at (bx, by,
 * bz), from the rule in chunk_mesh.h, solid() answering for every cell. */
int test_ref_ao(int (*solid)(void *ctx, int x, int y, int z), void *ctx,
                int bx, int by, int bz, int face, int corner);

#endif
