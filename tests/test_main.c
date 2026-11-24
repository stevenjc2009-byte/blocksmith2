#include "test.h"

int g_checks = 0;
int g_fails = 0;

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0); /* a crash after a failed check keeps its line */
    test_world_coords();
    test_framebuffer();
    test_mat4();
    test_texswizzle();
    test_blocktex();
    test_mesh();
    test_look();
    test_camera();
    test_chunk();
    test_chunk_ref();
    test_terrain();
    test_biome();
    test_world();
    test_stream();
    test_walk();
    test_player();
    test_raycast();
    test_break();
    test_place();
    test_hotbar();
    test_bag();
    test_picker();
    test_item();
    test_survival();
    test_hud();
    test_bottom();
    test_recipe();
    test_craft();
    test_craft_draw();
    test_craft_list();
    test_save_life();
    test_use();
    test_mine();
    test_tool();
    test_tool_craft();
    test_craft_table();
    test_tool_digits();
    test_save_ids();
    test_chest();
    test_box();
    test_chest_ui();
    test_chest_draw();
    test_furnace();
    test_furnace_ui();
    test_furnace_block();
    test_furnace_draw();
    test_glass();
    test_ladder();
    test_ladder_use();
    test_dropped();
    test_stacks();
    test_save_stacks();
    test_save_bag();
    test_playsave();
    test_font();
    test_fps();
    test_settings();
    test_seed();
    test_gamemode();
    test_newworld();
    test_save();
    test_save_files();
    test_save_world();
    test_saveui();
    test_worldname();
    test_save_names();
    test_worldlist();
    test_lidsave();
    test_save_backup();
    test_ao();
    test_sky();
    test_light();
    test_cloud();
    test_particles();
    test_held();
    test_light_world();
    test_weather();
    test_weather_drops();
    test_weather_save();
    test_save_job();
    test_water();
    test_water_ref();
    test_structure();
    test_structure_world();
    test_structure_biome();
    test_flow();
    test_flow_queue();
    test_flow_world();
    test_flow_mesh();
    test_flow_swim();
    test_trees();
    test_trees_place();
    test_trees_mesh();

    printf("PC tests: %d checks, %d failed\n", g_checks, g_fails);
    if (g_checks == 0) {
        printf("FAIL: no checks ran\n");
        return 1;
    }
    return g_fails ? 1 : 0;
}
