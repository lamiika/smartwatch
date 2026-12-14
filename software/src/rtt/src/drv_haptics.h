#ifndef DRV_HAPTICS_H
#define DRV_HAPTICS_H

#include <rtthread.h>
#include <stdint.h>

/* DRV8601DRBR LRA Haptics Constants (Board Rev SF32LB525_UC6) */
#define HAPTICS_PWM_DEV_NAME       "pwm2"
#define HAPTICS_PWM_CHANNEL        2       /* PAD_PA20 -> GPTIM1_CH2 */
#define HAPTICS_PWM_PERIOD_NS      4166U   /* ~240 kHz carrier */
#define HAPTICS_MAX_DUTY_PERCENT   90U     /* Hard 0.90 safety limit */

rt_err_t drv_haptics_init(void);
rt_err_t drv_haptics_set_raw(uint32_t period_ns, uint32_t pulse_ns);
rt_err_t drv_haptics_set_intensity(uint8_t duty_percent);
rt_err_t drv_haptics_enable(void);
rt_err_t drv_haptics_disable(void);
rt_err_t drv_haptics_pulse_ms(uint8_t duty_percent, uint32_t duration_ms);

#endif /* DRV_HAPTICS_H */

