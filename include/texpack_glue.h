#ifndef TEXPACK_GLUE_H
#define TEXPACK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "remoteplayer.h"
#include "settings.h"

/* Row 7-12: the texture packs (texpack.h) on the 3DS, with the SD card's
 * packs (SAVE_ROOT) and the GPU (gpu_upload_atlas()). 3DS only: the PC
 * tests run what these call (settings_pack_apply(), texpack_build()) on
 * folders of their own. */

/* After gpu_init(): look for packs, build atlas (the game's
 * BLOCKTEX_SIZE-square picture, which the hotbar and the bottom screen draw
 * from too) with the pack the settings name, paint the player's look over
 * it (row 7-09: the look always wins), and send it to the GPU. A
 * pack that cannot be used leaves the game's own, and s->pack_status says
 * why. atlas is kept for texpack_glue_poll(). Always true: a bool so it
 * sits in gpu_init()'s test in main.c. */
bool texpack_glue_start(uint32_t *atlas, Settings *s);

/* Each frame a settings page is up, after its keys and touches: do what
 * the textures page asks for (settings_pack_apply()) and paint a new look
 * (settings_outfit_apply()); either goes to the GPU at once. */
void texpack_glue_poll(Settings *s);

/* Each frame in a server game, after game_net_frame(): paint the look of
 * each other player into the atlas (remote_skins_sync()), and send the atlas
 * to the GPU if one was (a pack or a new look repaints them all). */
void texpack_glue_remotes(const RemotePlayers *rps);

#endif
