#include "drv_haptics.h"
#include "drv_74hc595.h"
#include <rtdevice.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
static struct rt_device_pwm *pwm_dev = RT_NULL;
#endif

static uint32_t cur_period_ns = HAPTICS_PWM_PERIOD_NS;
static uint32_t cur_pulse_ns  = 0;
static rt_bool_t haptics_initialized = RT_FALSE;

rt_err_t drv_haptics_init(void)
{
    if (haptics_initialized)
    {
        return RT_EOK;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    pwm_dev = (struct rt_device_pwm *)rt_device_find(HAPTICS_PWM_DEV_NAME);
    if (pwm_dev == RT_NULL)
    {
        rt_kprintf("ERR: %s device not found!\n", HAPTICS_PWM_DEV_NAME);
        return -RT_ERROR;
    }

    rt_pwm_set(pwm_dev, HAPTICS_PWM_CHANNEL, HAPTICS_PWM_PERIOD_NS, 0);
    rt_pwm_disable(pwm_dev, HAPTICS_PWM_CHANNEL);
#endif

    drv_74hc595_clear_bits(SR_BIT_Q4_LRA_EN);
    cur_period_ns = HAPTICS_PWM_PERIOD_NS;
    cur_pulse_ns  = 0;
    haptics_initialized = RT_TRUE;

    return RT_EOK;
}

rt_err_t drv_haptics_set_raw(uint32_t period_ns, uint32_t pulse_ns)
{
    if (period_ns == 0)
    {
        return -RT_EINVAL;
    }

    /* Enforce hard 90% max duty cycle clamp: pulse / period <= 0.90 */
    if ((uint64_t)pulse_ns * 100ULL > (uint64_t)period_ns * HAPTICS_MAX_DUTY_PERCENT)
    {
        return -RT_EINVAL;
    }

    if (!haptics_initialized)
    {
        rt_err_t err = drv_haptics_init();
        if (err != RT_EOK)
        {
            return err;
        }
    }

    cur_period_ns = period_ns;
    cur_pulse_ns  = pulse_ns;

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    return rt_pwm_set(pwm_dev, HAPTICS_PWM_CHANNEL, cur_period_ns, cur_pulse_ns);
#else
    return RT_EOK;
#endif
}

rt_err_t drv_haptics_set_intensity(uint8_t duty_percent)
{
    if (duty_percent > HAPTICS_MAX_DUTY_PERCENT)
    {
        return -RT_EINVAL;
    }

    uint32_t pulse = (uint32_t)(((uint64_t)HAPTICS_PWM_PERIOD_NS * duty_percent) / 100ULL);
    return drv_haptics_set_raw(HAPTICS_PWM_PERIOD_NS, pulse);
}

rt_err_t drv_haptics_enable(void)
{
    if (!haptics_initialized)
    {
        rt_err_t err = drv_haptics_init();
        if (err != RT_EOK)
        {
            return err;
        }
    }

    drv_74hc595_set_bits(SR_BIT_Q4_LRA_EN);

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    return rt_pwm_enable(pwm_dev, HAPTICS_PWM_CHANNEL);
#else
    return RT_EOK;
#endif
}

rt_err_t drv_haptics_disable(void)
{
    if (!haptics_initialized)
    {
        return RT_EOK;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    rt_pwm_disable(pwm_dev, HAPTICS_PWM_CHANNEL);
#endif

    drv_74hc595_clear_bits(SR_BIT_Q4_LRA_EN);
    return RT_EOK;
}

rt_err_t drv_haptics_pulse_ms(uint8_t duty_percent, uint32_t duration_ms)
{
    rt_err_t err = drv_haptics_set_intensity(duty_percent);
    if (err != RT_EOK)
    {
        return err;
    }

    err = drv_haptics_enable();
    if (err != RT_EOK)
    {
        return err;
    }

    rt_thread_mdelay(duration_ms);
    return drv_haptics_disable();
}

