#ifndef DRV_BUTTONS_H
#define DRV_BUTTONS_H

#include <rtthread.h>
#include <stdint.h>

/* Physical Button Pin Assignments (Board Rev SF32LB525_UC6) */
#define BTN_PIN_SW1   34U  /* PA34: active-high (PIN_PULLDOWN in bsp_pinmux.c) */
#define BTN_PIN_SW2   35U  /* PA35: active-low  (PIN_PULLUP in bsp_pinmux.c)   */
#define BTN_PIN_SW3   36U  /* PA36: active-low  (PIN_PULLUP in bsp_pinmux.c)   */
#define BTN_PIN_SW4   37U  /* PA37: active-low  (PIN_PULLUP in bsp_pinmux.c)   */
#define BTN_PIN_SW5   38U  /* PA38: active-low  (PIN_PULLUP in bsp_pinmux.c)   */

typedef enum
{
    BTN_SW1 = 0,
    BTN_SW2 = 1,
    BTN_SW3 = 2,
    BTN_SW4 = 3,
    BTN_SW5 = 4,
    BTN_COUNT = 5
} drv_button_id_t;

rt_err_t  drv_buttons_init(void);
int       drv_buttons_read_raw_pin(uint8_t pin);
rt_bool_t drv_buttons_is_pressed(drv_button_id_t id);
uint8_t   drv_buttons_get_pressed_mask(void);

#endif /* DRV_BUTTONS_H */

