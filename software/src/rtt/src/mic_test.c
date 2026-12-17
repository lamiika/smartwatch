#include "mic_capture.h"
#if defined(BSP_USING_BOARD_SF32LB52_CUSTOM)
#include <string.h>

#define WARMUP_MS 30U /* IM68D121J Table 6 p.11, 25 ms max at 800 kHz */
#define HALF_MS (1000U * MIC_HALF_SAMPLES / AUDIO_SAMPLE_RATE_HZ)
#define RECORD_GAP_MS 500U
#define PLAY_GAP_MS 1000U
#define REPLAY_PEAK 2048
_Static_assert(MIC_OSR == 50 && HALF_MS == 5 && AUDIO_SAMPLE_RATE_HZ == 16000,
               "Recheck the PDM clock and decimation gain");

struct cic { uint32_t sum[3], previous[3]; };

/* Third-order CIC. Unsigned arithmetic intentionally wraps at 32 bits.
 * Each comb output spans +/-50^3 for a signed one-bit input. */
static int16_t decode(struct cic *state, const uint32_t *words)
{
    for (unsigned i = 0; i < MIC_OSR; ++i)
    {
        state->sum[0] += (words[i] & MIC_DATA_MASK) ? 1U : UINT32_MAX;
        state->sum[1] += state->sum[0];
        state->sum[2] += state->sum[1];
    }
    uint32_t v = state->sum[2];
    for (unsigned i = 0; i < 3; ++i)
    {
        uint32_t last = state->previous[i];
        state->previous[i] = v;
        v -= last;
    }
    return (int16_t)((int32_t)v / 4);
}

static rt_err_t record(int16_t *pcm, rt_tick_t cue_end)
{
    struct cic state = {0};
    rt_err_t err = mic_start(cue_end + rt_tick_from_millisecond(RECORD_GAP_MS - WARMUP_MS));
    if (err) return err;
    rt_tick_t started = rt_tick_get();
    const unsigned halves = MIC_SAMPLES / MIC_HALF_SAMPLES + WARMUP_MS / HALF_MS;
    for (unsigned block = 0; block < halves; ++block)
    {
        const uint32_t *words;
        err = mic_next(&words);
        if (err) break;
        for (unsigned i = 0; i < MIC_HALF_SAMPLES; ++i)
        {
            int16_t sample = decode(&state, words + i * MIC_OSR);
            if (block >= WARMUP_MS / HALF_MS)
                *pcm++ = sample;
        }
    }
    rt_err_t stop = mic_stop();
    if (err || stop) return err ? err : stop;
    /* Reject a misclocked or stalled stream even if every read completed. */
    rt_tick_t elapsed = rt_tick_get() - started;
    if (elapsed < rt_tick_from_millisecond((halves - 1) * HALF_MS) ||
        elapsed > rt_tick_from_millisecond((halves + 1) * HALF_MS))
    {
        rt_kprintf("MIC capture ticks=%u\n", (unsigned)elapsed);
        return -RT_ETIMEOUT;
    }
    return RT_EOK;
}

static int prepare(int16_t *pcm)
{
    int32_t sum = 0, peak = 0;
    for (unsigned i = 0; i < MIC_SAMPLES; ++i)
        sum += pcm[i];
    int32_t mean = sum / (int32_t)MIC_SAMPLES;
    for (unsigned i = 0; i < MIC_SAMPLES; ++i)
    {
        int32_t x = pcm[i] - mean;
        if (x > peak) peak = x;
        if (-x > peak) peak = -x;
    }
    if (!peak) return 0;
    /* Bound amplification of quiet rooms and soften the two endpoints. */
    int32_t divisor = peak < REPLAY_PEAK / 32 ? REPLAY_PEAK / 32 : peak;
    for (unsigned i = 0; i < MIC_SAMPLES; ++i)
    {
        int32_t x = (pcm[i] - mean) * REPLAY_PEAK / divisor;
        unsigned edge = i < MIC_SAMPLES / 2 ? i : MIC_SAMPLES - 1 - i;
        if (edge < AUDIO_BLOCK_SAMPLES)
            x = x * (int32_t)edge / (int32_t)AUDIO_BLOCK_SAMPLES;
        pcm[i] = (int16_t)x;
    }
    return peak;
}

static rt_err_t replay(int16_t *pcm, rt_tick_t stopped)
{
    /* Bring up the DAC during the gap. A submitted half becomes audible
     * one 10 ms half later, with another half of possible scheduling wait. */
    rt_tick_t target = stopped + rt_tick_from_millisecond(PLAY_GAP_MS);
    rt_int32_t wait = (rt_int32_t)(target - rt_tick_get()) - (rt_int32_t)rt_tick_from_millisecond(300);
    if (wait > 0) rt_thread_delay(wait);
    rt_err_t err = drv_audio_speaker_enable();
    if (err) return err;
    int16_t silence[AUDIO_BLOCK_SAMPLES] = {0};
    while ((rt_int32_t)(target - rt_tick_get()) > (rt_int32_t)rt_tick_from_millisecond(20))
    {
        if (drv_audio_spk_write_s16(silence, AUDIO_BLOCK_SAMPLES) != AUDIO_BLOCK_SAMPLES)
        {
            err = -RT_EIO;
            goto done;
        }
    }
    for (unsigned i = 0; i < MIC_SAMPLES + 3 * AUDIO_BLOCK_SAMPLES; i += AUDIO_BLOCK_SAMPLES)
    {
        int16_t *block = i < MIC_SAMPLES ? pcm + i : silence;
        if (i >= MIC_SAMPLES) memset(silence, 0, sizeof(silence));
        if (drv_audio_spk_write_s16(block, AUDIO_BLOCK_SAMPLES) != AUDIO_BLOCK_SAMPLES)
        {
            err = -RT_EIO;
            break;
        }
    }
done:
    if (drv_audio_speaker_disable() != RT_EOK) err = -RT_EIO;
    return err;
}

static int cmd_mic_test(int argc, char **argv)
{
    (void)argv;
    if (argc != 1)
    {
        rt_kprintf("Usage: mic_test\n");
        return -1;
    }
    int16_t *pcm = rt_malloc(MIC_SAMPLES * sizeof(*pcm));
    if (!pcm)
    {
        rt_kprintf("MIC ERROR memory\n");
        return -1;
    }
    rt_tick_t cue_end = 0;
    const char *stage = "cue";
    rt_kprintf("MIC Speak for 3 seconds starting 0.5 seconds after the beep.\n");
    rt_err_t err = speaker_cue(&cue_end);
    if (err) goto done;
    stage = "capture";
    err = record(pcm, cue_end);
    rt_tick_t stopped = rt_tick_get();
    if (err) goto done;
    int peak = prepare(pcm);
    if (!peak)
    {
        stage = "flat-input";
        err = -RT_EIO;
        goto done;
    }
    rt_kprintf("MIC captured samples=%u peak=%d\n", MIC_SAMPLES, peak);
    stage = "replay";
    err = replay(pcm, stopped);
done:
    rt_free(pcm);
    if (err)
    {
        rt_kprintf("MIC ERROR %s=%d\n", stage, (int)err);
        return -1;
    }
    rt_kprintf("MIC OK samples=%u rate=%u hpf=%uHz amp=off\n",
               MIC_SAMPLES, AUDIO_SAMPLE_RATE_HZ, AUDIO_HPF_CUTOFF_HZ);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_mic_test, mic_test, Play cue then record and replay three seconds);
#endif
