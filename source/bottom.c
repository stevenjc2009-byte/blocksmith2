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
    if (bp->rules->mode == GAMEMODE_CREATIVE ? !picker_touch(bp->picker, bp->hotbar, x, y)
                                             : !bag_touch(bp->bag, bp->hotbar, x, y))
        hotbar_tap(bp->hotbar, x, y);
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
        }
        saveui_draw_bgr8(buf, w, h, msg);
    }
    fps_draw_bgr8(buf, w, h, fps_shown);
}
