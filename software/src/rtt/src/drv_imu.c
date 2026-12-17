#include "drv_sensors.h"

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
#include <rtdevice.h>
#include <string.h>
#include "imu_board_calibration.h"

// lsm6dsv.pdf §§9.13–9.22 pp. 61–69 and STATUS_REG/output registers pp. 74–78.
enum {
    WHO_AM_I = 0x0f, CTRL1 = 0x10, CTRL2 = 0x11, CTRL3 = 0x12,
    CTRL6 = 0x15, CTRL7 = 0x16, CTRL8 = 0x17, CTRL9 = 0x18,
    STATUS_REG = 0x1e, OUTX_L_G = 0x22,
};
#define LSM6DSV_ID          0x70U
#define IMU_REG_ADDR_BITS   8U
#define BDU_AND_IF_INC      0x44U
#define GYRO_250_DPS        0x01U
#define ACCEL_2_G           0x00U
#define FILTERS_DISABLED    0x00U
#define POWER_DOWN          0x00U
#define HIGH_PERF_60_HZ     0x05U
#define BOTH_DATA_READY     0x03U
#define SAMPLE_BYTES        12U

// DM00945663.pdf (AN5922) tables 19, 23, 24 and §5.7, pp. 27, 33, 62.
#define LSM6DSV_BOOT_MS     30
#define POWER_DOWN_MS       5
#define GYRO_START_MS       70
#define DISCARD_SAMPLES     3
#define READY_TIMEOUT_MS    100
#define POLL_MS             2
#define STREAM_PERIOD_MS    100
#define STREAM_LIMIT        100U

struct imu_sample {
    int accel_mg[3];
    int gyro_mdps[3];
};

enum sample_output { OUTPUT_CORRECTED, OUTPUT_RAW, OUTPUT_BOTH };

static rt_err_t read_regs(struct rt_i2c_bus_device *bus, uint8_t reg, uint8_t *data, size_t count)
{
    // SiFli shifts the 7-bit address and bounds each transfer in the BSP.
    return rt_i2c_mem_read(bus, SENSORS_ADDR_LSM6DSV, reg, IMU_REG_ADDR_BITS,
                           data, count) == count ? RT_EOK : -RT_EIO;
}

static rt_err_t probe(struct rt_i2c_bus_device *bus, uint8_t *id)
{
    if (bus == RT_NULL)
        return -RT_ENOSYS;

    // JP7 bypasses the pull-up switch. No shift-register writes are needed.
    rt_tick_t ready = rt_tick_from_millisecond(LSM6DSV_BOOT_MS);
    rt_tick_t now = rt_tick_get();
    if (now < ready)
        rt_thread_delay(ready - now);

    if (read_regs(bus, WHO_AM_I, id, 1) != RT_EOK)
        return -RT_EIO;
    return *id == LSM6DSV_ID ? RT_EOK : -RT_ERROR;
}

rt_err_t drv_imu_probe(uint8_t *id)
{
    if (id == RT_NULL)
        return -RT_EINVAL;
    return probe(rt_i2c_bus_device_find(SENSORS_I2C_BUS_NAME), id);
}

static rt_err_t set_reg(struct rt_i2c_bus_device *bus, uint8_t reg, uint8_t value)
{
    uint8_t actual;
    if (rt_i2c_mem_write(bus, SENSORS_ADDR_LSM6DSV, reg, IMU_REG_ADDR_BITS, &value, 1) != 1 ||
        read_regs(bus, reg, &actual, 1) != RT_EOK)
        return -RT_EIO;
    return actual == value ? RT_EOK : -RT_ERROR;
}

static rt_err_t power_down(struct rt_i2c_bus_device *bus)
{
    // Always attempt both channels, even if the first write or readback failed.
    rt_err_t accel = set_reg(bus, CTRL1, POWER_DOWN);
    rt_err_t gyro = set_reg(bus, CTRL2, POWER_DOWN);
    rt_thread_delay(rt_tick_from_millisecond(POWER_DOWN_MS));
    return accel != RT_EOK ? accel : gyro;
}

static rt_err_t configure(struct rt_i2c_bus_device *bus, uint8_t *reg)
{
    static const struct { uint8_t reg, value; } settings[] = {
        {CTRL3, BDU_AND_IF_INC}, {CTRL6, GYRO_250_DPS}, {CTRL7, FILTERS_DISABLED},
        {CTRL8, ACCEL_2_G}, {CTRL9, FILTERS_DISABLED},
        {CTRL1, HIGH_PERF_60_HZ}, {CTRL2, HIGH_PERF_60_HZ},
    };
    for (size_t i = 0; i < sizeof(settings) / sizeof(settings[0]); ++i)
    {
        *reg = settings[i].reg;
        rt_err_t rc = set_reg(bus, *reg, settings[i].value);
        if (rc != RT_EOK)
            return rc;
    }
    return RT_EOK;
}

