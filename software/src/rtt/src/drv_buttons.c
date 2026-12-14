#include "drv_buttons.h"
#include <rtdevice.h>

typedef struct
{
    uint8_t pin;
    uint8_t active_level;
} btn_hw_cfg_t;

static const btn_hw_cfg_t btn_cfg[BTN_COUNT] =
{
    { BTN_PIN_SW1, PIN_HIGH }, /* SW1 (PA34): active-high */
    { BTN_PIN_SW2, PIN_LOW  }, /* SW2 (PA35): active-low  */
    { BTN_PIN_SW3, PIN_LOW  }, /* SW3 (PA36): active-low  */
    { BTN_PIN_SW4, PIN_LOW  }, /* SW4 (PA37): active-low  */
    { BTN_PIN_SW5, PIN_LOW  }, /* SW5 (PA38): active-low  */
};

static rt_bool_t buttons_initialized = RT_FALSE;

rt_err_t drv_buttons_init(void)
{
    if (buttons_initialized)
    {
        return RT_EOK;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    rt_pin_mode(BTN_PIN_SW1, PIN_MODE_INPUT_PULLDOWN);
    rt_pin_mode(BTN_PIN_SW2, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(BTN_PIN_SW3, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(BTN_PIN_SW4, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(BTN_PIN_SW5, PIN_MODE_INPUT_PULLUP);
#endif

    buttons_initialized = RT_TRUE;
    return RT_EOK;
}

int drv_buttons_read_raw_pin(uint8_t pin)
{
    if (!buttons_initialized)
    {
        drv_buttons_init();
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    return rt_pin_read(pin);
#else
    (void)pin;
    /* Simulator idle logic level (matches Robot Framework Test 03 expectations) */
    return PIN_HIGH;
#endif
}

rt_bool_t drv_buttons_is_pressed(drv_button_id_t id)
{
    if (id >= BTN_COUNT)
    {
        return RT_FALSE;
    }

    if (!buttons_initialized)
    {
        drv_buttons_init();
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    int level = rt_pin_read(btn_cfg[id].pin);
    return (level == btn_cfg[id].active_level) ? RT_TRUE : RT_FALSE;
#else
    (void)btn_cfg;
    return RT_FALSE;
#endif
}

uint8_t drv_buttons_get_pressed_mask(void)
{
    uint8_t mask = 0;
    for (int i = 0; i < BTN_COUNT; i++)
    {
        if (drv_buttons_is_pressed((drv_button_id_t)i))
        {
            mask |= (uint8_t)(1U << i);
        }
    }
    return mask;
}

