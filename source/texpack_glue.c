#include "texpack_glue.h"

#include "gpu.h"
#include "save.h"

/* Row 7-12's texture packs on the 3DS (texpack_glue.h). */

static uint32_t *s_atlas; /* main.c's, which the hotbar draws from too */

bool texpack_glue_start(uint32_t *atlas, Settings *s)
{
    s_atlas = atlas;
    settings_pack_scan(s, SAVE_ROOT);
    s->pack_status = texpack_build(SAVE_ROOT, s->pack, atlas);
    gpu_upload_atlas(atlas);
    return true;
}

void texpack_glue_poll(Settings *s)
{
    /* read_settings() runs between frames, so the GPU is idle. */
    if (s_atlas != NULL && settings_pack_apply(s, SAVE_ROOT, s_atlas))
        gpu_upload_atlas(s_atlas);
}