// DM00945663.pdf §§4.2–4.5 pp. 37–40. BDU protects each low/high pair.
// Wait for both channels before a single burst through OUTZ_H_A (0x2d).
static rt_err_t read_fresh(struct rt_i2c_bus_device *bus, uint8_t *data)
{
    rt_tick_t start = rt_tick_get();
    rt_tick_t timeout = rt_tick_from_millisecond(READY_TIMEOUT_MS);
    while (rt_tick_get() - start < timeout)
    {
        uint8_t status;
        if (read_regs(bus, STATUS_REG, &status, 1) != RT_EOK)
            return -RT_EIO;
        if ((status & BOTH_DATA_READY) == BOTH_DATA_READY)
            return read_regs(bus, OUTX_L_G, data, SAMPLE_BYTES);
        rt_thread_delay(rt_tick_from_millisecond(POLL_MS));
    }
    return -RT_ETIMEOUT;
}

static rt_err_t warm_up(struct rt_i2c_bus_device *bus)
{
    uint8_t discard[SAMPLE_BYTES];
    rt_thread_delay(rt_tick_from_millisecond(GYRO_START_MS));
    // Drain any pending outputs before counting the three new conversions.
    rt_err_t rc = read_regs(bus, OUTX_L_G, discard, sizeof(discard));
    for (int i = 0; i < DISCARD_SAMPLES && rc == RT_EOK; ++i)
        rc = read_fresh(bus, discard);
    return rc;
}

// lsm6dsv.pdf p. 11. Signed little-endian values, rounded to the nearest
// mg (0.061 mg/LSB) or mdps (8.75 mdps/LSB), including negative half steps.
static int scale(const uint8_t *pair, int numerator, int denominator)
{
    int32_t raw = pair[0] | ((uint32_t)pair[1] << 8);
    if (raw >= 32768)
        raw -= 65536;
    return (raw * numerator + (raw < 0 ? -denominator / 2 : denominator / 2)) / denominator;
}

static rt_err_t read_sample(struct rt_i2c_bus_device *bus, struct imu_sample *sample)
{
    uint8_t data[SAMPLE_BYTES];
    rt_err_t rc = read_fresh(bus, data);
    if (rc != RT_EOK)
        return rc;
    for (int axis = 0; axis < 3; ++axis)
    {
        sample->gyro_mdps[axis] = scale(data + 2 * axis, 35, 4);
        sample->accel_mg[axis] = scale(data + 6 + 2 * axis, 61, 1000);
    }
    return RT_EOK;
}

static int round_calibrated(int64_t scaled)
{
    int64_t half = IMU_CAL_SCALE / 2;
    return (int)((scaled + (scaled < 0 ? -half : half)) / IMU_CAL_SCALE);
}

static void apply_calibration(struct imu_sample *sample)
{
    // The six-position fit used integer mg and mdps from read_sample().
    // Keep the LSM6DSV offset registers disabled (AN5922 §4.6 p. 41).
    for (int axis = 0; axis < 3; ++axis)
    {
        sample->accel_mg[axis] = round_calibrated(
            sample->accel_mg[axis] * imu_accel_gain[axis] + imu_accel_intercept_mg[axis]);
        sample->gyro_mdps[axis] = round_calibrated(
            sample->gyro_mdps[axis] * IMU_CAL_SCALE - imu_gyro_bias_mdps[axis]);
    }
}

static void print_sample(const char *label, unsigned ms, const struct imu_sample *sample)
{
    rt_kprintf("%s t_ms=%u ax_mg=%d ay_mg=%d az_mg=%d gx_mdps=%d gy_mdps=%d gz_mdps=%d\n",
               label, ms, sample->accel_mg[0], sample->accel_mg[1], sample->accel_mg[2],
               sample->gyro_mdps[0], sample->gyro_mdps[1], sample->gyro_mdps[2]);
}

