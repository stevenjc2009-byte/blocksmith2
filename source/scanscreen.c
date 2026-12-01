#include <3ds.h>
#include <stdlib.h>

#include "camscan.h"
#include "font.h"
#include "frame.h"
#include "framebuffer.h"
#include "newworld.h"
#include "scanscreen.h"
#include "seedqr.h"
#include "settings.h"
#include "title.h"

/* The scan screen's loop (scanscreen.h). */

#define READ_EVERY 2    /* pictures: one in this many goes to the reader */
#define NOTE_FRAMES 90  /* "NO CAMERA" stays this many frames (3 seconds) */
#define BAR_H 18        /* the words' strip at the foot */
#define FOREIGN_FRAMES 60 /* "NOT A SEED CODE" stays this long after a foreign code */

/* The camera's picture on the bottom screen, which is stood on its side
 * (fb_put_bgr8()): the pixel seen at (x, y) is at (x * h + h - 1 - y) * 3. */
static void show_picture(u8 *fb, const uint16_t *rgb, int w, int h)
{
    int x, y;

    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            unsigned p = rgb[y * w + x];
            u8 *d = &fb[(x * h + (h - 1 - y)) * 3];

            d[0] = (u8)((p & 31u) << 3);
            d[1] = (u8)(((p >> 5) & 63u) << 2);
            d[2] = (u8)((p >> 11) << 3);
        }
}

/* A dark strip at the foot with the words centred in it. */
static void strip(u8 *fb, int w, int h, const char *text)
{
    int x, y;

    for (y = h - BAR_H; y < h; y++)
        for (x = 0; x < w; x++)
            fb_put_bgr8(fb, w, h, x, y, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(fb, w, h, (w - font_text_width(text, 1)) / 2, h - BAR_H + (BAR_H - FONT_H) / 2,
                   text, 1, 255, 255, 255);
}

static void plain(u8 *fb, int w, int h, const char *text)
{
    fb_fill_bgr8(fb, w * h, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(fb, w, h, (w - font_text_width(text, 2)) / 2, h / 2 - FONT_H, text, 2,
                   NEWWORLD_GREY, NEWWORLD_GREY, NEWWORLD_GREY);
}

/* No camera: the words for a moment (B or a tap ends it sooner). */
static ScanResult no_camera(FpsCounter *fps, u64 *paced, bool show_fps)
{
    int frames;

    for (frames = 0; frames < NOTE_FRAMES && aptMainLoop(); frames++) {
        u16 fw = 0, fh = 0;
        u8 *fb;

        hidScanInput();
        if (hidKeysDown() & (KEY_B | KEY_TOUCH))
            return SCAN_BACK;
        fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);
        plain(fb, fh, fw, "NO CAMERA");
        if (show_fps)
            fps_draw_bgr8(fb, fh, fw, fps->shown);
        gfxFlushBuffers();
        title_top();
        frame_end(fps, paced);
    }
    return aptMainLoop() ? SCAN_BACK : SCAN_QUIT;
}

ScanResult scanscreen_run(FpsCounter *fps, u64 *paced, bool show_fps, uint32_t *seed)
{
    static uint8_t grey[CAMSCAN_PIC_W * CAMSCAN_PIC_H];
    ScanResult result = SCAN_BACK;
    int pictures = 0, foreign = 0;

    if (!camscan_open())
        return no_camera(fps, paced, show_fps);
    while (aptMainLoop()) {
        const uint16_t *rgb;
        u16 fw = 0, fh = 0;
        u8 *fb;

        hidScanInput();
        if (hidKeysDown() & (KEY_B | KEY_TOUCH))
            break;
        rgb = camscan_frame();
        fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &fw, &fh);
        if (rgb != NULL) {
            show_picture(fb, rgb, fh, fw);
            if (pictures++ % READ_EVERY == 0) {
                camscan_grey(rgb, grey, CAMSCAN_PIC_W * CAMSCAN_PIC_H);
                SeedQrRead r = seedqr_read_gray(grey, CAMSCAN_PIC_W, CAMSCAN_PIC_H, seed);

                if (r == SEEDQR_SEED) {
                    result = SCAN_FOUND;
                    break;
                }
                if (r == SEEDQR_FOREIGN)
                    foreign = FOREIGN_FRAMES;
            }
        }
        if (foreign > 0) {
            strip(fb, fh, fw, "NOT A SEED CODE");
            foreign--;
        } else {
            strip(fb, fh, fw, "POINT AT A SEED CODE   B  CANCEL");
        }
        if (show_fps)
            fps_draw_bgr8(fb, fh, fw, fps->shown);
        gfxFlushBuffers();
        title_top();
        frame_end(fps, paced);
    }
    if (result != SCAN_FOUND && !aptMainLoop())
        result = SCAN_QUIT;
    camscan_close();
    seedqr_read_end();
    return result;
}
