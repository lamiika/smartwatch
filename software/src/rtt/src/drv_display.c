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
    /* Assert PA9 (Load Switch) and PA1 (VCI_EN) high before pulsing PA0 (Reset) */
    HAL_PIN_Set(PAD_PA09, GPIO_A9, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA01, GPIO_A1, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA00, GPIO_A0, PIN_NOPULL, 1);

    rt_pin_mode(DISPLAY_PIN_LOAD_SW, PIN_MODE_OUTPUT);
    rt_pin_mode(DISPLAY_PIN_VCI_EN,  PIN_MODE_OUTPUT);
    rt_pin_mode(DISPLAY_PIN_RESET,   PIN_MODE_OUTPUT);

    rt_pin_write(DISPLAY_PIN_LOAD_SW, PIN_HIGH);
    rt_pin_write(DISPLAY_PIN_VCI_EN,  PIN_HIGH);
    rt_thread_mdelay(10);

    rt_pin_write(DISPLAY_PIN_RESET, PIN_LOW);
    rt_thread_mdelay(10);
    rt_pin_write(DISPLAY_PIN_RESET, PIN_HIGH);
    rt_thread_mdelay(20);

    lcd_dev = rt_device_find(DISPLAY_LCD_DEV_NAME);
    if (lcd_dev == RT_NULL)
    {
        rt_kprintf("ERR: %s device not found!\n", DISPLAY_LCD_DEV_NAME);
        return -RT_ERROR;
    }

    if (rt_device_open(lcd_dev, RT_DEVICE_OFLAG_RDWR) != RT_EOK)
    {
        rt_kprintf("ERR: failed to open %s!\n", DISPLAY_LCD_DEV_NAME);
        return -RT_ERROR;
    }

    uint8_t brightness = 255;
    rt_device_control(lcd_dev, RTGRAPHIC_CTRL_SET_BRIGHTNESS, &brightness);
    rt_device_control(lcd_dev, RTGRAPHIC_CTRL_POWERON, RT_NULL);
#endif

    display_initialized = RT_TRUE;
    return RT_EOK;
}

rt_err_t drv_display_fill_color_bars(void)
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
    if (lcd_dev == RT_NULL)
    {
        return -RT_ERROR;
    }

    struct rt_device_graphic_info info;
    rt_memset(&info, 0, sizeof(info));
    if (rt_device_control(lcd_dev, RTGRAPHIC_CTRL_GET_INFO, &info) != RT_EOK)
    {
        rt_kprintf("ERR: failed to get LCD graphic info!\n");
        return -RT_ERROR;
    }

    const struct rt_device_graphic_ops *ops = rt_graphix_ops(lcd_dev);
    if (ops == RT_NULL || ops->set_window == RT_NULL || ops->draw_rect == RT_NULL)
    {
        rt_kprintf("ERR: LCD graphic ops unavailable!\n");
        return -RT_ERROR;
    }

    /* Configure RGB565 pixel format before calling LCDC draw_rect */
    uint16_t cf = RTGRAPHIC_PIXEL_FORMAT_RGB565;
    rt_device_control(lcd_dev, RTGRAPHIC_CTRL_SET_MODE, &cf);

    uint16_t width  = (info.width > 0)  ? info.width  : LCD_HOR_RES_MAX;
    uint16_t height = (info.height > 0) ? info.height : LCD_VER_RES_MAX;
    const uint8_t bpp = 2U;

    const uint16_t strip_rows = 16U;
    size_t strip_bytes = (size_t)width * strip_rows * bpp;
    uint8_t *strip_buf = (uint8_t *)rt_malloc(strip_bytes);
    if (strip_buf == RT_NULL)
    {
        rt_kprintf("ERR: LCD strip buffer alloc failed (%u bytes)!\n", (unsigned int)strip_bytes);
        return -RT_ENOMEM;
    }

    uint16_t third = height / 3U;

    for (uint16_t y = 0; y < height; y += strip_rows)
    {
        uint16_t rows = ((y + strip_rows) <= height) ? strip_rows : (height - y);

        /* Top third = Red, Middle third = Green, Bottom third = Blue */
        uint16_t rgb565 = 0x001F;
        if (y < third)
        {
            rgb565 = 0xF800;
        }
        else if (y < (third * 2U))
        {
            rgb565 = 0x07E0;
        }

        for (size_t px = 0; px < ((size_t)rows * width); px++)
        {
            strip_buf[px * 2U + 0] = (uint8_t)(rgb565 & 0xFFU);
            strip_buf[px * 2U + 1] = (uint8_t)((rgb565 >> 8) & 0xFFU);
        }

        ops->set_window(0, (int)y, (int)width - 1, (int)(y + rows) - 1);
        ops->draw_rect((const char *)strip_buf, 0, (int)y, (int)width - 1, (int)(y + rows) - 1);
    }

    rt_free(strip_buf);
    rt_kprintf("LCD color bars rendered (%ux%u, RGB565)\n", width, height);
#endif

    return RT_EOK;
}

rt_bool_t drv_display_is_ready(void)
{
    return display_initialized;
}