static rt_err_t print_samples(struct rt_i2c_bus_device *bus, unsigned count, enum sample_output output)
{
    uint8_t reg = 0;
    rt_err_t rc = power_down(bus);
    if (rc != RT_EOK)
        rt_kprintf("IMU ERROR initial power-down failed\n");
    else if ((rc = configure(bus, &reg)) != RT_EOK)
        rt_kprintf("IMU ERROR configure 0x%02x %s\n", (unsigned)reg,
                   rc == -RT_EIO ? "transfer failed" : "readback mismatch");
    else if ((rc = warm_up(bus)) != RT_EOK)
        rt_kprintf("IMU ERROR warm-up %s\n", rc == -RT_ETIMEOUT ? "timeout" : "transfer failed");

    rt_tick_t first = 0;
    for (unsigned i = 0; rc == RT_EOK && i < count; ++i)
    {
        // Absolute cadence avoids accumulating the paced UART write time.
        if (i != 0)
        {
            rt_tick_t elapsed = rt_tick_get() - first;
            rt_tick_t target = i * rt_tick_from_millisecond(STREAM_PERIOD_MS);
            if (elapsed < target)
                rt_thread_delay(target - elapsed);
        }
        struct imu_sample sample;
        rc = read_sample(bus, &sample);
        if (rc != RT_EOK)
        {
            rt_kprintf("IMU ERROR sample %u %s\n", i + 1,
                       rc == -RT_ETIMEOUT ? "timeout" : "transfer failed");
            break;
        }
        rt_tick_t now = rt_tick_get();
        if (i == 0)
            first = now;
        unsigned ms = (unsigned)((uint64_t)now * 1000 / RT_TICK_PER_SECOND);
        if (output != OUTPUT_CORRECTED)
            print_sample("IMU RAW", ms, &sample);
        if (output != OUTPUT_RAW)
        {
            apply_calibration(&sample);
            print_sample("IMU", ms, &sample);
        }
    }
    rt_err_t stop = power_down(bus);
    if (stop != RT_EOK)
        rt_kprintf("IMU ERROR final power-down failed\n");
    return rc != RT_EOK ? rc : stop;
}

static unsigned stream_count(const char *arg)
{
    unsigned count = 0;
    while (*arg)
    {
        if (*arg < '0' || *arg > '9')
            return 0;
        count = count * 10U + (unsigned)(*arg++ - '0');
        if (count > STREAM_LIMIT)
            return 0;
    }
    return count;
}

static int cmd_imu(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "cal") == 0)
    {
        rt_kprintf("IMU calibration=%s default=corrected\n", IMU_CALIBRATION_ID);
        return RT_EOK;
    }

    unsigned count = 0;
    enum sample_output output = OUTPUT_CORRECTED;
    if (argc == 2 && strcmp(argv[1], "read") == 0)
        count = 1;
    else if (argc == 3 && strcmp(argv[1], "read") == 0 &&
             (strcmp(argv[2], "raw") == 0 || strcmp(argv[2], "both") == 0))
    {
        count = 1;
        output = strcmp(argv[2], "both") == 0 ? OUTPUT_BOTH : OUTPUT_RAW;
    }
    else if ((argc == 3 || (argc == 4 && strcmp(argv[3], "raw") == 0)) &&
             strcmp(argv[1], "stream") == 0)
    {
        count = stream_count(argv[2]);
        if (argc == 4)
            output = OUTPUT_RAW;
    }
    if (count == 0 && !(argc == 2 && strcmp(argv[1], "probe") == 0))
    {
        rt_kprintf("Usage: imu probe | imu cal | imu read [raw|both] | imu stream <1-100> [raw]\n");
        return -RT_EINVAL;
    }

    struct rt_i2c_bus_device *bus = rt_i2c_bus_device_find(SENSORS_I2C_BUS_NAME);
    uint8_t id = 0;
    rt_err_t rc = probe(bus, &id);
    if (rc == -RT_ENOSYS)
        rt_kprintf("IMU ERROR %s bus not found\n", SENSORS_I2C_BUS_NAME);
    else if (rc == -RT_EIO)
        rt_kprintf("IMU ERROR %s 0x%02x WHO_AM_I read failed\n",
                   SENSORS_I2C_BUS_NAME, SENSORS_ADDR_LSM6DSV);
    else if (rc != RT_EOK)
        rt_kprintf("IMU ERROR %s 0x%02x WHO_AM_I=0x%02x expected=0x%02x\n",
                   SENSORS_I2C_BUS_NAME, SENSORS_ADDR_LSM6DSV, (unsigned)id, LSM6DSV_ID);
    else if (count)
        return print_samples(bus, count, output);
    else
        rt_kprintf("IMU OK %s 0x%02x WHO_AM_I=0x%02x\n",
                   SENSORS_I2C_BUS_NAME, SENSORS_ADDR_LSM6DSV, (unsigned)id);
    return rc;
}
MSH_CMD_EXPORT_ALIAS(cmd_imu, imu, LSM6DSV probe | cal | read [raw|both] | stream <1-100> [raw]);
#endif
