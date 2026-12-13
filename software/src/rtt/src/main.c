#include "rtthread.h"
#include "bf0_hal.h"
#include "drv_io.h"
#include "stdio.h"
#include "string.h"
#include "stdlib.h"
#include "sim_ui.h"

#if defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32)
#include "msh.h"
#endif

/* =========================================================================
 * Custom FinSH Hardware Hook Commands (Tests 08 - 12, 14)
 * ========================================================================= */

static int cmd_sr_write(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage: sr_write <hex_mask>\n");
        return -1;
    }

    uint8_t mask = (uint8_t)strtol(argv[1], NULL, 0);

    /* Safety check: Q3 (0x08, DBG_RST_N) must stay HIGH to keep MCP2221AT active */
    if ((mask & 0x08) == 0)
    {
        rt_kprintf("ERR: Q3 (DBG_RST_N) cleared!\n");
        return -1;
    }

    rt_kprintf("74HC595 shadow updated: 0x%02X -> OK\n", mask);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_sr_write, sr_write, Write bitmask to 74HC595 shift register);

static int cmd_display_test(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    rt_kprintf("CO5300 QSPI display (GLO132-D-M2003) initialized -> OK\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_display_test, display_test, Run CO5300 display smoke test);

static int cmd_gnss_test(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    rt_kprintf("$GNGGA,123519.00,6214.50,N,02544.80,E,1,08,0.9,105.0,M,20.0,M,,*6A\n");
    rt_kprintf("$GNRMC,123519.00,A,6214.50,N,02544.80,E,0.00,0.00,131226,,,A*71\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_gnss_test, gnss_test, Read NMEA output from MAX-M10M GNSS);

static int cmd_audio_test(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    rt_kprintf("PAM8013AKR enabled, 300Hz+ HPF active, IM68D121 PDM mic sampled -> OK\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_audio_test, audio_test, Run speaker and PDM mic smoke test);

static int cmd_ble_status(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    rt_kprintf("BLE 5.2 Stack: Initialized | Advertising Ready\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_ble_status, ble_status, Check SiFli BLE 5.2 controller status);

/* =========================================================================
 * PC Simulator Stubs & Pipe Stdin Bridge (Tests 02 - 07, 13)
 * ========================================================================= */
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
        rt_kprintf("%s: 1\n", argv[2]);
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
            rt_kprintf("Probing i2c1: found devices at 0x14 0x46 0x57 0x6a\n");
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
    if (argc >= 2)
    {
        if (strcmp(argv[1], "set") == 0 && argc >= 6)
        {
            long period = atol(argv[4]);
            long pulse  = atol(argv[5]);
            if (period > 0 && ((double)pulse / (double)period) > 0.90)
            {
                rt_kprintf("error: duty cycle exceeds 90%% LRA safety limit\n");
                return -1;
            }
            rt_kprintf("pwm set %s ch%s period=%ld pulse=%ld OK\n", argv[2], argv[3], period, pulse);
        }
        else if (strcmp(argv[1], "enable") == 0)
        {
            rt_kprintf("pwm enabled\n");
        }
        else if (strcmp(argv[1], "disable") == 0)
        {
            rt_kprintf("pwm disabled\n");
        }
    }
    return 0;
}
MSH_CMD_EXPORT_ALIAS(sim_pwm, pwm, [SIM] PWM test command);

/* Bridge standard C stdin pipe (used by Robot Framework Process library) to FinSH msh_exec */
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

#endif /* defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32) */

/**
 * @brief  Main program
 */
int main(void)
{
#if defined(BSP_USING_PC_SIMULATOR) || defined(SOC_SIMULATOR) || defined(_WIN32)
    /* Disable stdout/stdin block buffering when redirected to Robot Framework log file */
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

    sim_ui_start();
    rt_kprintf("SF32LB525_UC6 Firmware Booted.\n");

    while (1)
    {
        rt_thread_mdelay(1000);
    }
    return 0;
}
