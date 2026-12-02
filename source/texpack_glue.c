#include "texpack_glue.h"

#include "gpu.h"
#include "remote_skins.h"
#include "itemmodel.h"
#include "save.h"

/* Row 7-12's texture packs on the 3DS (texpack_glue.h). */

static uint32_t *s_atlas; /* main.c's, which the hotbar draws from too */
static RemoteSkins s_skins; /* the other players' looks painted in it */

bool texpack_glue_start(uint32_t *atlas, Settings *s)
{
    itemmodel_use_atlas(atlas); /* row 9-05: held items are built from it */
    s_atlas = atlas;
    remote_skins_reset(&s_skins);
    settings_pack_scan(s, SAVE_ROOT);
    s->pack_status = texpack_build(SAVE_ROOT, s->pack, atlas);
    settings_outfit_paint(s, atlas); /* row 7-09: the look wins over a pack's skin */
    s->outfit_changed = false;
    gpu_upload_atlas(atlas);
    return true;
}

void texpack_glue_poll(Settings *s)
{
    /* read_settings() runs between frames, so the GPU is idle. */
    bool up;

    if (s_atlas == NULL)
        return;
    up = settings_pack_apply(s, SAVE_ROOT, s_atlas);
    up |= settings_outfit_apply(s, s_atlas); /* row 7-09: a new look */
    if (up) {
        itemmodel_flush(); /* the pictures changed: build the models again */
        remote_skins_reset(&s_skins); /* a pack drew the whole picture again */
        gpu_upload_atlas(s_atlas);
    }
}

void texpack_glue_remotes(const RemotePlayers *rps)
{
    if (s_atlas != NULL && remote_skins_sync(&s_skins, rps, s_atlas))
        gpu_upload_atlas(s_atlas);
}
