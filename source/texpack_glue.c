#include "texpack_glue.h"

#include "gpu.h"
#include "itemmodel.h"
#include "save.h"

/* Row 7-12's texture packs on the 3DS (texpack_glue.h). */

static uint32_t *s_atlas; /* main.c's, which the hotbar draws from too */

bool texpack_glue_start(uint32_t *atlas, Settings *s)
{
    itemmodel_use_atlas(atlas); /* row 9-05: held items are built from it */
    s_atlas = atlas;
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
        gpu_upload_atlas(s_atlas);
    }
}
