/* Robot fixture. Run the production FinSH command and capture the SDK writes. */
#include "drv_audio.h"
#include "drv_74hc595.h"
#include "rtdevice.h"
#include <drivers/audio.h>
#include <stdlib.h>
#include <string.h>

int speaker(int argc, char **argv);
static struct rt_device prc = {"audprc"}, codec = {"audcodec"};
static tx_callback complete;
static unsigned writes;
static rt_tick_t now;
rt_tick_t rt_tick_get(void) { return now; }
void rt_thread_delay(rt_tick_t ticks) { now += ticks; }
static int dac_only, started, recording_test;
static uint8_t shadow = SR_BOOT_DEFAULT_MASK;
static FILE *pcm;
static const char *scenario;

#define IS(name) (strcmp(scenario, name) == 0)
#define TRACE(...) fprintf(stderr, __VA_ARGS__)

rt_device_t rt_device_find(const char *name)
{
    TRACE("find %s\n", name);
    if (!strcmp(name, prc.name) && !IS("missing-prc")) return &prc;
    if (!strcmp(name, codec.name) && !IS("missing-codec")) return &codec;
    return NULL;
}

rt_err_t rt_device_open(rt_device_t dev, int flags)
{
    TRACE("open %s %d\n", dev->name, flags);
    return dev == &codec && IS("open") ? -RT_EIO : RT_EOK;
}

rt_err_t rt_device_close(rt_device_t dev)
{
    TRACE("close %s\n", dev->name);
    return RT_EOK;
}

rt_err_t rt_device_set_tx_complete(rt_device_t dev, tx_callback callback)
{
    TRACE("callback %s %d\n", dev->name, !!callback);
    complete = callback;
    return RT_EOK;
}

rt_err_t rt_device_control(rt_device_t dev, int cmd, void *arg)
{
    struct rt_audio_caps *caps = arg;
    struct rt_audio_sr_convert *rate = arg;
    switch (cmd)
    {
    case AUDIO_CTL_CONFIGURE:
        if (caps->main_type == AUDIO_TYPE_OUTPUT)
            TRACE("pcm %s %d %u %u %u\n", dev->name, caps->sub_type, caps->udata.config.channels,
                  caps->udata.config.samplerate, caps->udata.config.samplefmt);
        else
            TRACE("route %s %d %x %x\n", dev->name, caps->main_type, caps->sub_type, caps->udata.value);
        if (dev == &prc && IS("configure")) return -RT_EIO;
        break;
    case AUDIO_CTL_OUTPUTSRC:
        TRACE("rate %s %u %u %u\n", dev->name, rate->channel, rate->source_sr, rate->dest_sr);
        break;
    case AUDIO_CTL_SETOUTPUT: TRACE("output %s %ld\n", dev->name, (long)arg); break;
    case AUDIO_CTL_SETVOLUME: TRACE("volume %s %ld\n", dev->name, (long)arg); break;
    case AUDIO_CTL_SET_TX_DMA_SIZE: TRACE("half %s %ld\n", dev->name, (long)arg); break;
    case AUDIO_CTL_MUTE:
        TRACE("mute %s %ld\n", dev->name, (long)arg);
        if (!arg && IS("unmute")) return -RT_EIO;
        break;
    case AUDIO_CTL_START:
        TRACE("start %s %x\n", dev->name, *(int *)arg);
        if (dev == &prc && IS("start")) return -RT_EIO;
        if (dev == &prc) started = 1;
        break;
    case AUDIO_CTL_SHUTDOWN: TRACE("shutdown %s\n", dev->name); break;
    case AUDIO_CTL_STOP:
        TRACE("stop %s %x\n", dev->name, *(int *)arg);
        if (dev == &prc && IS("stop")) return -RT_EIO;
        break;
    default: return -RT_ENOSYS;
    }
    return RT_EOK;
}

rt_err_t rt_sem_take(struct rt_semaphore *sem, int timeout)
{
    if (timeout)
    {
        if (!complete || timeout < 0 || timeout > 100 || IS("no-dma") || (IS("stall") && writes == 5))
            return -RT_ETIMEOUT;
        now += 10;
        if (started) TRACE("dma ready\n");
        started = 0;
        complete(&prc, NULL);
        if (IS("late") && writes == 5) complete(&prc, NULL);
    }
    if (!sem->value) return -RT_ETIMEOUT;
    --sem->value;
    return RT_EOK;
}

