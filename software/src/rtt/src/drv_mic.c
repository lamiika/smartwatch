#include "mic_capture.h"
#if defined(BSP_USING_BOARD_SF32LB52_CUSTOM)
#include "bf0_hal.h"
#include "drv_config.h"

/* MK1 LR is grounded. Sample during CLK low, after the 140 ns maximum
 * data-valid delay. IM68D121J datasheet Tables 5-6 pp.9-11, Fig.11 p.12.
 * ATIM1 CH1 PWM2 rises halfway through each cycle. CH3 triggers a GPIO
 * read at 1/4 cycle (312 ns) with no CH3 pin. SF32LB52x-User Manual
 * V0p8p4.pdf Table 6-1 p.79 (atim1_cc3), section 9.3 (advanced timer).
 * See SDK example/hal/pwm/src/main.c ATIM1_Init. */
extern int board_mic_clock(int running);
static GPT_HandleTypeDef timer;
static DMA_HandleTypeDef dma;
static uint32_t raw[2][MIC_HALF_WORDS];
static struct rt_semaphore ready;
static volatile unsigned completed;
static unsigned consumed;
static volatile rt_bool_t failed;
static rt_bool_t initialized;

static void half_ready(DMA_HandleTypeDef *handle)
{
    if (handle->ErrorCode != HAL_DMA_ERROR_NONE)
        failed = RT_TRUE;
    ++completed;
    rt_sem_release(&ready);
}

rt_err_t mic_start(rt_tick_t start)
{
    const unsigned rate = AUDIO_SAMPLE_RATE_HZ * MIC_OSR;
    unsigned clock = HAL_RCC_GetPCLKFreq(CORE_ID_HCPU, 1);
    unsigned period = clock / rate;
    if (period < 20 || clock % rate)
        return -RT_EINVAL;
    if (!initialized)
    {
        if (rt_sem_init(&ready, "micdma", 0, RT_IPC_FLAG_FIFO) != RT_EOK)
            return -RT_EIO;
        initialized = RT_TRUE;
    }
    rt_sem_control(&ready, RT_IPC_CMD_RESET, RT_NULL);
    failed = RT_FALSE;
    completed = consumed = 0;
    timer = (GPT_HandleTypeDef){
        .Instance = (GPT_TypeDef *)hwp_atim1, .core = CORE_ID_HCPU,
        .Init = {.CounterMode = GPT_COUNTERMODE_UP, .Period = period - 1},
    };
    GPT_ClockConfigTypeDef source = {.ClockSource = GPT_CLOCKSOURCE_INTERNAL};
    GPT_OC_InitTypeDef channel = {.OCMode = GPT_OCMODE_PWM2, .Pulse = period / 2,
        .OCPolarity = GPT_OCPOLARITY_HIGH, .OCFastMode = GPT_OCFAST_DISABLE};
    if (HAL_GPT_Base_Init(&timer) != HAL_OK ||
        HAL_GPT_ConfigClockSource(&timer, &source) != HAL_OK ||
        HAL_GPT_PWM_Init(&timer) != HAL_OK ||
        HAL_GPT_PWM_ConfigChannel(&timer, &channel, GPT_CHANNEL_1) != HAL_OK)
        goto fail;
    channel.OCMode = GPT_OCMODE_TIMING;
    channel.Pulse = period / 4;
    if (HAL_GPT_OC_ConfigChannel(&timer, &channel, GPT_CHANNEL_3) != HAL_OK ||
        HAL_GPT_GenerateEvent(&timer, GPT_EVENTSOURCE_UPDATE) != HAL_OK)
        goto fail;

    /* HAL dynamically allocates a free DMAC1 channel at Start_IT. */
    dma = (DMA_HandleTypeDef){
        .Instance = DMA1_Channel1,
        .Init = {.Request = PWMA1_CC3_DMA_REQUEST, .Direction = DMA_PERIPH_TO_MEMORY,
                 .PeriphInc = DMA_PINC_DISABLE, .MemInc = DMA_MINC_ENABLE,
                 .PeriphDataAlignment = DMA_PDATAALIGN_WORD, .MemDataAlignment = DMA_MDATAALIGN_WORD,
                 .Mode = DMA_CIRCULAR, .Priority = DMA_PRIORITY_HIGH},
    };
    if (HAL_DMA_Init(&dma) != HAL_OK)
        goto fail;
    dma.XferHalfCpltCallback = half_ready;
    dma.XferCpltCallback = half_ready;
    dma.XferErrorCallback = half_ready;
    rt_int32_t wait = (rt_int32_t)(start - rt_tick_get());
    if (wait > 0)
        rt_thread_delay(wait);
    if (board_mic_clock(1) ||
        HAL_DMA_Start_IT(&dma, (uint32_t)&hwp_gpio1->DIR, (uint32_t)raw, 2 * MIC_HALF_WORDS) != HAL_OK)
        goto fail;
    __HAL_GPT_ENABLE_DMA(&timer, GPT_DMA_CC3);
    if (HAL_GPT_PWM_Start(&timer, GPT_CHANNEL_1) != HAL_OK)
    {
        mic_stop();
        return -RT_EIO;
    }
    return RT_EOK;
fail:
    board_mic_clock(0);
    HAL_GPT_Base_DeInit(&timer);
    return -RT_EIO;
}

rt_err_t mic_next(const uint32_t **words)
{
    if (rt_sem_take(&ready, rt_tick_from_millisecond(50)) != RT_EOK)
        return -RT_ETIMEOUT;
    if (failed || completed != consumed + 1)
        return -RT_EIO;
    *words = raw[consumed++ & 1U];
    return RT_EOK;
}

rt_err_t mic_stop(void)
{
    __HAL_GPT_DISABLE_DMA(&timer, GPT_DMA_CC3);
    int err = HAL_GPT_PWM_Stop(&timer, GPT_CHANNEL_1);
    err |= board_mic_clock(0);
    if (!failed)
        err |= HAL_DMA_Abort(&dma);
    err |= HAL_GPT_Base_DeInit(&timer);
    return err || failed || completed != consumed ? -RT_EIO : RT_EOK;
}
#endif
