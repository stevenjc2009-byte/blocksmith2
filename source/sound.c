#include "sound.h"

#include <3ds.h>
#include <string.h>

#include "music.h"
#include "sfx.h"

#define MUSIC_CH SOUND_CHANNELS /* the channel after the effects' */

static bool s_on;                          /* the DSP started */
static int16_t *s_pcm;                     /* every clip, end to end, in linear memory */
static int s_at[SFX_COUNT];                /* where each clip starts in s_pcm */
static ndspWaveBuf s_buf[SOUND_CHANNELS];  /* what each channel plays */
static u32 s_started[SOUND_CHANNELS];      /* when, by sound_play() count */
static u32 s_plays;
static Music s_music;                     /* row 6-05 */
static int16_t *s_tune;                    /* SOUND_MUSIC_BUFS pieces, linear memory */
static ndspWaveBuf s_tune_buf[SOUND_MUSIC_BUFS];
static float s_music_gain = 1.0f, s_sfx_gain = 1.0f; /* row 7-02: sound_volume() */
static int s_tune_next;                    /* the next piece to finish */

/* Make piece i of the music and queue it. */
static void tune_queue(int i)
{
    int16_t *p = s_tune + i * SOUND_MUSIC_SAMPLES;

    music_render(&s_music, p, SOUND_MUSIC_SAMPLES);
    DSP_FlushDataCache(p, SOUND_MUSIC_SAMPLES * sizeof(int16_t));
    memset(&s_tune_buf[i], 0, sizeof s_tune_buf[i]);
    s_tune_buf[i].data_vaddr = p;
    s_tune_buf[i].nsamples = SOUND_MUSIC_SAMPLES;
    ndspChnWaveBufAdd(MUSIC_CH, &s_tune_buf[i]);
}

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
    s_tune = linearAlloc(SOUND_MUSIC_BUFS * SOUND_MUSIC_SAMPLES * sizeof(int16_t));
    if (!s_pcm || !s_tune) {
        if (s_pcm)
            linearFree(s_pcm);
        if (s_tune)
            linearFree(s_tune);
        s_pcm = s_tune = NULL;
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
    ndspChnReset(MUSIC_CH); /* row 6-05: the music, queued ahead */
    ndspChnSetInterp(MUSIC_CH, NDSP_INTERP_LINEAR);
    ndspChnSetRate(MUSIC_CH, (float)SFX_RATE);
    ndspChnSetFormat(MUSIC_CH, NDSP_FORMAT_MONO_PCM16);
    {
        float mix[12] = { s_music_gain, s_music_gain }; /* front left and right */

        ndspChnSetMix(MUSIC_CH, mix);
    }
    music_init(&s_music, (uint32_t)osGetTime());
    for (ch = 0; ch < SOUND_MUSIC_BUFS; ch++)
        tune_queue(ch);
    s_tune_next = 0;
    s_on = true;
    return true;
}

void sound_play(int id, float volume)
{
    sound_play_rate(id, volume, 1.0f);
}

void sound_play_rate(int id, float volume, float rate)
{
    float mix[12];
    int ch, pick = -1;

    volume *= s_sfx_gain;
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
    ndspChnSetRate(pick, (float)SFX_RATE * rate); /* BUILD-6: a note's pitch */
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

void sound_volume(float music, float sfx)
{
    s_sfx_gain = sfx;
    if (music == s_music_gain)
        return;
    s_music_gain = music;
    if (s_on) {
        float mix[12] = { music, music }; /* front left and right */

        ndspChnSetMix(MUSIC_CH, mix);
    }
}

void sound_music(void)
{
    if (!s_on)
        return;
    while (s_tune_buf[s_tune_next].status == NDSP_WBUF_DONE) { /* in the order queued */
        tune_queue(s_tune_next);
        s_tune_next = (s_tune_next + 1) % SOUND_MUSIC_BUFS;
    }
}

void sound_exit(void)
{
    int ch;

    if (!s_on)
        return;
    for (ch = 0; ch < SOUND_CHANNELS; ch++)
        ndspChnWaveBufClear(ch);
    ndspChnWaveBufClear(MUSIC_CH);
    ndspExit();
    linearFree(s_pcm);
    linearFree(s_tune);
    s_pcm = s_tune = NULL;
    s_on = false;
}
