#include "drv_audio.h"
#include "drv_74hc595.h"
#include <rtdevice.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
static rt_device_t mic_dev = RT_NULL;
static rt_device_t spk_dev = RT_NULL;
#endif

static rt_bool_t audio_initialized = RT_FALSE;
static rt_bool_t speaker_enabled   = RT_FALSE;
static int32_t hpf_prev_x = 0;
static int32_t hpf_prev_y = 0;

/*
 * 1st-order IIR High-Pass Filter at fc ~= 310 Hz (fs = 16000 Hz):
 *   y[n] = alpha * (y[n-1] + x[n] - x[n-1])
 *   alpha = 1 / (1 + 2*pi*fc/fs) ~= 0.894 -> Q15 fixed-point: 29300 / 32768
 */
#define HPF_ALPHA_Q15   29300

void drv_audio_hpf_reset(void)
{
    hpf_prev_x = 0;
    hpf_prev_y = 0;
}

void drv_audio_hpf_process_s16(int16_t *samples, size_t count)
{
    if (samples == RT_NULL)
    {
        return;
    }

    for (size_t i = 0; i < count; i++)
    {
        int32_t x = (int32_t)samples[i];
        int32_t y = (HPF_ALPHA_Q15 * (hpf_prev_y + x - hpf_prev_x)) >> 15;

        if (y > 32767)
        {
            y = 32767;
        }
        else if (y < -32768)
        {
            y = -32768;
        }

        hpf_prev_x = x;
        hpf_prev_y = y;
        samples[i] = (int16_t)y;
    }
}

rt_err_t drv_audio_init(void)
{
    if (audio_initialized)
    {
        return RT_EOK;
    }

    drv_audio_speaker_disable();
    drv_audio_hpf_reset();

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    mic_dev = rt_device_find(AUDIO_MIC_DEV_PRIMARY);
    if (mic_dev == RT_NULL)
    {
        mic_dev = rt_device_find(AUDIO_MIC_DEV_FALLBACK);
    }
    if (mic_dev != RT_NULL)
    {
        rt_device_open(mic_dev, RT_DEVICE_OFLAG_RDONLY);
    }

    spk_dev = rt_device_find(AUDIO_SPK_DEV_PRIMARY);
    if (spk_dev == RT_NULL)
    {
        spk_dev = rt_device_find(AUDIO_SPK_DEV_FALLBACK);
    }
    if (spk_dev != RT_NULL)
    {
        rt_device_open(spk_dev, RT_DEVICE_OFLAG_WRONLY);
    }
#endif

    audio_initialized = RT_TRUE;
    return RT_EOK;
}

rt_err_t drv_audio_speaker_enable(void)
{
    if (!audio_initialized)
    {
        drv_audio_init();
    }

    drv_audio_hpf_reset();
    rt_err_t err = drv_74hc595_set_bits(SR_BIT_Q2_SD_SPEAKER);
    if (err == RT_EOK)
    {
        speaker_enabled = RT_TRUE;
    }
    return err;
}

rt_err_t drv_audio_speaker_disable(void)
{
    speaker_enabled = RT_FALSE;
    return drv_74hc595_clear_bits(SR_BIT_Q2_SD_SPEAKER);
}

rt_size_t drv_audio_spk_write_s16(int16_t *samples, size_t count)
{
    if (samples == RT_NULL || count == 0 || !speaker_enabled)
    {
        return 0;
    }

    /* Mandatory >= 300 Hz HPF applied in-place before DAC/AMP output */
    drv_audio_hpf_process_s16(samples, count);

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    if (spk_dev == RT_NULL)
    {
        return 0;
    }

    rt_size_t written = rt_device_write(spk_dev, 0, samples, count * sizeof(int16_t));
    return written / sizeof(int16_t);
#else
    return count;
#endif
}

rt_size_t drv_audio_mic_read_s16(int16_t *buf, size_t max_samples)
{
    if (buf == RT_NULL || max_samples == 0)
    {
        return 0;
    }

    if (!audio_initialized)
    {
        drv_audio_init();
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    if (mic_dev == RT_NULL)
    {
        return 0;
    }

    rt_size_t bytes_read = rt_device_read(mic_dev, 0, buf, max_samples * sizeof(int16_t));
    return bytes_read / sizeof(int16_t);
#else
    for (size_t i = 0; i < max_samples; i++)
    {
        buf[i] = (int16_t)((i & 1U) ? 120 : -120);
    }
    return max_samples;
#endif
}
