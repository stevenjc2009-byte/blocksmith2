#---------------------------------------------------------------------------------
# Blocksmith 2 build.
#
#   make          PC tests, then blocksmith2.3dsx and blocksmith2.cia
#   make test     PC tests only (host gcc, no 3DS tools)
#   make 3dsx     PC tests, then the .3dsx
#   make clean    remove everything the build made
#
# Based on the devkitPro 3DS application template
# (C:/devkitPro/examples/3ds/templates/application/Makefile), with PC tests and
# a .cia step added.
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# Game details
#---------------------------------------------------------------------------------
TARGET		:=	blocksmith2
BUILD		:=	build
SOURCES		:=	source lib/quirc
DATA		:=	data
INCLUDES	:=	include lib/quirc
GRAPHICS	:=	gfx
GFXBUILD	:=	$(BUILD)

APP_TITLE	:=	Blocksmith 2
APP_DESCRIPTION	:=	Build, mine and explore
APP_AUTHOR	:=	Homebrew
ICON		:=	meta/icon.png

# Version (kickoff answer K-7: start at 0.1).
VERSION_MAJOR	:=	0
VERSION_MINOR	:=	3
VERSION_MICRO	:=	1

#---------------------------------------------------------------------------------
# PC tests: pure C files that build with the host compiler, plus tests/*.c
#---------------------------------------------------------------------------------
HOSTCC		?=	gcc
HOST_BUILD	:=	build-host
CORE_SOURCES	:=	source/world_coords.c source/framebuffer.c source/mat4.c \
			source/texswizzle.c source/blocktex.c source/blocktex_sky.c source/blocktex_village.c source/block.c source/mesh.c \
			source/look.c source/camera.c source/chunk.c source/chunk_sum.c source/chunk_mesh.c \
			source/terrain.c source/terrain_ground.c source/terrain_fill.c source/biome.c \
			source/terrain_noise.c source/terrain_spawn.c source/terrain_grid.c source/world.c \
			source/walk.c source/player.c source/body.c source/raycast.c source/shape_face.c source/place.c source/hotbar.c source/bag.c source/picker.c source/playsave.c \
			source/font.c source/fps.c source/stream.c source/settings.c source/settings_draw.c source/settings_keys.c \
			source/seed.c source/gamemode.c source/newworld.c source/save.c source/save_crc.c source/save_set.c source/save_info.c source/save_files.c source/save_region.c source/save_pend.c source/saveui.c \
			source/worldname.c source/save_worlds.c source/worldlist.c source/lidsave.c \
			source/save_backup.c source/save_stage.c source/sky.c source/sky_enclosed.c source/vauto.c source/light.c source/light_world.c source/light_sky.c source/light_sky_world.c source/cloud.c \
			source/particles.c source/held.c source/weather.c source/save_job.c source/save_leave.c 			source/water.c source/water_mesh.c \
			source/structure_templates.c source/structure.c source/village.c source/village_site.c \
			source/village_apply.c source/village_cache.c source/village_ctx.c source/ruins.c source/worldgen.c \
			source/water_flow.c source/water_rules.c source/lava_rules.c \
			source/blocktex_water.c source/water_anim.c source/water_look.c \
			source/trees.c source/trees_shape.c source/trees_plants.c source/blocktex_trees.c \
			source/item.c source/survival.c source/hud.c source/deathui.c source/bottom.c source/use.c source/mine.c source/dropped.c source/dropped_room.c \
			source/recipe.c source/craft.c source/craft_list.c source/blocktex_items.c source/tool.c \
			source/blocktex_boxes.c source/box.c source/chest.c source/save_boxes.c \
			source/furnace.c source/furnace_ui.c source/blocktex_house.c \
			source/chunk_layers.c source/door.c source/bed.c source/sneak.c \
			source/creature.c source/creature_spawn.c source/creature_walk.c source/creature_mesh.c source/creature_model.c source/breed.c source/blocktex_animals.c \
			source/save_creatures.c source/creature_hit.c source/creature_squid.c source/blocktex_food.c source/blocktex_monsters.c \
			source/pet.c source/pet_spawn.c source/blocktex_pet.c source/blocktex_spare.c source/creature_mesh_pet.c \
			source/vill.c source/vill_work.c source/vill_spawn.c source/trade.c source/trade_ui.c source/blocktex_vill.c source/blocktex_melon.c source/creature_mesh_vill.c \
			source/monster.c source/farm.c source/blocktex_farm.c source/sfx.c source/sfxcue.c source/music.c \
			source/rail.c source/blocktex_ride.c \
			source/vehicle.c source/vehicle_cart.c source/ride.c source/vehicle_mesh.c source/save_vehicles.c \
			source/title_view.c source/keymap.c source/n3ds.c source/n3ds_budget.c \
			source/break.c source/use_mined.c source/maptouch.c source/maptouch_draw.c \
			source/mapstore.c source/mapcolor.c source/maptab.c source/maptab_draw.c source/save_map.c source/compass.c \
			source/stats.c source/save_stats.c source/waypoint.c source/waypoint_draw.c source/save_waypoints.c source/invsort.c \
			source/achieve.c source/save_achieve.c source/achieve_draw.c \
			source/sign.c source/save_signs.c source/sign_mesh.c source/blocktex_sign.c \
			source/camview.c source/heldpose.c source/figure.c source/skin.c source/remote_skins.c \
			source/inflate.c source/png.c source/png_write.c source/texpack.c source/settings_pack.c \
			source/shape.c source/chunk_state.c source/shape_mesh.c source/shape_world.c \
			source/save_shape.c source/blocktex_shape.c source/recipe_shape.c \
			source/enchant.c source/blocktex_sto.c source/xp.c source/fish.c \
			source/chest_pair.c source/enchant_ui.c source/silk.c \
			source/caves.c source/ores.c source/ores_emerald.c source/lava.c source/blocktex_ores.c source/stars.c source/hurtflash.c source/blob_shadow.c source/blocktex_looks.c \
			source/blk.c source/blocktex_blk.c source/recipe_blk.c source/sapling.c source/mesh_blk.c \
			source/bucket.c source/blocktex_bucket.c \
			source/outfit.c source/settings_outfit.c source/outfit_draw.c \
			source/photo.c source/photo_draw.c source/photo_file.c \
			source/update_ver.c source/update_json.c source/update.c source/update_draw.c \
			source/mesh_pack.c source/gpu_shade.c source/mesh_pool.c source/chunk_mesh_all.c source/chunk_mesh_ao.c source/grass_tint.c source/mesh_edits.c source/mesh_job.c source/mesh_bands.c source/stream_work.c source/gen_job.c source/gen_state.c source/gen_work.c source/stream_gen.c source/gen_core.c source/world_held.c \
			source/update_trust.c source/update_ca.c source/update_ca_a.c source/update_ca_b.c source/update_pem.c \
			source/cane.c source/blocktex_itm.c source/trees_cane.c source/trees_more.c source/trees_wet.c source/gen_more.c source/melon.c source/trees_melon.c source/caves_webs.c \
			source/itemmodel.c source/dye.c source/recipe_dye.c source/blocktex_dye.c source/trees_cocoa.c source/cocoa.c source/blocktex_cocoa.c \
			source/circ.c source/circuit.c source/circuit_power.c source/circuit_net.c source/blocktex_circ.c \
			source/under_gen.c source/under_blk.c source/more_blk.c source/recipe_more.c source/item_more.c source/recipe_item.c source/item_milk.c source/item_clock.c source/tool_more.c source/item_zoom.c source/item_bottle.c source/blocktex_item_more.c source/blocktex_item_a.c source/blocktex_item_b.c source/blocktex_item_c.c source/mesh_more.c source/vine.c source/blocktex_more.c source/blocktex_more2.c source/blocktex_more3.c source/blocktex_under.c source/under_sky.c source/under_portal.c source/under_link.c \
			source/build.c source/build_job.c source/buildui.c source/build_undo.c source/build_shapes.c source/build_file.c \
			source/qr.c source/qr_data.c source/qr_penalty.c source/seedqr.c source/seedqr_read.c source/camgrey.c \
			source/net_buf.c source/net_msg.c source/net_msg2.c source/net_msg3.c source/net_list.c source/net_frame.c \
			source/invite.c source/hostaddr.c source/netname.c source/net_gen.c source/netclient.c source/netclient_recv.c source/netclient_edits.c source/netclient_dim.c source/netclient_more.c \
			source/remoteplayer.c source/remoteplayer_tag.c \
			source/netplay.c source/joinform.c source/joinform_draw.c source/view_cull.c source/crosshair_mesh.c source/bottom_dirty.c source/game_net_mirror.c source/game_net_remotes.c source/survive_world.c source/netbox.c source/netchat.c source/chatinput.c source/netsleep.c source/knock.c source/netmobs.c \
			source/sprint.c \
			source/armor.c source/blocktex_armor.c source/hud_armor.c source/save_armor.c source/recipe_play.c source/arrow.c source/blocktex_bow.c source/fire.c source/fire_hurt.c source/blocktex_fire.c source/crops.c source/blocktex_crop.c source/shears.c source/blocktex_kit.c source/ench_play.c source/anvil.c source/anvil_ui.c source/potion.c source/brew_ui.c source/blocktex_brew.c source/boss.c source/lightning.c source/specks.c source/ripple.c \
			source/framepipe.c \
			source/mech.c source/mech_food.c source/mech_rules.c \
			source/build_blk.c source/piston.c source/blocktex_build.c source/recipe_build.c \
			source/hopper.c source/circuit_build.c source/deco.c source/deco_mesh.c 			source/loot.c source/snow.c source/blocktex_world1.c \
			source/wild.c source/wild_fish.c source/horse.c source/creature_mesh_wild.c source/dungeon.c source/mineshaft.c \
			source/dim.c source/dim_banner.c source/dim_story.c source/dim_crop.c source/blocktex_dim.c source/glass_gen.c
