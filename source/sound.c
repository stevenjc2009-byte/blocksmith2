#include "sound.h"

#include <3ds.h>
#include <string.h>

#include "sfx.h"

static bool s_on;                          /* the DSP started */
static int16_t *s_pcm;                     /* every clip, end to end, in linear memory */
static int s_at[SFX_COUNT];                /* where each clip starts in s_pcm */
static ndspWaveBuf s_buf[SOUND_CHANNELS];  /* what each channel plays */
static u32 s_started[SOUND_CHANNELS];      /* when, by sound_play() count */
static u32 s_plays;

bool sound_init(void)
{
    int id, total = 0, ch;

    s_on = false;
    if (R_FAILED(ndspInit()))
        return false; /* no DSP firmware: silent */
    for (id = 0; id < SFX_COUNT; id++) {
        s_at[id] = total;
        total += sfx_length(id);
    }
    s_pcm = linearAlloc((size_t)total * sizeof(int16_t));
    if (!s_pcm) {
        ndspExit();
        return false;
    }
    for (id = 0; id < SFX_COUNT; id++)
        sfx_render(id, s_pcm + s_at[id]);
    DSP_FlushDataCache(s_pcm, (u32)total * sizeof(int16_t));
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for (ch = 0; ch < SOUND_CHANNELS; ch++) {
        ndspChnReset(ch);
        ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
        ndspChnSetRate(ch, (float)SFX_RATE);
        ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
        memset(&s_buf[ch], 0, sizeof s_buf[ch]);
        s_buf[ch].status = NDSP_WBUF_DONE;
        s_started[ch] = 0;
    }
    s_plays = 0;
    s_on = true;
    return true;
}

void sound_play(int id, float volume)
{
    float mix[12];
    int ch, pick = -1;

    if (!s_on || id < 0 || id >= SFX_COUNT || volume <= 0.0f)
        return;
    for (ch = 0; ch < SOUND_CHANNELS && pick < 0; ch++) /* a free channel */
        if (s_buf[ch].status == NDSP_WBUF_DONE || s_buf[ch].status == NDSP_WBUF_FREE)
            pick = ch;
    if (pick < 0) /* none: the oldest gives way */
        for (pick = 0, ch = 1; ch < SOUND_CHANNELS; ch++)
            if (s_started[ch] < s_started[pick])
                pick = ch;
    ndspChnWaveBufClear(pick);
    if (volume > 1.0f)
        volume = 1.0f;
    memset(mix, 0, sizeof mix);
    mix[0] = mix[1] = volume; /* front left and right */
    ndspChnSetMix(pick, mix);
    memset(&s_buf[pick], 0, sizeof s_buf[pick]);
    s_buf[pick].data_vaddr = s_pcm + s_at[id];
    s_buf[pick].nsamples = (u32)sfx_length(id);
    s_started[pick] = ++s_plays;
    ndspChnWaveBufAdd(pick, &s_buf[pick]);
}

void sound_exit(void)
{
    int ch;

    if (!s_on)
        return;
    for (ch = 0; ch < SOUND_CHANNELS; ch++)
        ndspChnWaveBufClear(ch);
    ndspExit();
    linearFree(s_pcm);
    s_pcm = NULL;
    s_on = false;
}
