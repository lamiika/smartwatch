#include "drv_audio.h"
#include "drv_74hc595.h"
#include <rtdevice.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
#define AUDIO_HARDWARE
#include "bf0_hal.h"
#include <drivers/audio.h>
#endif

static rt_bool_t audio_initialized;
static rt_bool_t output_active;

/*
 * Second-order Butterworth high-pass, bilinear transform with prewarping.
 * K = tan(pi * 300 / 16000), b = 1 / (1 + sqrt(2)*K + K*K).
 * Feedback coefficients are 2*(1-K*K)*b and -(1-sqrt(2)*K+K*K)*b.
 * Difference the input in 32 bits for exact DC rejection. Retain the full
 * output state across blocks, rounding and saturating only the PCM copy.
 */
#if AUDIO_SAMPLE_RATE_HZ != 16000 || AUDIO_HPF_CUTOFF_HZ != 300
#error Recalculate the speaker biquad for the new sample rate or cutoff
#endif
static int32_t hpf_x1, hpf_x2;
static float hpf_y1, hpf_y2;

void drv_audio_hpf_reset(void)
{
    hpf_x1 = hpf_x2 = 0;
    hpf_y1 = hpf_y2 = 0.0f;
}

void drv_audio_hpf_process_s16(int16_t *samples, size_t count)
{
    if (!samples)
        return;

    for (size_t i = 0; i < count; ++i)
    {
        int32_t x = samples[i];
        float y = 0.9200661584f * (x - 2 * hpf_x1 + hpf_x2)
                + 1.8337326589f * hpf_y1 - 0.8465319748f * hpf_y2;
        hpf_x2 = hpf_x1;
        hpf_x1 = x;
        hpf_y2 = hpf_y1;
        hpf_y1 = y;
        int32_t pcm = (int32_t)(y + (y < 0.0f ? -0.5f : 0.5f));
        samples[i] = pcm > INT16_MAX ? INT16_MAX : pcm < INT16_MIN ? INT16_MIN : (int16_t)pcm;
    }
}

#ifdef AUDIO_HARDWARE
/* SiFli SDK example/rt_device/audprc/src/main.c, config_tx and start_tx.
 * SF32LB52x-User Manual V0p8p4.pdf, §11.3.4 pp. 269-270, TX0 -> codec. */
#define DAC_VOLUME_HALF_DB   (-12 * 2)
#define MONO_ROUTE           0x5050 /* TX0 plus silence, no RX or second source */
#define CUSTOM_ROUTE         0xff
#define AMP_SETTLE_MS        30
#define DMA_TIMEOUT_MS       100
#define DMA_HALF_BYTES       (AUDIO_BLOCK_SAMPLES * sizeof(int16_t))

static rt_device_t prc, codec;
static struct rt_semaphore tx_ready;
static int dac_stream = AUDIO_STREAM_REPLAY | ((1 << HAL_AUDCODEC_DAC_CH0) << 8);
static int tx_stream = AUDIO_STREAM_REPLAY | ((1 << HAL_AUDPRC_TX_CH0) << 8);
static rt_bool_t dac_started, tx_started;

static rt_err_t tx_done(rt_device_t dev, void *buffer)
{
    (void)dev;
    (void)buffer;
    return rt_sem_release(&tx_ready);
}

static rt_err_t configure_tx(void)
{
    struct rt_audio_caps output = {
        .main_type = AUDIO_TYPE_OUTPUT,
        .sub_type = 1 << HAL_AUDCODEC_DAC_CH0,
        .udata.config = {.channels = 1, .samplerate = AUDIO_SAMPLE_RATE_HZ, .samplefmt = 16},
    };
    struct rt_audio_sr_convert rate = {
        .channel = 1, .source_sr = AUDIO_SAMPLE_RATE_HZ, .dest_sr = AUDIO_SAMPLE_RATE_HZ,
    };
    struct rt_audio_caps route = {
        .main_type = AUDIO_TYPE_SELECTOR, .sub_type = CUSTOM_ROUTE, .udata.value = MONO_ROUTE,
    };

    if (rt_device_control(codec, AUDIO_CTL_SETOUTPUT, (void *)AUDPRC_TX_TO_CODEC) ||
        rt_device_control(codec, AUDIO_CTL_CONFIGURE, &output) ||
        rt_device_control(prc, AUDIO_CTL_SETOUTPUT, (void *)AUDPRC_TX_TO_CODEC) ||
        rt_device_control(prc, AUDIO_CTL_OUTPUTSRC, &rate) ||
        rt_device_control(prc, AUDIO_CTL_CONFIGURE, &route))
        return -RT_EIO;

    route.main_type = AUDIO_TYPE_MIXER;
    output.sub_type = HAL_AUDPRC_TX_CH0;
    if (rt_device_control(prc, AUDIO_CTL_CONFIGURE, &route) ||
        rt_device_control(prc, AUDIO_CTL_SET_TX_DMA_SIZE, (void *)DMA_HALF_BYTES) ||
        rt_device_control(prc, AUDIO_CTL_CONFIGURE, &output) ||
        rt_device_control(codec, AUDIO_CTL_SETVOLUME, (void *)DAC_VOLUME_HALF_DB) ||
        rt_device_control(codec, AUDIO_CTL_MUTE, (void *)1))
        return -RT_EIO;
    return RT_EOK;
}
#endif

