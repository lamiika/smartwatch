#include "drv_sensors.h"
#include "drv_74hc595.h"
#include <rtdevice.h>

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
static struct rt_i2c_bus_device *sensor_i2c_bus = RT_NULL;

#ifdef RT_USING_SENSOR
static struct rt_sensor_device dev_bmm350_mag;
static struct rt_sensor_device dev_bmp581_baro;
static struct rt_sensor_device dev_lsm6dsv_acce;
static struct rt_sensor_device dev_lsm6dsv_gyro;

static rt_size_t dummy_sensor_fetch_data(struct rt_sensor_device *sensor, void *buf, rt_size_t len)
{
    (void)sensor;
    (void)buf;
    (void)len;
    return 0;
}

static rt_err_t dummy_sensor_control(struct rt_sensor_device *sensor, int cmd, void *args)
{
    (void)sensor;
    (void)cmd;
    (void)args;
    return RT_EOK;
}

static struct rt_sensor_ops sensor_ops =
{
    dummy_sensor_fetch_data,
    dummy_sensor_control
};

static void sensor_register_stub(struct rt_sensor_device *dev,
                                 const char *name,
                                 rt_uint8_t type,
                                 rt_uint8_t vendor,
                                 rt_int32_t range_max,
                                 rt_int32_t range_min,
                                 rt_uint32_t period_min)
{
    rt_memset(dev, 0, sizeof(struct rt_sensor_device));
    dev->info.type       = type;
    dev->info.vendor     = vendor;
    dev->info.model      = name;
    dev->info.unit       = RT_SENSOR_UNIT_NONE;
    dev->info.intf_type  = RT_SENSOR_INTF_I2C;
    dev->info.range_max  = range_max;
    dev->info.range_min  = range_min;
    dev->info.period_min = period_min;
    dev->ops             = &sensor_ops;

    rt_hw_sensor_register(dev, name, RT_DEVICE_FLAG_RDONLY, RT_NULL);
}
#endif /* RT_USING_SENSOR */

static rt_err_t sensor_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *val)
{
    struct rt_i2c_msg msgs[2];

    msgs[0].addr  = addr;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].buf   = &reg;
    msgs[0].len   = 1;

    msgs[1].addr  = addr;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].buf   = val;
    msgs[1].len   = 1;

    if (rt_i2c_transfer(sensor_i2c_bus, msgs, 2) == 2)
    {
        return RT_EOK;
    }
    return -RT_ERROR;
}
#endif

static uint8_t detected_mask = 0;
static rt_bool_t sensors_initialized = RT_FALSE;

rt_err_t drv_sensors_init(void)
{
    if (sensors_initialized)
    {
        return RT_EOK;
    }

    /* Enable SR_Q1 (LOAD_I2C_S) so I2C1 pull-up resistors are powered before probing */
    drv_74hc595_set_bits(SR_BIT_Q1_LOAD_I2C_S);
    rt_thread_mdelay(10);

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
    sensor_i2c_bus = (struct rt_i2c_bus_device *)rt_device_find(SENSORS_I2C_BUS_NAME);
    if (sensor_i2c_bus == RT_NULL)
    {
        rt_kprintf("ERR: %s bus not found!\n", SENSORS_I2C_BUS_NAME);
        return -RT_ERROR;
    }

    uint8_t chip_id = 0;
    detected_mask = 0;

    if (sensor_i2c_read_reg(SENSORS_ADDR_BMM350, 0x00, &chip_id) == RT_EOK)
    {
        detected_mask |= SENSOR_FOUND_BMM350;
    }
    if (sensor_i2c_read_reg(SENSORS_ADDR_BMP581, 0x01, &chip_id) == RT_EOK)
    {
        detected_mask |= SENSOR_FOUND_BMP581;
    }
    if (sensor_i2c_read_reg(SENSORS_ADDR_LSM6DSV, 0x0F, &chip_id) == RT_EOK)
    {
        detected_mask |= SENSOR_FOUND_LSM6DSV;
    }

#ifdef RT_USING_SENSOR
    sensor_register_stub(&dev_bmm350_mag,   "bmm350",  RT_SENSOR_CLASS_MAG,  RT_SENSOR_VENDOR_BOSCH,  2000, -2000, 10);
    sensor_register_stub(&dev_bmp581_baro,  "bmp581",  RT_SENSOR_CLASS_BARO, RT_SENSOR_VENDOR_BOSCH,  125000, 30000, 10);
    sensor_register_stub(&dev_lsm6dsv_acce, "lsm6dsv", RT_SENSOR_CLASS_ACCE, RT_SENSOR_VENDOR_STM,    16000, -16000, 5);
    sensor_register_stub(&dev_lsm6dsv_gyro, "lsm6dsv", RT_SENSOR_CLASS_GYRO, RT_SENSOR_VENDOR_STM,    2000000, -2000000, 5);
#endif
#else
    detected_mask = SENSOR_FOUND_BMM350 |
                    SENSOR_FOUND_BMP581 |
                    SENSOR_FOUND_LSM6DSV;
#endif

    sensors_initialized = RT_TRUE;
    return RT_EOK;
}

uint8_t drv_sensors_get_detected_mask(void)
{
    if (!sensors_initialized)
    {
        drv_sensors_init();
    }
    return detected_mask;
}

static int cmd_sensors_status(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    /* Force fresh probe if not yet initialized */
    uint8_t mask = drv_sensors_get_detected_mask();

    rt_kprintf("I2C1 Sensors (SR_Q1=1):\n");
    rt_kprintf("  BMM350  (0x14): %s\n", (mask & SENSOR_FOUND_BMM350)  ? "FOUND" : "MISSING");
    rt_kprintf("  BMP581  (0x46): %s\n", (mask & SENSOR_FOUND_BMP581)  ? "FOUND" : "MISSING");
    rt_kprintf("  LSM6DSV (0x6A): %s\n", (mask & SENSOR_FOUND_LSM6DSV) ? "FOUND" : "MISSING");

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_sensors_status, sensors_status, Probe and display status of I2C1 sensors);

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
static int cmd_i2c_scan(int argc, char **argv)
{
    const char *bus_name = (argc >= 2) ? argv[1] : SENSORS_I2C_BUS_NAME;
    struct rt_i2c_bus_device *bus = (struct rt_i2c_bus_device *)rt_device_find(bus_name);

    if (bus == RT_NULL)
    {
        rt_kprintf("ERR: bus %s not found\n", bus_name);
        return -1;
    }

    if (rt_strcmp(bus_name, SENSORS_I2C_BUS_NAME) == 0)
    {
        drv_74hc595_set_bits(SR_BIT_Q1_LOAD_I2C_S);
        rt_thread_mdelay(10);
    }

    rt_kprintf("Scanning %s:", bus_name);
    int found = 0;
    for (uint8_t addr = 0x08; addr <= 0x77; addr++)
    {
        uint8_t dummy = 0;
        struct rt_i2c_msg msg;
        msg.addr  = addr;
        msg.flags = RT_I2C_RD;
        msg.buf   = &dummy;
        msg.len   = 1;

        if (rt_i2c_transfer(bus, &msg, 1) == 1)
        {
            rt_kprintf(" 0x%02X", addr);
            found++;
        }
    }

    if (found == 0)
    {
        rt_kprintf(" (none)");
    }
    rt_kprintf("\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_i2c_scan, i2c_scan, Scan 7-bit I2C addresses on i2c1 or i2c2);
#endif
