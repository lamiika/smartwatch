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


#ifdef BSP_USING_LCD
#define LCD_RESET_PIN           (0)         // GPIO_A00 (CO5300 Reset)
#define LCD_VCI_EN_PIN          (1)         // GPIO_A01 (CO5300 VCI Enable)
#define LCD_TP_LOAD_SW_PIN      (9)         // GPIO_A09 (Shared Display & Touch Load Switch)
#define TP_RESET_PIN            (44)        // GPIO_A44 (CST820 Reset)


/*************************** LCD (CO5300) ***********************************/
extern void BSP_PIN_LCD(void);

void BSP_LCD_Reset(uint8_t high1_low0)
{
    BSP_GPIO_Set(LCD_RESET_PIN, high1_low0, 1);
}

void BSP_LCD_PowerDown(void)
{
    BSP_GPIO_Set(LCD_RESET_PIN, 0, 1);
    BSP_GPIO_Set(LCD_VCI_EN_PIN, 0, 1);
    BSP_GPIO_Set(LCD_TP_LOAD_SW_PIN, 0, 1);
}

void BSP_LCD_PowerUp(void)
{
    BSP_GPIO_Set(LCD_TP_LOAD_SW_PIN, 1, 1);
    BSP_GPIO_Set(LCD_VCI_EN_PIN, 1, 1);
    HAL_Delay_us(500);      // Wait 500us for power rails to stabilize
    BSP_PIN_LCD();
}


/*************************** Touch (CST820) *********************************/
extern void BSP_PIN_Touch(void);

void BSP_TP_PowerUp(void)
{
    BSP_GPIO_Set(LCD_TP_LOAD_SW_PIN, 1, 1);
    BSP_PIN_Touch();
    BSP_GPIO_Set(TP_RESET_PIN, 1, 1);
}

void BSP_TP_PowerDown(void)
{
    BSP_GPIO_Set(TP_RESET_PIN, 0, 1);
    // Note: PA9 is shared with the display load switch, so it is left enabled here
    // and powered down in BSP_LCD_PowerDown() to avoid cutting display power early.
}

void BSP_TP_Reset(uint8_t high1_low0)
{
    BSP_GPIO_Set(TP_RESET_PIN, high1_low0, 1);
}

#endif /* BSP_USING_LCD */


/************************ (C) COPYRIGHT Sifli Technology *******END OF FILE****/
