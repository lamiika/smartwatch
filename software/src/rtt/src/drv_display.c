#include "drv_display.h"
#include <rtdevice.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
#include "bf0_hal.h"
#include "drv_io.h"
#include "drv_lcd.h"

static rt_device_t lcd_dev = RT_NULL;
#endif

static rt_bool_t display_initialized = RT_FALSE;

rt_err_t drv_display_init(void)
{
    if (display_initialized)
    {
        return RT_EOK;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    /* Configure PA0 (RESET), PA1 (VCI_EN), and PA9 (LOAD_SW) */
    HAL_PIN_Set(PAD_PA00, GPIO_A0, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA01, GPIO_A1, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA09, GPIO_A9, PIN_NOPULL, 1);

    rt_pin_mode(DISPLAY_PIN_LOAD_SW, PIN_MODE_OUTPUT);
    rt_pin_mode(DISPLAY_PIN_VCI_EN,  PIN_MODE_OUTPUT);
    rt_pin_mode(DISPLAY_PIN_RESET,   PIN_MODE_OUTPUT);

    /* Power-on sequence: Load Switch -> VCI -> Reset pulse */
    rt_pin_write(DISPLAY_PIN_LOAD_SW, PIN_HIGH);
    rt_thread_mdelay(10);
    rt_pin_write(DISPLAY_PIN_VCI_EN, PIN_HIGH);
    rt_thread_mdelay(10);

    rt_pin_write(DISPLAY_PIN_RESET, PIN_HIGH);
    rt_thread_mdelay(10);
    rt_pin_write(DISPLAY_PIN_RESET, PIN_LOW);
    rt_thread_mdelay(15);
    rt_pin_write(DISPLAY_PIN_RESET, PIN_HIGH);
    rt_thread_mdelay(120);

    lcd_dev = rt_device_find(DISPLAY_LCD_DEV_NAME);
    if (lcd_dev != RT_NULL)
    {
        if (rt_device_open(lcd_dev, RT_DEVICE_OFLAG_RDWR) != RT_EOK)
        {
            rt_kprintf("ERR: failed to open %s device!\n", DISPLAY_LCD_DEV_NAME);
            return -RT_ERROR;
        }

        uint8_t brightness = 0xFF;
        rt_device_control(lcd_dev, RTGRAPHIC_CTRL_SET_BRIGHTNESS, &brightness);
        rt_device_control(lcd_dev, RTGRAPHIC_CTRL_POWERON, RT_NULL);
    }
#endif

    display_initialized = RT_TRUE;
    return RT_EOK;
}

rt_err_t drv_display_set_brightness(uint8_t level)
{
    if (!display_initialized)
    {
        rt_err_t err = drv_display_init();
        if (err != RT_EOK)
        {
            return err;
        }
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    if (lcd_dev != RT_NULL)
    {
        return rt_device_control(lcd_dev, RTGRAPHIC_CTRL_SET_BRIGHTNESS, &level);
    }
#else
    (void)level;
#endif
    return RT_EOK;
}

rt_err_t drv_display_sleep(rt_bool_t sleep_en)
{
    if (!display_initialized)
    {
        return -RT_ERROR;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    if (lcd_dev != RT_NULL)
    {
        int cmd = sleep_en ? RTGRAPHIC_CTRL_POWEROFF : RTGRAPHIC_CTRL_POWERON;
        return rt_device_control(lcd_dev, cmd, RT_NULL);
    }
#else
    (void)sleep_en;
#endif
    return RT_EOK;
}

rt_bool_t drv_display_is_ready(void)
{
    return display_initialized;
}

