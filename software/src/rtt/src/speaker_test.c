#include "drv_audio.h"
#include "drv_74hc595.h"
#include <string.h>

#define TONE_HZ          1000U
#define TONE_BLOCKS      (AUDIO_SAMPLE_RATE_HZ / AUDIO_BLOCK_SAMPLES)
#define FADE_SAMPLES     (AUDIO_SAMPLE_RATE_HZ / 10U) /* 100 ms */
#define DRAIN_BLOCKS     3U /* both DMA halves plus one block for the DAC path */

/* One period at 16 kHz, peak 1024 (about -30 dBFS before codec attenuation). */
static const int16_t sine[] = {
    0, 392, 724, 946, 1024, 946, 724, 392,
    0, -392, -724, -946, -1024, -946, -724, -392
};
#define PERIOD (sizeof(sine) / sizeof(sine[0]))
_Static_assert(PERIOD * TONE_HZ == AUDIO_SAMPLE_RATE_HZ && AUDIO_BLOCK_SAMPLES % PERIOD == 0,
               "Use whole periods at the configured sample rate");

static int play_tone(rt_bool_t enable_amp, rt_tick_t *ended)
{
    int16_t pcm[AUDIO_BLOCK_SAMPLES];
    rt_err_t err = enable_amp ? drv_audio_speaker_enable() : drv_audio_dac_only_enable();
    if (err != RT_EOK)
    {
        rt_kprintf("SPEAKER ERROR start=%d\n", (int)err);
        return -1;
    }

    unsigned block;
    for (block = 0; block < TONE_BLOCKS + DRAIN_BLOCKS; ++block)
    {
        for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; ++i)
        {
            unsigned pos = block * AUDIO_BLOCK_SAMPLES + i;
            unsigned gain = FADE_SAMPLES;
            if (pos >= AUDIO_SAMPLE_RATE_HZ)
                gain = 0;
            else if (pos < FADE_SAMPLES)
                gain = pos;
            else if (pos >= AUDIO_SAMPLE_RATE_HZ - FADE_SAMPLES)
                gain = AUDIO_SAMPLE_RATE_HZ - 1 - pos;
            pcm[i] = (int16_t)(sine[i % PERIOD] * (int32_t)gain / (int32_t)FADE_SAMPLES);
        }
        if (drv_audio_spk_write_s16(pcm, AUDIO_BLOCK_SAMPLES) != AUDIO_BLOCK_SAMPLES)
            break;
        /* The last tone half has left DMA two completions after submission. */
        if (ended && block == TONE_BLOCKS + 1)
            *ended = rt_tick_get();
    }

    err = drv_audio_speaker_disable();
    if (err != RT_EOK || block != TONE_BLOCKS + DRAIN_BLOCKS)
    {
        rt_kprintf("SPEAKER ERROR blocks=%u stop=%d\n", block, (int)err);
        return -1;
    }
    rt_kprintf("SPEAKER OK %s=%uHz samples=%u hpf=%uHz amp=off\n",
               enable_amp ? "tone" : "dac", TONE_HZ, TONE_BLOCKS * AUDIO_BLOCK_SAMPLES,
               AUDIO_HPF_CUTOFF_HZ);
    return 0;
}

static int cmd_speaker(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "status"))
    {
        uint8_t mask = drv_74hc595_get_shadow();
        if ((mask & (SR_BIT_Q2_SD_SPEAKER | SR_BIT_Q3_DBG_RST_N)) != SR_BIT_Q3_DBG_RST_N ||
            drv_audio_init() != RT_EOK)
        {
            rt_kprintf("SPEAKER ERROR unavailable sr=0x%02x\n", (unsigned)mask);
            return -1;
        }
        rt_kprintf("SPEAKER READY rate=%u hpf=%uHz sr=0x%02x\n",
                   AUDIO_SAMPLE_RATE_HZ, AUDIO_HPF_CUTOFF_HZ, (unsigned)mask);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "dac"))
        return play_tone(RT_FALSE, RT_NULL);
    if (argc == 2 && !strcmp(argv[1], "tone"))
        return play_tone(RT_TRUE, RT_NULL);

    rt_kprintf("Usage: speaker status | speaker dac | speaker tone\n");
    return -1;
}
MSH_CMD_EXPORT_ALIAS(cmd_speaker, speaker, Check output or play a one second sine tone);

#ifndef APP_SPEAKER_TEST
int speaker_cue(rt_tick_t *ended)
{
    return play_tone(RT_TRUE, ended);
}

/* Preserve the original full-application smoke command. */
static int cmd_audio_test(int argc, char **argv)
{
    (void)argv;
    return argc == 1 ? play_tone(RT_TRUE, RT_NULL) : -1;
}
MSH_CMD_EXPORT_ALIAS(cmd_audio_test, audio_test, Play a filtered speaker test tone);
#endif