rt_err_t drv_audio_init(void)
{
    if (audio_initialized)
        return RT_EOK;

#ifdef AUDIO_HARDWARE
    prc = rt_device_find("audprc");
    codec = rt_device_find("audcodec");
    if (!prc || !codec)
        return -RT_ENOSYS;
    if (rt_device_open(prc, RT_DEVICE_OFLAG_WRONLY) != RT_EOK)
        return -RT_EIO;
    if (rt_device_open(codec, RT_DEVICE_OFLAG_WRONLY) != RT_EOK)
    {
        rt_device_close(prc);
        return -RT_EIO;
    }
    if (rt_sem_init(&tx_ready, "spktx", 0, RT_IPC_FLAG_FIFO) != RT_EOK)
    {
        rt_device_close(codec);
        rt_device_close(prc);
        return -RT_EIO;
    }
#endif
    audio_initialized = RT_TRUE;
    return RT_EOK;
}

static rt_err_t start_output(rt_bool_t enable_amp)
{
    if (output_active)
        return -RT_EBUSY;

    rt_err_t err = drv_74hc595_clear_bits(SR_BIT_Q2_SD_SPEAKER);
    if (err != RT_EOK)
        return err;
    err = drv_audio_init();
    if (err != RT_EOK)
        return err;

    drv_audio_hpf_reset();
#ifdef AUDIO_HARDWARE
    /* The SDK allocates zeroed TX halves on each CONFIGURE and frees them on STOP. */
    err = configure_tx();
    if (err != RT_EOK)
        goto fail;

    rt_sem_control(&tx_ready, RT_IPC_CMD_RESET, RT_NULL);
    err = -RT_EIO;
    if (rt_device_control(codec, AUDIO_CTL_START, &dac_stream) != RT_EOK)
        goto fail;
    dac_started = RT_TRUE;
    if (rt_device_set_tx_complete(prc, tx_done) != RT_EOK ||
        rt_device_control(prc, AUDIO_CTL_START, &tx_stream) != RT_EOK)
        goto fail;
    tx_started = RT_TRUE;

    /* Keep Q2 low until DMA has actually advanced through silence. */
    err = rt_sem_take(&tx_ready, rt_tick_from_millisecond(DMA_TIMEOUT_MS));
    if (err != RT_EOK)
        goto fail;
    /* Unmute into zero PCM while U11 is still off. Keep the unmute
     * transition and amplifier startup separate on the shared BAT rail. */
    err = rt_device_control(codec, AUDIO_CTL_MUTE, RT_NULL);
    if (err != RT_EOK)
        goto fail;
    rt_thread_mdelay(AMP_SETTLE_MS);
#endif
    if (enable_amp)
    {
        rt_kprintf("SPEAKER enabling amp with silent PCM\n");
        err = drv_74hc595_set_bits(SR_BIT_Q2_SD_SPEAKER);
        if (err != RT_EOK)
            goto fail;
#ifdef AUDIO_HARDWARE
        /* PAM8013.pdf p. 7, POP and Click Circuitry. Keep streaming zeros
         * during the SDK example's amplifier settling interval. */
        rt_thread_mdelay(AMP_SETTLE_MS);
#endif
    }
    rt_kprintf("SPEAKER starting PCM amp=%s\n", enable_amp ? "on" : "off");
#ifdef AUDIO_HARDWARE
    rt_sem_control(&tx_ready, RT_IPC_CMD_RESET, RT_NULL);
#endif
    output_active = RT_TRUE;
    return RT_EOK;

fail:
#ifdef AUDIO_HARDWARE
    /* A failed setup may have allocated TX halves without starting DMA. */
    if (!tx_started)
        rt_device_control(prc, AUDIO_CTL_SHUTDOWN, RT_NULL);
#endif
    drv_audio_speaker_disable();
    return err;
}

rt_err_t drv_audio_speaker_enable(void)
{
    return start_output(RT_TRUE);
}

rt_err_t drv_audio_dac_only_enable(void)
{
    return start_output(RT_FALSE);
}

rt_err_t drv_audio_speaker_disable(void)
{
    output_active = RT_FALSE;
    rt_err_t err = drv_74hc595_clear_bits(SR_BIT_Q2_SD_SPEAKER);
#ifdef AUDIO_HARDWARE
    if (dac_started)
    {
        /* Always continue shutdown even if an earlier operation fails. */
        if (rt_device_set_tx_complete(prc, RT_NULL) != RT_EOK)
            err = -RT_EIO;
        if (rt_device_control(codec, AUDIO_CTL_MUTE, (void *)1) != RT_EOK)
            err = -RT_EIO;
        if (tx_started && rt_device_control(prc, AUDIO_CTL_STOP, &tx_stream) != RT_EOK)
            err = -RT_EIO;
        if (rt_device_control(codec, AUDIO_CTL_STOP, &dac_stream) != RT_EOK)
            err = -RT_EIO;
        tx_started = dac_started = RT_FALSE;
    }
#endif
    return err;
}

rt_size_t drv_audio_spk_write_s16(int16_t *samples, size_t count)
{
    if (!samples || count != AUDIO_BLOCK_SAMPLES || !output_active)
        return 0;

    drv_audio_hpf_process_s16(samples, count);
#ifdef AUDIO_HARDWARE
    /* The SDK writes to the most recently completed half. Never queue two
     * writes to the same half if the producer missed a DMA deadline. */
    if (rt_sem_take(&tx_ready, rt_tick_from_millisecond(DMA_TIMEOUT_MS)) != RT_EOK ||
        rt_sem_take(&tx_ready, 0) == RT_EOK ||
        rt_device_write(prc, 0, samples, DMA_HALF_BYTES) != DMA_HALF_BYTES)
        return 0;
#endif
    return count;
}
