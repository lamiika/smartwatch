#ifndef DRV_SENSORS_H
#define DRV_SENSORS_H

#include <rtthread.h>
#include <stdint.h>

/* Sensor I2C Bus & 7-bit Slave Addresses (Board Rev SF32LB525_UC6) */
/* Note: MAX30101EFD+T (0x57) is excluded from firmware per board specification */
#define SENSORS_I2C_BUS_NAME     "i2c1"   /* PA29 (SCL) / PA30 (SDA) */
#define SENSORS_ADDR_BMM350      0x14U
#define SENSORS_ADDR_BMP581      0x46U
#define SENSORS_ADDR_LSM6DSV     0x6AU

/* Presence bitmask returned by drv_sensors_get_detected_mask() */
#define SENSOR_FOUND_BMM350      (1U << 0)
#define SENSOR_FOUND_BMP581      (1U << 1)
#define SENSOR_FOUND_LSM6DSV     (1U << 2)

rt_err_t drv_sensors_init(void);
uint8_t  drv_sensors_get_detected_mask(void);
rt_err_t drv_imu_probe(uint8_t *id);

#endif /* DRV_SENSORS_H */
