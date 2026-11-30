#include "bottom.h"

#include "deathui.h"
#include "fps.h"
#include "framebuffer.h"
#include "hud.h"

bool bottom_dead(const BottomParts *bp)
{
    return bp->rules->mode == GAMEMODE_SURVIVAL && survival_dead(bp->survival);
}

BottomTap bottom_touch(const BottomParts *bp, int x, int y)
{
    if (bottom_dead(bp))
        return deathui_hit(bp->rules->death, x, y) ? BOTTOM_RESPAWN : BOTTOM_NONE;
    if (saveui_hit(x, y))
        return BOTTOM_SAVE;
    if (bp->rules->mode == GAMEMODE_CREATIVE) {
        if (!picker_touch(bp->picker, bp->hotbar, x, y))
            hotbar_tap(bp->hotbar, x, y);
        return BOTTOM_NONE;
    }
    if (bp->chest != NULL && bp->chest->open) { /* row 5-09 */
        if (!craft_tab_hit(x, y) && chest_touch(bp->chest, bp->boxes, bp->bag, bp->hotbar, x, y))
            return BOTTOM_NONE;
        chest_close(bp->chest, bp->boxes); /* CRAFT, or its chest gone */
    }
    if (bag_tab_hit(x, y) && bp->craft->open) /* only one open at a time */
        craft_close(bp->craft, bp->hotbar, bp->bag);
    if (craft_tab_hit(x, y)) {
        bp->bag->open = false;
        bp->bag->held = BAG_NONE;
    }
    if (!craft_press(bp->craft, bp->hotbar, bp->bag, x, y) &&
        !bag_touch(bp->bag, bp->hotbar, x, y))
        hotbar_tap(bp->hotbar, x, y);
    return BOTTOM_NONE;
}

BottomTap bottom_input(const BottomParts *bp, bool down, bool held, int x, int y)
{
    if (bottom_dead(bp))
        bp->craft->drag = CRAFT_NONE;
    if (down)
        return bottom_touch(bp, x, y);
    if (held)
        craft_move(bp->craft, x, y);
    else
        craft_release(bp->craft, bp->hotbar);
    return BOTTOM_NONE;
}

void bottom_draw_bgr8(unsigned char *buf, int w, int h, const BottomParts *bp, SaveUiMessage msg,
                      int fps_shown)
{
    if (bp->settings->open) {
        settings_draw_bgr8(buf, w, h, bp->settings);
    } else if (bottom_dead(bp)) {
        deathui_draw_bgr8(buf, w, h, bp->rules->death);
    } else {
        fb_fill_bgr8(buf, w * h, 80, 150, 60);
        hotbar_draw_bgr8(buf, w, h, bp->hotbar, bp->atlas);
        if (bp->rules->mode == GAMEMODE_CREATIVE) {
            picker_draw_bgr8(buf, w, h, bp->picker, bp->hotbar, bp->atlas);
        } else {
            hud_draw_bgr8(buf, w, h, bp->survival);
            bag_draw_bgr8(buf, w, h, bp->bag, bp->atlas);
            craft_draw_bgr8(buf, w, h, bp->craft, bp->hotbar, bp->bag, bp->atlas);
            if (bp->chest != NULL)
                chest_draw_bgr8(buf, w, h, bp->chest, bp->boxes, bp->bag, bp->atlas);
        }
        saveui_draw_bgr8(buf, w, h, msg);
    }
    if (bp->settings->fps) /* row 7-02: SHOW FPS */
        fps_draw_bgr8(buf, w, h, fps_shown);
}
