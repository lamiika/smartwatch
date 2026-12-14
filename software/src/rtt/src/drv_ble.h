#ifndef DRV_BLE_H
#define DRV_BLE_H

#include <rtthread.h>
#include <stdint.h>

rt_err_t  drv_ble_init(void);
rt_bool_t drv_ble_is_ready(void);

#endif /* DRV_BLE_H */

