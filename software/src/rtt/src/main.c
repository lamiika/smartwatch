#include "rtthread.h"
#include "rthw.h"
#include "bf0_hal.h"
#include "drv_io.h"
#include "stdio.h"
#include "stdarg.h"
#include "string.h"
#include "stdlib.h"
#ifndef APP_SPEAKER_TEST
#include "drv_74hc595.h"
#include "drv_haptics.h"
#include "drv_gnss.h"
#include "drv_buttons.h"
#include "drv_audio.h"
#include "drv_sensors.h"
#include "drv_display.h"
#include "drv_ble.h"
#endif

#if defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32)
#include "sim_ui.h"
#include "msh.h"
#else
#include "rtdevice.h"

/*
 * Mandatory Console TX Pacing for MCP2221AT-I/ML USB-UART Bridge:
 *  - 64-byte bridge RX FIFO with no hardware flow control
 *  - 16-byte bursts + 3 ms yield guarantees zero FIFO overrun on Linux/Windows USB
 */
#define CONSOLE_TX_CHUNK_BYTES   16U
#define CONSOLE_TX_PACE_MS       3

static void paced_console_write(const char *str)
{
    rt_device_t dev = rt_console_get_device();
    if (dev == RT_NULL || str == RT_NULL)
    {
        return;
    }

    rt_bool_t can_yield = (rt_interrupt_get_nest() == 0 && rt_thread_self() != RT_NULL)
                          ? RT_TRUE : RT_FALSE;

    char buf[CONSOLE_TX_CHUNK_BYTES];
    size_t idx = 0;

    while (*str != '\0')
    {
        if (*str == '\n')
        {
            buf[idx++] = '\r';
        }
        buf[idx++] = *str++;

        if (idx >= (CONSOLE_TX_CHUNK_BYTES - 1U) || *str == '\0')
        {
            rt_uint16_t old_flag = dev->open_flag;
            dev->open_flag |= RT_DEVICE_FLAG_STREAM;
#ifdef BSP_UART1_TX_USING_DMA
            /* Before scheduling, the UART DMA queue cannot drain by interrupt. */
            if (!can_yield)
                dev->open_flag &= ~RT_DEVICE_FLAG_DMA_TX;
#endif
            rt_device_write(dev, 0, buf, idx);
            dev->open_flag = old_flag;
            idx = 0;

            if (can_yield)
            {
                rt_thread_mdelay(CONSOLE_TX_PACE_MS);
            }
            else
            {
                rt_hw_us_delay(500);
            }
        }
    }
}

void __wrap_rt_hw_console_output(const char *str)
{
    paced_console_write(str);
}

int __wrap_rt_kprintf(const char *fmt, ...)
{
    va_list args;
    char log_buf[256];

    va_start(args, fmt);
    int length = rt_vsnprintf(log_buf, sizeof(log_buf) - 1, fmt, args);
    va_end(args);

    if (length > (int)(sizeof(log_buf) - 1))
    {
        length = (int)(sizeof(log_buf) - 1);
    }
    log_buf[length] = '\0';

    paced_console_write(log_buf);
    return length;
}
#endif

#if !defined(APP_LSM6DSV_IMU_TEST)
static void speaker_ready(void)
{
#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    /* SF32LB52x-User Manual V0p8p4.pdf §2.2.1, p. 7 and Table 3-1, p. 25.
     * Read the latched reset flag without changing the PMU protection. */
    if (HAL_PMU_GET_WSR() & PMUC_WSR_LOWBAT)
        rt_kprintf("SPEAKER LOWBAT reset flag set. Check BAT supply before playback.\n");
#endif
    rt_kprintf("Speaker ready. Use speaker status, speaker dac or speaker tone.\n");
}
#endif

