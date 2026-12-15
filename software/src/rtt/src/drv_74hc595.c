#include "drv_74hc595.h"
#include <rtdevice.h>
#include <rthw.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
#include "bf0_hal.h"
#include "drv_io.h"

/* Pin assignments: DS = PA31, STCP = PA32, SHCP = PA33 */
#define SR_PIN_DS     31
#define SR_PIN_STCP   32
#define SR_PIN_SHCP   33
#endif

static struct rt_mutex sr_lock;
static uint8_t sr_shadow = SR_BOOT_DEFAULT_MASK;
static rt_bool_t sr_initialized = RT_FALSE;

static void sr_shift_out_hw(uint8_t data)
{
#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    rt_pin_write(SR_PIN_STCP, PIN_LOW);

    /* Shift MSB (Q7) first down to LSB (Q0) */
    for (int i = 7; i >= 0; i--)
    {
        rt_pin_write(SR_PIN_SHCP, PIN_LOW);
        rt_pin_write(SR_PIN_DS, (data & (1U << i)) ? PIN_HIGH : PIN_LOW);
        rt_hw_us_delay(1);
        rt_pin_write(SR_PIN_SHCP, PIN_HIGH);
        rt_hw_us_delay(1);
    }

    rt_pin_write(SR_PIN_STCP, PIN_HIGH);
    rt_hw_us_delay(1);
    rt_pin_write(SR_PIN_STCP, PIN_LOW);
#else
    (void)data;
#endif
}

int drv_74hc595_init(void)
{
    if (sr_initialized)
    {
        return RT_EOK;
    }

    rt_mutex_init(&sr_lock, "sr595", RT_IPC_FLAG_PRIO);

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    HAL_PIN_Set(PAD_PA31, GPIO_A31, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA32, GPIO_A32, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA33, GPIO_A33, PIN_NOPULL, 1);

    rt_pin_mode(SR_PIN_DS, PIN_MODE_OUTPUT);
    rt_pin_mode(SR_PIN_STCP, PIN_MODE_OUTPUT);
    rt_pin_mode(SR_PIN_SHCP, PIN_MODE_OUTPUT);

    rt_pin_write(SR_PIN_DS, PIN_LOW);
    rt_pin_write(SR_PIN_STCP, PIN_LOW);
    rt_pin_write(SR_PIN_SHCP, PIN_LOW);
#endif

    sr_shadow = SR_BOOT_DEFAULT_MASK;
    sr_shift_out_hw(sr_shadow);
    sr_initialized = RT_TRUE;

    return RT_EOK;
}
INIT_BOARD_EXPORT(drv_74hc595_init);

rt_err_t drv_74hc595_write(uint8_t mask)
{
    if ((mask & SR_BIT_Q3_DBG_RST_N) == 0)
    {
        return -RT_EINVAL;
    }

    if (!sr_initialized)
    {
        drv_74hc595_init();
    }

    rt_mutex_take(&sr_lock, RT_WAITING_FOREVER);
    sr_shadow = mask;
    sr_shift_out_hw(sr_shadow);
    rt_mutex_release(&sr_lock);

    return RT_EOK;
}

rt_err_t drv_74hc595_set_bits(uint8_t set_mask)
{
    if (!sr_initialized)
    {
        drv_74hc595_init();
    }

    rt_mutex_take(&sr_lock, RT_WAITING_FOREVER);
    sr_shadow = (uint8_t)(sr_shadow | set_mask | SR_BIT_Q3_DBG_RST_N);
    sr_shift_out_hw(sr_shadow);
    rt_mutex_release(&sr_lock);

    return RT_EOK;
}

rt_err_t drv_74hc595_clear_bits(uint8_t clear_mask)
{
    if ((clear_mask & SR_BIT_Q3_DBG_RST_N) != 0)
    {
        return -RT_EINVAL;
    }

    if (!sr_initialized)
    {
        drv_74hc595_init();
    }

    rt_mutex_take(&sr_lock, RT_WAITING_FOREVER);
    sr_shadow = (uint8_t)((sr_shadow & ~clear_mask) | SR_BIT_Q3_DBG_RST_N);
    sr_shift_out_hw(sr_shadow);
    rt_mutex_release(&sr_lock);

    return RT_EOK;
}

uint8_t drv_74hc595_get_shadow(void)
{
    uint8_t val;
    if (!sr_initialized)
    {
        return SR_BOOT_DEFAULT_MASK;
    }
    rt_mutex_take(&sr_lock, RT_WAITING_FOREVER);
    val = sr_shadow;
    rt_mutex_release(&sr_lock);
    return val;
}
