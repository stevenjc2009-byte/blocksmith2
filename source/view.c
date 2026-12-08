#include <3ds.h>
#include <math.h>
#include <string.h>

#include "camview.h"
#include "controls.h"
#include "dim_banner.h"
#include "dim_story.h"
#include "figure.h"
#include "frame.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "gpu_shade.h"
#include "hand.h"
#include "heldpose.h"
#include "held.h"
#include "hurtflash.h"
#include "item_zoom.h"
#include "blob_shadow_draw.h"
#include "meshes.h"
#include "photo_play.h"
#include "remoteplayer_draw.h"
#include "skydraw.h"
#include "survive_ride.h"
#include "view.h"

/* The top screen's picture (view.h), row 7-08. */

/* The figure's vertices and the block in its hand, in linear memory for
 * the GPU: made on first use, written each frame before the draw (OPT-3:
 * into the set no frame the GPU may draw reads, gpu_pipe.h). With no memory
 * for them the figure is not drawn and the game goes on. */
static FrameMem s_fig_mem;
static MeshVertex *s_fig;
static MeshVertex s_block[HELD_VERTS_MAX]; /* the held block before it goes in the hand */
static FigureWalk s_walk;
static float s_was[2];  /* where the feet were last frame */
static bool s_have_was; /* s_was set */
static HurtFlash s_hurt; /* LIGHT-19: the red flash when hurt */

void view_switch(Settings *s)
{
    if (keys_down() & KEY_DUP) /* the camera view's button, as remapped */
        s->camera = camview_next(s->camera);
}

/* The figure at the player, posed for this frame. */
static void draw_figure(const SurviveParts *sp, const Mat4 *mvp, bool sneak)
{
    FigurePose pose;
    bool riding = survive_riding();
    int n, m, held;

    s_fig = gpu_frame_mem(&s_fig_mem, (FIGURE_VERTS + HELD_VERTS_MAX) * sizeof *s_fig);
    if (!s_fig)
        return;
    pose.x = sp->player->x;
    pose.y = sp->player->y;
    pose.z = sp->player->z;
    pose.yaw = sp->cam->yaw;
    pose.pitch = sp->cam->pitch;
    pose.head = 0.0f; /* row 9-16: the head turns with the body */
    pose.swing = figure_swing(&s_walk);
    pose.hit = hand_swing();
    pose.lean = sneak && !riding;
    pose.sit = riding;
    pose.t = hand_light(sp->world, sp->cam);
    n = figure_build(s_fig, &pose);
    held = hotbar_block(sp->hotbar);
    m = held_build(held, pose.t, s_block);
    n += heldpose_on_figure(s_fig + n, s_block, m, held, &pose); /* row 9-05, hold-: by kind */
    GSPGPU_FlushDataCache(s_fig, n * sizeof *s_fig);
    gpu_draw(s_fig, n, mvp);
}

void view_draw(const SurviveParts *sp, const Mat4 *proj, float daytime, const Weather *weather,
               Settings *s, int view_ring, bool sneak, float dt)
{
    Camera at;
    SurviveParts seen = *sp; /* the same, but culled from where the camera is */
    Mat4 view, mvp;
    float dist = camview_place(sp->world, sp->cam, s->camera, &at);
    bool photo = s->photo.on; /* row 7-11: its camera, nothing over the picture */
    Mat4 zoomed;
    /* ITM-14: the world through the zoom lens when it is held (not in a photo); the hand keeps proj */
    const Mat4 *wp = photo ? proj : zoom_proj(&zoomed, proj, hotbar_block(sp->hotbar));

    if (photo) {
        at = s->photo.cam;
        dist = hypotf(hypotf(at.x - sp->cam->x, at.y - sp->cam->y), at.z - sp->cam->z);
    }

    figure_walk(&s_walk, s_have_was ? hypotf(sp->player->x - s_was[0], sp->player->z - s_was[1]) : 0.0f,
                dt, survive_riding());
    hand_bob(s_walk.phase, s_walk.amp);
    s_was[0] = sp->player->x;
    s_was[1] = sp->player->z;
    s_have_was = true;
    hurtflash_step(&s_hurt, sp->survival ? sp->survival->health : 0, dt);
    seen.cam = &at;
    camera_view(&view, &at);
    mat4_mul(&mvp, wp, &view);
    gpu_frame_begin();
    skydraw(daytime, weather, sp->world, &at, wp, &mvp, view_ring);
    /* LIGHT-10: a torch in the hand lights round the player (not the sky) */
    gpu_set_held(shade_held_glow(hotbar_block(sp->hotbar)), sp->cam->x, sp->cam->y, sp->cam->z);
    meshes_draw(&mvp, at.x, at.z); /* OPT-20: nearest first */
    hand_draw_bits(&at, &mvp);
    survive_draw(&seen, &mvp);
    if (photo ? dist >= CAMVIEW_HIDE : camview_figure(s->camera, dist)) {
        draw_figure(sp, &mvp, sneak);
        blob_shadow_player_draw(sp->world, sp->player, &mvp); /* LIGHT-12: only where the figure shows */
    }
    remote_draw(sp, &mvp, dt); /* row 9-16: other players */
    meshes_draw_water(&mvp, at.x, at.z); /* see-through: after all it may show; far first from the camera */
    if (photo || camview_third(s->camera))
        gpu_set_fog(0.0f, 0.0f, 0.0f, 0.0f); /* left off, as the held block's draw leaves it */
    else {
        gpu_set_held(0.0f, 0.0f, 0.0f, 0.0f); /* LIGHT-10: the hand has its own light (hand_light()) */
        hand_draw_held(sp->world, sp->cam, proj, hotbar_block(sp->hotbar));
    }
    gpu_set_held(0.0f, 0.0f, 0.0f, 0.0f); /* the name tags and crosshair: as before */
    remote_draw_tags(&at, &mvp); /* row 9-16: over everything */
    if (!photo && camview_crosshair(s->camera))
        frame_crosshair(); /* OPT-6: by the GPU, over everything, the frame's last */
    if (photo)
        gpu_frame_end_now(); /* OPT-3: photo_capture() reads the picture now */
    else
        gpu_frame_end();
    if (photo)
        photo_capture(&s->photo);
    else {
        frame_hurt(hurtflash_level(&s_hurt)); /* LIGHT-19: 0.3 s after a hit, and steady at 2 hearts or less */
        if (dim_banner_see(dim_banner_live(), sp->world->dim)) { /* DIM-18: a new dimension's name */
            bool reached[DIM_COUNT];

            dim_story_reached(reached);
            dim_story_arrive(dim_banner_live(), sp->world->dim, reached); /* DIM-12: then what to look for */
        }
        if (camview_crosshair(s->camera))
            frame_banner(); /* only while an achievement's or a dimension's banner shows */
        dim_banner_tick(dim_banner_live());
    }
}

void view_exit(void)
{
    skydraw_exit();
    blob_shadow_draw_exit();
    memset(&s_hurt, 0, sizeof s_hurt);
    remote_draw_exit();
    frame_exit(); /* OPT-6: the crosshair's memory */
    dim_banner_init(dim_banner_live()); /* DIM-18: the next world opens at home */
    gpu_frame_mem_free(&s_fig_mem);
    s_fig = NULL;
}