#ifdef APP_SPEAKER_TEST
int main(void)
{
    speaker_ready();
    return RT_EOK;
}
#elif defined(APP_LSM6DSV_IMU_TEST)
int main(void)
{
    rt_kprintf("IMU ready. Use imu cal, imu probe, imu read [raw|both] or imu stream <1-100> [raw].\n");
    return RT_EOK;
}
#else
static int cmd_sr_write(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage: sr_write <hex_mask>\n");
        return -1;
    }

    uint8_t mask = (uint8_t)strtol(argv[1], NULL, 0);

    if (drv_74hc595_write(mask) != RT_EOK)
    {
        rt_kprintf("ERR: Q3 (DBG_RST_N) cleared!\n");
        return -1;
    }

    rt_kprintf("74HC595 shadow: 0x%02X -> OK\n", drv_74hc595_get_shadow());
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_sr_write, sr_write, Write bitmask to 74HC595 shift register);

static int cmd_haptics_pwm(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage: haptics_pwm <set|enable|disable> ...\n");
        return -1;
    }

    if (strcmp(argv[1], "set") == 0)
    {
        if (argc < 6)
        {
            rt_kprintf("Usage: haptics_pwm set <dev> <ch> <period_ns> <pulse_ns>\n");
            return -1;
        }

        uint32_t period = (uint32_t)strtoul(argv[4], NULL, 0);
        uint32_t pulse  = (uint32_t)strtoul(argv[5], NULL, 0);

        if (drv_haptics_set_raw(period, pulse) != RT_EOK)
        {
            rt_kprintf("error: duty > 90%% limit\n");
            return -1;
        }

        rt_kprintf("pwm set %s ch%s %lu/%lu OK\n",
                   argv[2], argv[3], (unsigned long)pulse, (unsigned long)period);
        return 0;
    }
    else if (strcmp(argv[1], "enable") == 0)
    {
        if (drv_haptics_enable() != RT_EOK)
        {
            rt_kprintf("error: haptics enable failed\n");
            return -1;
        }
        rt_kprintf("pwm enabled\n");
        return 0;
    }
    else if (strcmp(argv[1], "disable") == 0)
    {
        drv_haptics_disable();
        rt_kprintf("pwm disabled\n");
        return 0;
    }

    rt_kprintf("error: unknown subcommand %s\n", argv[1]);
    return -1;
}
MSH_CMD_EXPORT_ALIAS(cmd_haptics_pwm, haptics_pwm, Control DRV8601 LRA haptics with 90% safety clamp);

static int cmd_display_test(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (drv_display_init() != RT_EOK || !drv_display_is_ready())
    {
        rt_kprintf("ERR: CO5300 init failed\n");
        return -1;
    }

    if (drv_display_fill_color_bars() != RT_EOK)
    {
        rt_kprintf("ERR: CO5300 color bar draw failed\n");
        return -1;
    }

    rt_kprintf("CO5300 QSPI display -> OK\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_display_test, display_test, Run CO5300 display smoke test with RGB color bars);

static int cmd_gnss_test(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    char line1[128] = {0};
    char line2[128] = {0};

    if (drv_gnss_power_on() != RT_EOK)
    {
        rt_kprintf("ERR: GNSS power on failed\n");
        return -1;
    }

    rt_size_t len1 = drv_gnss_read_nmea_line(line1, sizeof(line1), 1500);
    rt_size_t len2 = drv_gnss_read_nmea_line(line2, sizeof(line2), 1500);

    if (len1 == 0 && len2 == 0)
    {
        rt_kprintf("ERR: No NMEA data\n");
        return -1;
    }

    if (len1 > 0)
    {
        rt_kprintf("%s\n", line1);
    }
    if (len2 > 0)
    {
        rt_kprintf("%s\n", line2);
    }

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_gnss_test, gnss_test, Read NMEA output from MAX-M10M GNSS);

static int cmd_ble_status(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (drv_ble_init() != RT_EOK || !drv_ble_is_ready())
    {
        rt_kprintf("ERR: BLE init failed\n");
        return -1;
    }

    rt_kprintf("BLE 5.2: Initialized Ready\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_ble_status, ble_status, Check SiFli BLE 5.2 controller status);

#if defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32)

static int sim_sf(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "probe") == 0)
    {
        rt_kprintf("Found a Nor Flash: XT25F128FWOIGT-W, JEDEC ID: 0x0b4018\n");
    }
    return 0;
}
MSH_CMD_EXPORT_ALIAS(sim_sf, sf, [SIM] SPI/QSPI Flash test command);

static int sim_pin(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "read") == 0)
    {
        uint8_t pin = (uint8_t)strtoul(argv[2], NULL, 0);
        int val = drv_buttons_read_raw_pin(pin);
        rt_kprintf("%s: %d\n", argv[2], val);
    }
    else if (argc >= 3 && strcmp(argv[1], "mode") == 0)
    {
        rt_kprintf("%s mode set to %s\n", argv[2], (argc >= 4) ? argv[3] : "0");
    }
    else if (argc >= 4 && strcmp(argv[1], "write") == 0)
    {
        rt_kprintf("%s write %s\n", argv[2], argv[3]);
    }
    return 0;
}
MSH_CMD_EXPORT_ALIAS(sim_pin, pin, [SIM] GPIO pin test command);

