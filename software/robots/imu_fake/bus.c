/* Simulated LSM6DSV for Robot. Exercise the real FinSH command and record
 * every operation. No GPIO or shift-register functions are linked. */
#include "rtdevice.h"
#include "rtthread.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

extern int imu(int argc, char **argv);
static struct rt_i2c_bus_device device;
static const char *reply, *scenario;
static rt_tick_t now, last_burst;
static unsigned bursts;
static uint8_t regs[256];

static int fault(const char *name)
{
    return strcmp(scenario, name) == 0;
}

rt_tick_t rt_tick_get(void)
{
    return now;
}

void rt_thread_delay(rt_tick_t ticks)
{
    fprintf(stderr, "wait %u\n", ticks);
    now += ticks;
}

int rt_kprintf(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int result = vprintf(format, args);
    va_end(args);
    if (strstr(format, " t_ms=") != NULL)
        now += 18; // Account for paced USB-UART output in cadence tests.
    return result;
}

struct rt_i2c_bus_device *rt_i2c_bus_device_find(const char *name)
{
    fprintf(stderr, "find %s\n", name);
    return strcmp(reply, "missing") == 0 ? NULL : &device;
}

size_t rt_i2c_mem_write(struct rt_i2c_bus_device *bus, uint16_t address,
                        uint16_t reg, uint16_t bits, void *data, size_t count)
{
    uint8_t value = *(uint8_t *)data;
    fprintf(stderr, "write 0x%02x 0x%02x %u %zu 0x%02x\n", address, reg, bits, count, value);
    if (bus != &device || address != 0x6a || bits != 8 || count != 1 || reg >= sizeof(regs))
        return 0;
    if ((reg == 0x15 && fault("write")) ||
        (reg == 0x10 && value == 0 && bursts && fault("shutdown")))
        return 0;
    regs[reg] = value;
    if (reg == 0x11 && value == 5)
        bursts = 0;
    return count;
}

size_t rt_i2c_mem_read(struct rt_i2c_bus_device *bus, uint16_t address,
                       uint16_t reg, uint16_t bits, void *data, size_t count)
{
    static const uint8_t sample[] = {
        0xfc, 0xff, 0x00, 0x00, 0x04, 0x00, 0xe8, 0x03, 0x18, 0xfc, 0x80, 0x3e
    };
    static const uint8_t bounds[] = {
        0x00, 0x80, 0xff, 0x7f, 0xfe, 0xff, 0x00, 0x80, 0xff, 0x7f, 0x0c, 0xfe
    };
    fprintf(stderr, "read 0x%02x 0x%02x %u %zu\n", address, reg, bits, count);
    if (bus != &device || address != 0x6a || bits != 8 || reg >= sizeof(regs))
        return 0;
    if (reg == 0x22)
    {
        if (count != sizeof(sample) || regs[0x10] != 5 || regs[0x11] != 5 ||
            (bursts && now - last_burst < 16))
            return 0;
        last_burst = now;
        ++bursts;
        if (bursts <= 4) // Pending data, then three unsettled conversions.
            memset(data, 0xa5, count);
        else if (fault("replay"))
            return fread(data, 1, count, stdin);
        else
            memcpy(data, fault("bounds") ? bounds : sample, count);
        return (bursts == 6 && fault("short_burst")) ? count - 1 : count;
    }
    if (count != 1 || strcmp(reply, "short") == 0)
        return 0;
    uint8_t *value = data;
    if (reg == 0x0f)
        *value = (uint8_t)strtoul(reply, NULL, 0);
    else if (reg == 0x1e)
    {
        if (fault("status"))
            return 0;
        // A single ready flag must never be accepted as a six-axis sample.
        *value = now - last_burst >= 16 ? 3 : 1;
        if (fault("accel_only"))
            *value = 1;
        if (bursts >= 5 && fault("gyro_only"))
            *value = 2;
    }
    else
    {
        if (reg == 0x15 && fault("readback"))
            return 0;
        *value = regs[reg];
        if (reg == 0x15 && fault("mismatch"))
            *value ^= 1;
    }
    return count;
}

int main(int argc, char **argv)
{
    // Each comma-separated reply drives another invocation in the same process.
    int result = 0;
    char *responses = getenv("IMU_REPLIES");
    const char *uptime = getenv("IMU_UPTIME_MS");
    scenario = getenv("IMU_SCENARIO");
    if (!responses || !uptime || !scenario)
        return 2;
    now = (rt_tick_t)strtoul(uptime, NULL, 10);
    for (reply = strtok(responses, ","); reply; reply = strtok(NULL, ","))
        result = imu(argc, argv);
    return result != 0;
}