void rt_thread_mdelay(int ms)
{
    now += ms;
    TRACE("delay %d\n", ms);
    for (int i = 0; i < ms / 10 && complete; ++i) complete(&prc, NULL);
}

rt_size_t rt_device_write(rt_device_t dev, int pos, const void *buf, rt_size_t bytes)
{
    if (dev != &prc || pos != 0 || bytes != 320 || !!(shadow & SR_BIT_Q2_SD_SPEAKER) == dac_only)
        return 0;
    if (IS("short") && writes == 5) return bytes - 1;
    if (IS("replay-short") && writes == 160) return 0;
    ++writes;
    if (recording_test && writes == 102) TRACE("cue ended %u\n", now);
    return fwrite(buf, 1, bytes, pcm);
}

uint8_t drv_74hc595_get_shadow(void) { return shadow; }

rt_err_t drv_74hc595_set_bits(uint8_t bits)
{
    if (IS("amp")) return -RT_EIO;
    shadow |= bits;
    TRACE("sr %02x\n", shadow);
    return RT_EOK;
}

rt_err_t drv_74hc595_clear_bits(uint8_t bits)
{
    shadow &= ~bits;
    TRACE("sr %02x\n", shadow);
    return RT_EOK;
}

#ifdef BSP_USING_BOARD_SF32LB52_CUSTOM
#include "mic_capture.h"
#include <math.h>
int mic_test(int argc, char **argv);
static unsigned halves;
static int accumulator;
void *rt_malloc(size_t size) { return IS("oom") ? NULL : malloc(size); }
void rt_free(void *ptr) { free(ptr); TRACE("released\n"); }

rt_err_t mic_start(rt_tick_t start)
{
    if (complete || shadow != SR_BOOT_DEFAULT_MASK || start < now || IS("mic-start"))
        return -RT_EIO;
    now = start;
    halves = 0;
    accumulator = 0;
    TRACE("clock on %u\n", now);
    return RT_EOK;
}

rt_err_t mic_next(const uint32_t **words)
{
    static uint32_t data[MIC_HALF_WORDS];
    if (IS("mic-stall") && halves == 20) return -RT_ETIMEOUT;
    if (halves == 6) TRACE("capture %u\n", now);
    for (unsigned i = 0; i < MIC_HALF_WORDS; ++i)
    {
        unsigned n = halves * MIC_HALF_WORDS + i;
        unsigned hz = halves < 6 ? 2300 : halves < 206 ? 500 : halves < 406 ? 1000 : 1500;
        accumulator += 32768 + (int)(4000 * sin(6.283185307179586 * hz * n / 800000));
        data[i] = n & 1; /* unrelated GPIO input */
        if (accumulator >= 65536)
        {
            accumulator -= 65536;
            if (!IS("flat")) data[i] |= MIC_DATA_MASK;
        }
    }
    *words = data;
    now += IS("wrong-clock") ? 10 : 5;
    ++halves;
    return RT_EOK;
}

rt_err_t mic_stop(void)
{
    TRACE("clock off %u halves=%u\n", now, halves);
    return IS("mic-stop") ? -RT_EIO : RT_EOK;
}
#endif

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--filter"))
    {
        int16_t block[1024];
        size_t n, chunk = strtoul(argv[2], NULL, 10);
        if (!chunk || chunk > 1024) return 2;
        drv_audio_hpf_reset();
        while ((n = fread(block, sizeof(*block), chunk, stdin)) != 0)
        {
            drv_audio_hpf_process_s16(block, n);
            if (fwrite(block, sizeof(*block), n, stdout) != n) return 2;
        }
        return 0;
    }
    scenario = getenv("SCENARIO");
    pcm = fopen(getenv("PCM"), "wb");
    if (!pcm || !scenario) return 2;
    if (IS("preserve")) shadow |= SR_BIT_Q1_LOAD_I2C_S;
    dac_only = argc == 2 && !strcmp(argv[1], "dac");
    int result;
#ifdef BSP_USING_BOARD_SF32LB52_CUSTOM
    recording_test = argc > 1 && !strcmp(argv[1], "mic_test");
    if (recording_test)
        result = mic_test(argc - 1, argv + 1);
    else
#endif
        result = speaker(argc, argv);
    if (IS("repeat") && !result) result = speaker(argc, argv);
    TRACE("end sr=%02x writes=%u\n", shadow, writes);
    fclose(pcm);
    return result != 0;
}
