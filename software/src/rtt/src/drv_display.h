#ifndef DRV_DISPLAY_H
#define DRV_DISPLAY_H

#include <rtthread.h>
#include <stdint.h>

/* Display & Touch Pins / Device Names (Board Rev SF32LB525_UC6) */
#define DISPLAY_LCD_DEV_NAME     "lcd"
#define DISPLAY_PIN_RESET        0    /* PA0: CO5300 Reset */
#define DISPLAY_PIN_VCI_EN       1    /* PA1: CO5300 VCI Enable */
#define DISPLAY_PIN_LOAD_SW      9    /* PA9: Shared Display & Touch Load Switch */
#define TOUCH_I2C_BUS_NAME       "i2c2"
#define TOUCH_CST820_ADDR        0x15U

rt_err_t  drv_display_init(void);
rt_err_t  drv_display_fill_color_bars(void);
rt_bool_t drv_display_is_ready(void);

#endif /* DRV_DISPLAY_H */
