#ifndef DRV_74HC595_H
#define DRV_74HC595_H

#include <rtthread.h>
#include <stdint.h>

/* 74HC595 Output Bit Masks (Board Rev SF32LB525_UC6) */
#define SR_BIT_Q1_LOAD_I2C_S   (1U << 1)
#define SR_BIT_Q2_SD_SPEAKER   (1U << 2)
#define SR_BIT_Q3_DBG_RST_N    (1U << 3)
#define SR_BIT_Q4_LRA_EN       (1U << 4)
#define SR_BIT_Q5_LOAD_GNSS    (1U << 5)
#define SR_BIT_Q6_GNSS_EXTINT  (1U << 6)
#define SR_BIT_Q7_GNSS_RESET   (1U << 7)

#define SR_BOOT_DEFAULT_MASK   (SR_BIT_Q3_DBG_RST_N) /* 0b00001000 = 0x08 */

rt_err_t drv_74hc595_init(void);
rt_err_t drv_74hc595_write(uint8_t mask);
rt_err_t drv_74hc595_set_bits(uint8_t set_mask);
rt_err_t drv_74hc595_clear_bits(uint8_t clear_mask);
uint8_t  drv_74hc595_get_shadow(void);

#endif /* DRV_74HC595_H */
