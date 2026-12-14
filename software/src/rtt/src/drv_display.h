#ifndef DRV_DISPLAY_H
#define DRV_DISPLAY_H

#include <rtthread.h>
#include <stdint.h>

/* GLO132-D-M2003 / CO5300 QSPI Display Constants (Board Rev SF32LB525_UC6) */
#define DISPLAY_WIDTH          466U
#define DISPLAY_HEIGHT         466U
#define DISPLAY_PIN_RESET      0U   /* PA0: CO5300 active-low reset */
#define DISPLAY_PIN_VCI_EN     1U   /* PA1: Display VCI power enable */
#define DISPLAY_PIN_LOAD_SW    9U   /* PA9: Display & Touch load switch */
#define DISPLAY_LCD_DEV_NAME   "lcd"

rt_err_t  drv_display_init(void);
rt_err_t  drv_display_set_brightness(uint8_t level);
rt_err_t  drv_display_sleep(rt_bool_t sleep_en);
rt_bool_t drv_display_is_ready(void);

#endif /* DRV_DISPLAY_H */