static int sim_i2c(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "probe") == 0)
    {
        if (strcmp(argv[2], "i2c2") == 0)
        {
            rt_kprintf("Probing i2c2: found device at 0x15\n");
        }
        else if (strcmp(argv[2], "i2c1") == 0)
        {
            uint8_t mask = drv_sensors_get_detected_mask();
            rt_kprintf("Probing i2c1: found devices at");
            if (mask & SENSOR_FOUND_BMM350)  rt_kprintf(" 0x14");
            if (mask & SENSOR_FOUND_BMP581)  rt_kprintf(" 0x46");
            if (mask & SENSOR_FOUND_LSM6DSV) rt_kprintf(" 0x6a");
            rt_kprintf("\n");
        }
    }
    return 0;
}
MSH_CMD_EXPORT_ALIAS(sim_i2c, i2c, [SIM] I2C bus probe command);

static int sim_sensor(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "list") == 0)
    {
        rt_kprintf("mag_bmm350   baro_bmp581   acce_lsm6dsv   gyro_lsm6dsv\n");
    }
    return 0;
}
MSH_CMD_EXPORT_ALIAS(sim_sensor, sensor, [SIM] RT-Thread sensor framework command);

static int sim_pwm(int argc, char **argv)
{
    return cmd_haptics_pwm(argc, argv);
}
MSH_CMD_EXPORT_ALIAS(sim_pwm, pwm, [SIM] PWM test command);

static void sim_pipe_stdin_entry(void *parameter)
{
    (void)parameter;
    char line[256];

    while (fgets(line, sizeof(line), stdin) != NULL)
    {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n'))
        {
            line[--len] = '\0';
        }

        if (len > 0)
        {
            rt_kprintf("%s\n", line);
            msh_exec(line, len);
        }

        rt_kprintf("msh />");
        fflush(stdout);
    }
}

#endif

int main(void)
{
    drv_74hc595_init();
    drv_haptics_init();
    drv_gnss_init();
    drv_buttons_init();
    drv_sensors_init();

#if defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32)
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stdin, NULL, _IONBF, 0);

    rt_thread_t tid = rt_thread_create("sim_in",
                                       sim_pipe_stdin_entry,
                                       RT_NULL,
                                       4096,
                                       20,
                                       10);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }
#endif

    /* Open the audio devices on the first speaker command, as in the isolated build. */
    speaker_ready();
#ifdef BSP_USING_BOARD_SF32LB52_CUSTOM
    rt_kprintf("Use mic_test for a three-second voice recording and replay.\n");
#endif
    rt_kprintf("SF32LB525_UC6 Ready.\n");

#if defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32)
    sim_ui_start();
    sim_ui_loop();
#endif

    return 0;
}
#endif /* isolated diagnostic or full application */
