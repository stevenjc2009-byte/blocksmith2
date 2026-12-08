#include "bottom.h"
#include "netchat.h"

#include "anvil_ui.h"
#include "brew_ui.h"
#include "armor.h"
#include "buildui.h"

#include "compass.h"
#include "deathui.h"
#include "enchant_ui.h"
#include "fps.h"
#include "framebuffer.h"
#include "hud.h"
#include "infopanel.h"
#include "item_clock.h"
#include "maptouch.h"
#include "mech.h"
#include "trade_ui.h"

/* What is drawn in the row over the hearts and food, which the FPS counter's
 * stats line shares. */
static bool armor_row(const BottomParts *bp)
{
    return bp->rules->mode == GAMEMODE_SURVIVAL && armor_total(armor_live()) > 0;
}

static bool bubble_row(const BottomParts *bp)
{
    return bp->rules->mode == GAMEMODE_SURVIVAL && bp->survival->air < SURVIVAL_AIR_S;
}

bool bottom_dead(const BottomParts *bp)
{
    return bp->rules->mode == GAMEMODE_SURVIVAL && survival_dead(bp->survival);
}

/* Row 7-04: the map and the bag, the crafting grid, the creative picker and
 * a chest's screen never show together. Shut all but the map. */
static void shut_for_map(const BottomParts *bp)
{
    if (bp->craft->open)
        craft_close(bp->craft, bp->hotbar, bp->bag);
    bp->bag->open = false;
    bp->bag->held = BAG_NONE;
    bp->picker->open = false;
    build_get()->open = false; /* row 9-12 */
    if (bp->chest != NULL && bp->chest->open)
        chest_close(bp->chest, bp->boxes);
    trade_ui_close(trade_ui_get()); /* vil- */
}

/* Is anything open that the map must not show with? */
static bool others_open(const BottomParts *bp)
{
    return bp->bag->open || bp->craft->open || bp->picker->open || build_get()->open ||
           (bp->chest != NULL && bp->chest->open) || trade_ui_get()->open;
}

/* A tap on the MAP tab opens or shuts the map (opening shuts the rest); a
 * tap on a tab that opens one of the rest shuts the map. True if it was
 * the MAP tab's. */
static bool map_tap(const BottomParts *bp, int x, int y)
{
    if (bp->map == NULL)
        return false;
    if (maptab_hit(x, y)) {
        bp->map->open = !bp->map->open;
        if (bp->map->open)
            shut_for_map(bp);
        return true;
    }
    if (bag_tab_hit(x, y) || (bp->rules->mode == GAMEMODE_SURVIVAL && craft_tab_hit(x, y)) ||
        (buildui_tab_hit(x, y) && bp->rules->mode == GAMEMODE_CREATIVE && !bp->picker->open))
        bp->map->open = false;
    return false;
}

