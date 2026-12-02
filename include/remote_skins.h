#ifndef REMOTE_SKINS_H
#define REMOTE_SKINS_H

#include <stdbool.h>
#include <stdint.h>

#include "remoteplayer.h"

/* Each other player is drawn in their own look (RemotePlayer.outfit), not
 * the local player's: player k of the table (remote_players()) has the
 * skin tiles of skin k + 1 (skin.h, FigurePose.skin). This keeps the
 * atlas's tiles for those skins painted: when a player comes or changes
 * their look, theirs are painted; the local look's tiles are never touched.
 * Pure C, so the PC tests run it; the 3DS sends the atlas to the GPU when
 * it says something was painted (texpack_glue_remotes()). */

typedef struct {
    bool has[REMOTE_MAX];                       /* this player's look is in the atlas.. */
    uint8_t painted[REMOTE_MAX][OUTFIT_PARTS];  /* ..as these numbers */
} RemoteSkins;

/* Nothing is painted (the atlas was drawn again: a texture pack). */
void remote_skins_reset(RemoteSkins *s);

/* Paint into atlas the look of every player in rps that has none there or
 * a different one. True if anything was painted (atlas must go to the GPU
 * again). */
bool remote_skins_sync(RemoteSkins *s, const RemotePlayers *rps, uint32_t *atlas);

#endif
