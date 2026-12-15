#include "drv_gnss.h"
#include "drv_74hc595.h"
#include <rtdevice.h>
#include <string.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
static rt_device_t gnss_uart = RT_NULL;
#endif

static rt_bool_t gnss_initialized = RT_FALSE;
static rt_bool_t gnss_powered = RT_FALSE;

rt_err_t drv_gnss_init(void)
{
    if (gnss_initialized)
    {
        return RT_EOK;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    gnss_uart = rt_device_find(GNSS_UART_DEV_NAME);
    if (gnss_uart == RT_NULL)
    {
        rt_kprintf("ERR: %s device not found!\n", GNSS_UART_DEV_NAME);
        return -RT_ERROR;
    }

    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
    config.baud_rate = GNSS_UART_BAUDRATE;
    rt_device_control(gnss_uart, RT_DEVICE_CTRL_CONFIG, &config);

    /* Use DMA RX per BSP_UART2_RX_USING_DMA; fall back to INT_RX if DMA is disabled */
    if (rt_device_open(gnss_uart, RT_DEVICE_FLAG_DMA_RX) != RT_EOK)
    {
        if (rt_device_open(gnss_uart, RT_DEVICE_FLAG_INT_RX) != RT_EOK)
        {
            rt_kprintf("ERR: failed to open %s!\n", GNSS_UART_DEV_NAME);
            return -RT_ERROR;
        }
    }
#endif

    drv_gnss_power_off();
    gnss_initialized = RT_TRUE;

    return RT_EOK;
}

rt_err_t drv_gnss_power_on(void)
{
    if (!gnss_initialized)
    {
        rt_err_t err = drv_gnss_init();
        if (err != RT_EOK)
        {
            return err;
        }
    }

    if (gnss_powered)
    {
        return RT_EOK;
    }

    /* Enable GNSS load switch (Q5), keep EXTINT high (Q6), release active-low RESET (Q7) */
    rt_err_t err = drv_74hc595_set_bits(SR_BIT_Q5_LOAD_GNSS |
                                        SR_BIT_Q6_GNSS_EXTINT |
                                        SR_BIT_Q7_GNSS_RESET);
    if (err != RT_EOK)
    {
        return err;
    }

    rt_thread_mdelay(GNSS_BOOT_DELAY_MS);
    gnss_powered = RT_TRUE;

    return RT_EOK;
}

rt_err_t drv_gnss_power_off(void)
{
    rt_err_t err = drv_74hc595_clear_bits(SR_BIT_Q5_LOAD_GNSS |
                                          SR_BIT_Q6_GNSS_EXTINT |
                                          SR_BIT_Q7_GNSS_RESET);
    gnss_powered = RT_FALSE;
    return err;
}

rt_bool_t drv_gnss_is_powered(void)
{
    return gnss_powered;
}

rt_size_t drv_gnss_read_nmea_line(char *buf, size_t buf_size, rt_int32_t timeout_ms)
{
    if (buf == RT_NULL || buf_size < 2)
    {
        return 0;
    }

    if (!gnss_powered)
    {
        if (drv_gnss_power_on() != RT_EOK)
        {
            return 0;
        }
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    if (gnss_uart == RT_NULL)
    {
        return 0;
    }

    size_t idx = 0;
    rt_tick_t start = rt_tick_get();
    rt_tick_t timeout_ticks = rt_tick_from_millisecond(timeout_ms);

    while ((rt_tick_get() - start) < timeout_ticks && idx < (buf_size - 1))
    {
        char ch = 0;
        if (rt_device_read(gnss_uart, -1, &ch, 1) == 1)
        {
            if (ch == '\r')
            {
                continue;
            }
            if (ch == '\n')
            {
                if (idx > 0)
                {
                    break;
                }
                continue;
            }
            buf[idx++] = ch;
        }
        else
        {
            rt_thread_mdelay(2);
        }
    }

    buf[idx] = '\0';
    return idx;
#else
    (void)timeout_ms;
    static uint8_t sim_toggle = 0;
    const char *nmea = (sim_toggle++ & 1U)
        ? "$GNRMC,123519.00,A,6214.50,N,02544.80,E,0.00,0.00,141226,,,A*76"
        : "$GNGGA,123519.00,6214.50,N,02544.80,E,1,08,0.9,105.0,M,20.0,M,,*6A";

    rt_strncpy(buf, nmea, buf_size - 1);
    buf[buf_size - 1] = '\0';
    return strlen(buf);
#endif
}