CORE_SOURCES	+=	source/hints.c source/save_prefs.c # v0.4.0 FEAT-1
CORE_SOURCES	+=	source/settings_more.c # v0.4.0 FEAT-2
CORE_SOURCES	+=	source/infopanel.c # v0.4.0 FEAT-5
CORE_SOURCES	+=	source/ambient.c # v0.4.0 FEAT-9
CORE_SOURCES	+=	source/worldthumb.c # v0.4.0 FEAT-6
TEST_SOURCES	:=	$(wildcard tests/*.c)
# mp-: the dedicated server's world and rules (no sockets), tested on the PC
SERVER_CORE	:=	$(wildcard server/srv_*.c)

# Row 9-13: quirc (ISC licence, lib/quirc), the QR reader. Built apart from our own
# code: our flags (-Wextra -Werror) are not its.
QUIRC_OBJS	:=	$(patsubst lib/quirc/%.c,$(HOST_BUILD)/quirc_%.o,$(wildcard lib/quirc/*.c))

# Row 7-14: the game's version, for the update check (update_ver.h).
VERSION_DEFS	:=	-DVERSION_MAJOR=$(VERSION_MAJOR) -DVERSION_MINOR=$(VERSION_MINOR) \
			-DVERSION_MICRO=$(VERSION_MICRO)

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -O2 -mword-relocations \
			-ffunction-sections \
			$(ARCH)

CFLAGS	+=	$(INCLUDE) -D__3DS__ $(VERSION_DEFS) $(EXTRA_DEFS)

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS	:= -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lctru -lm

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(PORTLIBS) $(CTRULIB)


#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(GRAPHICS),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
PICAFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.v.pica)))
SHLISTFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.shlist)))
GFXFILES	:=	$(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.t3s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

#---------------------------------------------------------------------------------
ifeq ($(GFXBUILD),$(BUILD))
export T3XFILES :=  $(GFXFILES:.t3s=.t3x)
else
export ROMFS_T3XFILES	:=	$(patsubst %.t3s, $(GFXBUILD)/%.t3x, $(GFXFILES))
export T3XHFILES		:=	$(patsubst %.t3s, $(BUILD)/%.h, $(GFXFILES))
endif

export OFILES_SOURCES 	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES)) \
			$(PICAFILES:.v.pica=.shbin.o) $(SHLISTFILES:.shlist=.shbin.o) \
			$(addsuffix .o,$(T3XFILES))

export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES	:=	$(PICAFILES:.v.pica=_shbin.h) $(SHLISTFILES:.shlist=_shbin.h) \
			$(addsuffix .h,$(subst .,_,$(BINFILES))) \
			$(GFXFILES:.t3s=.h)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export _3DSXDEPS	:=	$(OUTPUT).smdh

export APP_ICON := $(TOPDIR)/$(ICON)

export _3DSXFLAGS += --smdh=$(CURDIR)/$(TARGET).smdh

.PHONY: all test 3dsx cia art clean server

#---------------------------------------------------------------------------------
all: cia

#---------------------------------------------------------------------------------
# PC tests. The run fails the build if any check fails or none ran.
#---------------------------------------------------------------------------------
test: $(HOST_BUILD)/tests.exe
	@$(HOST_BUILD)/tests.exe

$(HOST_BUILD)/quirc_%.o: lib/quirc/%.c $(wildcard lib/quirc/*.h) Makefile
	@mkdir -p $(HOST_BUILD)
	@$(HOSTCC) -std=c11 -O1 -Wall -c $< -o $@

$(HOST_BUILD)/tests.exe: $(TEST_SOURCES) $(CORE_SOURCES) $(SERVER_CORE) $(QUIRC_OBJS) $(wildcard tests/*.h include/*.h server/*.h) Makefile
	@mkdir -p $(HOST_BUILD)
	@echo host gcc: tests
	@$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -Iinclude -Ilib/quirc -Itests -Iserver $(VERSION_DEFS) \
		$(TEST_SOURCES) $(CORE_SOURCES) $(SERVER_CORE) $(QUIRC_OBJS) -o $@

#---------------------------------------------------------------------------------
# The dedicated server and its PC test bots (server/Makefile, plain gcc;
# on the server box itself: make -C server). tools/mp-bots.sh runs them.
#---------------------------------------------------------------------------------
server:
	@$(MAKE) --no-print-directory -C server CC=$(HOSTCC)

#---------------------------------------------------------------------------------
# Art drawn in code (kickoff answer F-4): icon, Home Menu banner, banner sound.
#---------------------------------------------------------------------------------
ART	:=	meta/icon.png meta/banner.png meta/banner.wav

art: $(ART)

$(ART) &: tools/make_art.py
	@echo art: $^
	@py -3 tools/make_art.py meta

#---------------------------------------------------------------------------------
3dsx: test $(ART) $(BUILD) $(GFXBUILD) $(DEPSDIR) $(ROMFS_T3XFILES) $(T3XHFILES)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
# .cia for the Home Menu (kickoff answer T-8).
#---------------------------------------------------------------------------------
cia: 3dsx
	@echo bannertool: banner and icon
	@bannertool makebanner -i meta/banner.png -a meta/banner.wav -o $(BUILD)/banner.bnr > /dev/null
	@bannertool makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" \
		-i meta/icon.png -o $(BUILD)/icon.icn > /dev/null
	@echo makerom: $(TARGET).cia
	@makerom -f cia -o $(TARGET).cia -elf $(TARGET).elf -rsf meta/$(TARGET).rsf \
		-icon $(BUILD)/icon.icn -banner $(BUILD)/banner.bnr -exefslogo -target t \
		-major $(VERSION_MAJOR) -minor $(VERSION_MINOR) -micro $(VERSION_MICRO)

$(BUILD):
	@mkdir -p $@

ifneq ($(GFXBUILD),$(BUILD))
$(GFXBUILD):
	@mkdir -p $@
endif

ifneq ($(DEPSDIR),$(BUILD))
$(DEPSDIR):
	@mkdir -p $@
endif

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(HOST_BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf $(TARGET).cia $(GFXBUILD)

#---------------------------------------------------------------------------------
$(GFXBUILD)/%.t3x	$(BUILD)/%.h	:	%.t3s
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@tex3ds -i $< -H $(BUILD)/$*.h -d $(DEPSDIR)/$*.d -o $(GFXBUILD)/$*.t3x

#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS)

$(OFILES_SOURCES) : $(HFILES)

$(OUTPUT).elf	:	$(OFILES)

#---------------------------------------------------------------------------------
%.bin.o	%_bin.h :	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------
.PRECIOUS	:	%.t3x %.shbin
#---------------------------------------------------------------------------------
%.t3x.o	%_t3x.h :	%.t3x
#---------------------------------------------------------------------------------
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

#---------------------------------------------------------------------------------
%.shbin.o %_shbin.h : %.shbin
#---------------------------------------------------------------------------------
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
