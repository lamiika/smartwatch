/**
  ******************************************************************************
  * @file   bsp_lcd_tp.c
  * @author Sifli software development team
  ******************************************************************************
*/
/**
 * @attention
 * Copyright (c) 2019 - 2022,  Sifli Technology
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form, except as embedded into a Sifli integrated circuit
 *    in a product or a software update for such product, must reproduce the above
 *    copyright notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of Sifli nor the names of its contributors may be used to endorse
 *    or promote products derived from this software without specific prior written permission.
 *
 * 4. This software, with or without modification, must only be used with a
 *    Sifli integrated circuit.
 *
 * 5. Any software provided in binary form under this license must not be reverse
 *    engineered, decompiled, modified and/or disassembled.
 *
 * THIS SOFTWARE IS PROVIDED BY SIFLI TECHNOLOGY "AS IS" AND ANY EXPRESS
 * OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY, NONINFRINGEMENT, AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL SIFLI TECHNOLOGY OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#include "bsp_board.h"
#ifdef APP_CO5300_DISPLAY_TEST
#include <rthw.h>
#include <rtthread.h>
#endif


#ifdef BSP_USING_LCD
#define LCD_VCI_EN_PIN          (1)         // GPIO_A01 (CO5300 VCI Enable)
#define TP_RESET_PIN            (44)        // GPIO_A44 (CST820 Reset)


/*************************** LCD (CO5300) ***********************************/
extern void BSP_PIN_LCD(void);

#ifdef APP_CO5300_DISPLAY_TEST
// CO5300.pdf §5.6.2 p. 100 and §6.6 p. 116.
#define LCD_VCI_SETTLE_MS       10
#define LCD_RESET_RECOVERY_MS   120

static volatile bool lcd_blanked = true;

void BSP_LCD_Blank(void)
{
    rt_base_t level = rt_hw_interrupt_disable();
    lcd_blanked = true;
    HAL_GPIO_WritePin(hwp_gpio1, BSP_LCD_RESET_PIN, GPIO_PIN_RESET);
    rt_hw_interrupt_enable(level);
}
#endif

void BSP_LCD_Reset(uint8_t high1_low0)
{
#ifdef APP_CO5300_DISPLAY_TEST
    rt_base_t level = rt_hw_interrupt_disable();
    bool release_reset = high1_low0 && !lcd_blanked;
    HAL_GPIO_WritePin(hwp_gpio1, BSP_LCD_RESET_PIN, release_reset ? GPIO_PIN_SET : GPIO_PIN_RESET);
    rt_hw_interrupt_enable(level);

    if (release_reset)
    {
        rt_thread_mdelay(LCD_RESET_RECOVERY_MS);
    }
#else
    BSP_GPIO_Set(BSP_LCD_RESET_PIN, high1_low0, 1);
#endif
}

void BSP_LCD_PowerDown(void)
{
#ifdef APP_CO5300_DISPLAY_TEST
    // Hold the panel in reset while its bypassed supply rails stay up.
    BSP_LCD_Blank();
#else
    BSP_GPIO_Set(BSP_LCD_RESET_PIN, 0, 1);
    BSP_GPIO_Set(LCD_VCI_EN_PIN, 0, 1);
#endif
}

void BSP_LCD_PowerUp(void)
{
    // PA9 is bypassed on this board.
    BSP_GPIO_Set(BSP_LCD_RESET_PIN, 0, 1);
#ifdef APP_CO5300_DISPLAY_TEST
    // Only a new test can rearm reset, before its deadline timer starts.
    lcd_blanked = false;
#endif
    BSP_GPIO_Set(LCD_VCI_EN_PIN, 1, 1);
#ifdef APP_CO5300_DISPLAY_TEST
    rt_thread_mdelay(LCD_VCI_SETTLE_MS);
#else
    HAL_Delay_us(500);      // Wait 500us for power rails to stabilize
#endif
    BSP_PIN_LCD();
}


/*************************** Touch (CST820) *********************************/
extern void BSP_PIN_Touch(void);

void BSP_TP_PowerUp(void)
{
    BSP_PIN_Touch();
    BSP_GPIO_Set(TP_RESET_PIN, 1, 1);
}

void BSP_TP_PowerDown(void)
{
    BSP_GPIO_Set(TP_RESET_PIN, 0, 1);
}

void BSP_TP_Reset(uint8_t high1_low0)
{
    BSP_GPIO_Set(TP_RESET_PIN, high1_low0, 1);
}

#endif /* BSP_USING_LCD */


/************************ (C) COPYRIGHT Sifli Technology *******END OF FILE****/
