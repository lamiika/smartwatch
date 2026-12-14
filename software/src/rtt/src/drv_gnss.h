#ifndef DRV_GNSS_H
#define DRV_GNSS_H

#include <rtthread.h>
#include <stdint.h>
#include <stddef.h>

/* u-blox MAX-M10M-20B GNSS Constants (Board Rev SF32LB525_UC6) */
#define GNSS_UART_DEV_NAME    "uart2"
#define GNSS_UART_BAUDRATE    9600U
#define GNSS_BOOT_DELAY_MS    250U

rt_err_t drv_gnss_init(void);
rt_err_t drv_gnss_power_on(void);
rt_err_t drv_gnss_power_off(void);
rt_bool_t drv_gnss_is_powered(void);
rt_size_t drv_gnss_read_nmea_line(char *buf, size_t buf_size, rt_int32_t timeout_ms);

#endif /* DRV_GNSS_H */