BottomTap bottom_touch(const BottomParts *bp, int x, int y)
{
    if (bottom_dead(bp))
        return deathui_hit(bp->rules->death, x, y) ? BOTTOM_RESPAWN : BOTTOM_NONE;
    if (saveui_hit(x, y)) /* row 9-15: a server game saves nothing; its button is CHAT (mp-) */
        return bp->online ? BOTTOM_CHAT : BOTTOM_SAVE;
    if (map_tap(bp, x, y))
        return BOTTOM_NONE;
    if (trade_ui_get()->open) { /* vil-: a trade, a hotbar slot, else shut it */
        if (trade_ui_touch(trade_ui_get(), bp->hotbar, bp->bag, bp->rules->mode == GAMEMODE_CREATIVE, x, y) ||
            hotbar_tap(bp->hotbar, x, y))
            return BOTTOM_NONE;
        trade_ui_close(trade_ui_get());
    }
    if (bp->rules->mode == GAMEMODE_CREATIVE) {
        if (buildui_touch(build_get(), bp->rules->mode, bp->picker->open, x, y)) { /* row 9-12 */
            bp->picker->open = false; /* TOOLS and BLOCKS never show together */
            return BOTTOM_NONE;
        }
        if (bag_tab_hit(x, y))
            build_get()->open = false;
        if (!picker_touch(bp->picker, bp->hotbar, x, y))
            hotbar_tap(bp->hotbar, x, y);
        return BOTTOM_NONE;
    }
    if (bp->chest != NULL && bp->chest->open) { /* row 5-09 */
        if (enchant_ui_touch(bp->chest, bp->boxes, bp->survival, x, y) || /* sto- */
            anvil_ui_touch(bp->chest, bp->boxes, bp->survival, x, y) ||   /* PLAY-9 */
            brew_ui_touch(bp->chest, bp->boxes, x, y))                    /* PLAY-8 */
            return BOTTOM_NONE;
        if (!craft_tab_hit(x, y) && bp->box_wait && bp->box_wait(bp->chest)) { /* mp-: its slots not come */
            if (chest_close_hit(x, y))
                chest_close(bp->chest, bp->boxes);
            return BOTTOM_NONE;
        }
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

static bool s_slide; /* FEAT-4: the finger went down on the hotbar, nothing open */

BottomTap bottom_input(const BottomParts *bp, bool down, bool held, int x, int y)
{
    if (bottom_dead(bp))
        bp->craft->drag = CRAFT_NONE;
    if (trade_ui_get()->open) { /* vil-: opened from the world, it shows alone */
        bp->picker->open = false;
        build_get()->open = false;
    }
    if (bp->map != NULL && bp->map->open && others_open(bp))
        bp->map->open = false; /* a chest or table opened from the world shuts the map */
    if (bp->map != NULL) { /* row 9-11: touch the map to build */
        if (!bp->map->open)
            maptouch_shut(bp->map);
        bp->map->reach = maptouch_reach(bp->rules);
        if (!bottom_dead(bp) && maptouch_input(bp->map, down, held, x, y))
            return BOTTOM_NONE;
    }
    if (down) {
        s_slide = !bottom_dead(bp) && !others_open(bp) && hotbar_slot_at(x, y) >= 0; /* FEAT-4 */
        return bottom_touch(bp, x, y);
    }
    if (held) {
        craft_move(bp->craft, x, y);
        if (s_slide && !others_open(bp))
            hotbar_slide(bp->hotbar, x, y);
    } else {
        craft_release(bp->craft, bp->hotbar);
        s_slide = false;
    }
    return BOTTOM_NONE;
}

void bottom_draw_bgr8(unsigned char *buf, int w, int h, const BottomParts *bp, SaveUiMessage msg,
                      int fps_shown)
{
    if (bp->settings->open) {
        settings_draw_bgr8(buf, w, h, bp->settings);
    } else if (bottom_dead(bp)) {
        deathui_draw_bgr8(buf, w, h, bp->rules->death);
        if (mech_live()->has_death) /* MECH-10 */
            deathui_coords_bgr8(buf, w, h, mech_live()->death_x, mech_live()->death_y, mech_live()->death_z);
    } else if (bp->settings->photo.on) { /* row 7-11: its how-to and boxes */
        photo_draw_bgr8(buf, w, h, &bp->settings->photo, &bp->settings->keys);
    } else {
        fb_fill_bgr8(buf, w * h, 80, 150, 60);
        hotbar_draw_bgr8(buf, w, h, bp->hotbar, bp->atlas);
        if (bp->rules->mode == GAMEMODE_CREATIVE) {
            picker_draw_bgr8(buf, w, h, bp->picker, bp->hotbar, bp->atlas);
            buildui_draw_bgr8(buf, w, h, build_get(), bp->rules->mode, bp->picker->open);
        } else {
            hud_draw_bgr8(buf, w, h, bp->survival);
            hud_armor_draw_bgr8(buf, w, h, armor_total(armor_live())); /* PLAY-1 */
            if ((bp->chest == NULL || !bp->chest->open) && (bp->map == NULL || !bp->map->open))
                hud_xp_draw_bgr8(buf, w, h, bp->survival); /* sto- */
            bag_draw_bgr8(buf, w, h, bp->bag, bp->atlas);
            craft_draw_bgr8(buf, w, h, bp->craft, bp->hotbar, bp->bag, bp->atlas);
            if (bp->chest != NULL) {
                chest_draw_bgr8(buf, w, h, bp->chest, bp->boxes, bp->bag, bp->atlas);
                enchant_ui_draw_bgr8(buf, w, h, bp->chest, bp->boxes, bp->survival, bp->atlas);
                anvil_ui_draw_bgr8(buf, w, h, bp->chest, bp->boxes, bp->survival, bp->atlas); /* PLAY-9 */
                brew_ui_draw_bgr8(buf, w, h, bp->chest, bp->boxes, bp->atlas); /* PLAY-8 */
            }
        }
        trade_ui_draw_bgr8(buf, w, h, trade_ui_get(), bp->hotbar, bp->bag, bp->rules->mode == GAMEMODE_CREATIVE,
                           bp->atlas); /* vil- */
        if (bp->map != NULL && !bp->map->open && !others_open(bp)) { /* row 7-05: nothing open */
            compass_draw_bgr8(buf, w, h, bp->map);
            if (bp->daytime != NULL) /* FEAT-5: the part of the day and the moon */
                infopanel_draw_bgr8(buf, w, h, *bp->daytime);
        }
        if (bp->daytime != NULL && clock_held(bp->hotbar) && (bp->map == NULL || !bp->map->open) && !others_open(bp))
            clock_draw_bgr8(buf, w, h, *bp->daytime); /* ITM-3: a held clock tells the time */
        if (bp->map != NULL)
            maptab_draw_bgr8(buf, w, h, bp->map);
        if (bp->chat != NULL && (bp->map == NULL || !bp->map->open) && !others_open(bp))
            netchat_draw_bgr8(bp->chat, buf, w, h); /* mp- */
        if (!bp->online)
            saveui_draw_bgr8(buf, w, h, msg);
        else
            saveui_draw_chat_bgr8(buf, w, h); /* mp-: the SAVE spot is CHAT */
    }
    if (bp->settings->fps) { /* row 7-02: SHOW FPS */
        fps_draw_bgr8(buf, w, h, fps_shown);
        if (bp->fps_stats != NULL && !bp->settings->open && !bp->settings->photo.on && !bottom_dead(bp))
            fps_stats_draw_bgr8(buf, w, h, bp->fps_stats, armor_row(bp), bubble_row(bp));
    }
}
