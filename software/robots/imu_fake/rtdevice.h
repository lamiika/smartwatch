#pragma once
#include <stddef.h>
#include <stdint.h>

struct rt_i2c_bus_device { int unused; };
struct rt_i2c_bus_device *rt_i2c_bus_device_find(const char *name);
size_t rt_i2c_mem_read(struct rt_i2c_bus_device *bus, uint16_t address,
                       uint16_t reg, uint16_t bits, void *data, size_t count);
size_t rt_i2c_mem_write(struct rt_i2c_bus_device *bus, uint16_t address,
                        uint16_t reg, uint16_t bits, void *data, size_t count);
