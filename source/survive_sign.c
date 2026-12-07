#include <3ds.h>

#include "deco.h"
#include "game_net.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "lidsave.h"
#include "sign_mesh.h"
#include "survive_sign.h"

/* Signs in the game (row 7-10, survive_sign.h). */

static MeshVertex *s_verts; /* SIGN_MESH_VERTS + DECO_MESH_VERTS, linear memory, made on first use */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */

void survive_sign_edit(const SurviveParts *sp, int x, int y, int z)
{
    SwkbdState kb;
    char now[SIGN_TEXT_SIZE];
    char text[SIGN_TEXT_SIZE * 4]; /* UTF-8: up to 4 bytes a character */
    const Sign *s = sign_at(&sp->world->signs, x, y, z);

    if (s != NULL)
        sign_text(s, now);
    else
        now[0] = '\0';
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, SIGN_TEXT_SIZE - 1);
    swkbdSetFeatures(&kb, SWKBD_MULTILINE);
    swkbdSetHintText(&kb, "The sign's words (4 lines)");
    swkbdSetInitialText(&kb, now);
    swkbdSetValidation(&kb, SWKBD_ANYTHING, 0, 0); /* blank is fine: a blank sign */
    text[0] = '\0';
    lidsave_hook_pause(true); /* the keyboard is no trip to the HOME Menu: no save */
    if (swkbdInputText(&kb, text, sizeof text) == SWKBD_BUTTON_CONFIRM &&
        sign_write(&sp->world->signs, x, y, z, text)) { /* false: SIGN_MAX full, it stays blank */
        s = sign_at(&sp->world->signs, x, y, z);
        if (s != NULL) /* mp-: the words as written (capitals, the font's letters) to a server */
            sign_text(s, now);
        else
            now[0] = 0;
        if (game_net_on())
            game_net_sign(x, y, z, now);
    }
    lidsave_hook_pause(false);
    hidScanInput(); /* the keys that shut the keyboard press nothing here (start.c) */
}

void survive_sign_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    int n;

    s_verts = gpu_frame_mem(&s_verts_mem, (SIGN_MESH_VERTS + DECO_MESH_VERTS) * sizeof *s_verts);
    if (!s_verts)
        return; /* no memory: the signs stand, their words are not drawn */
    n = sign_mesh_build(&sp->world->signs, sp->world, sp->cam->x, sp->cam->y, sp->cam->z, s_verts);
    n += deco_mesh_build(sp->world, sp->cam->x, sp->cam->y, sp->cam->z, s_verts + n); /* BUILD-4: the frames' things */
    if (n > 0) {
        GSPGPU_FlushDataCache(s_verts, n * sizeof *s_verts);
        gpu_draw(s_verts, n, mvp);
    }
}

void survive_sign_exit(void)
{
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
}
