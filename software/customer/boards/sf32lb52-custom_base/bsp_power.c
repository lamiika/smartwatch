/**
  ******************************************************************************
  * @file   bsp_power.c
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


/*************************** 74HC595 Shift Register *************************/
#define SR_DS_PIN           (31)        // PA31: Serial Data Input (DS)
#define SR_STCP_PIN         (32)        // PA32: Storage Register Clock (STCP / Latch)
#define SR_SHCP_PIN         (33)        // PA33: Shift Register Clock (SHCP)

/* Output bitmasks matching YAML schematic */
#define SR_Q1_LOAD_I2C_S    (1U << 1)   // I2C pull-up resistor load switch
#define SR_Q2_SD_SPEAKER    (1U << 2)   // PAM8013AKR audio amplifier enable
#define SR_Q3_DBG_RST_N     (1U << 3)   // MCP2221AT-I/ML UART bridge reset (active-low)
#define SR_Q4_LRA_EN        (1U << 4)   // DRV8601DRBR haptics driver enable
#define SR_Q5_LOAD_GNSS     (1U << 5)   // MAX-M10M-20B GNSS power load switch
#define SR_Q6_GNSS_EXTINT   (1U << 6)   // GNSS external interrupt
#define SR_Q7_GNSS_RESET    (1U << 7)   // GNSS reset

static uint8_t sr_state = SR_Q3_DBG_RST_N; /* Boot default mask: 0b00001000 */


void BSP_GPIO_Set(int pin, int val, int is_porta)
{
    GPIO_TypeDef *gpio = (is_porta) ? hwp_gpio1 : hwp_gpio2;
    GPIO_InitTypeDef GPIO_InitStruct;

    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT;
    GPIO_InitStruct.Pin = pin;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(gpio, &GPIO_InitStruct);

    HAL_GPIO_WritePin(gpio, pin, (GPIO_PinState)val);
}

void BSP_ShiftReg_Write(uint8_t data)
{
    /* Never allow SR_Q3 (DBG_RST_N) to drop low, or MCP2221A USB-UART disconnects */
    data |= SR_Q3_DBG_RST_N;
    sr_state = data;

    BSP_GPIO_Set(SR_STCP_PIN, 0, 1);

    for (int i = 7; i >= 0; i--)
    {
        BSP_GPIO_Set(SR_SHCP_PIN, 0, 1);
        BSP_GPIO_Set(SR_DS_PIN, (data >> i) & 0x01, 1);
        BSP_GPIO_Set(SR_SHCP_PIN, 1, 1);
    }

    BSP_GPIO_Set(SR_STCP_PIN, 1, 1);
    BSP_GPIO_Set(SR_STCP_PIN, 0, 1);
}

void BSP_ShiftReg_SetBit(uint8_t mask, bool enable)
{
    if (enable)
    {
        sr_state |= mask;
    }
    else
    {
        sr_state &= (uint8_t)(~mask);
    }
    sr_state |= SR_Q3_DBG_RST_N;
    BSP_ShiftReg_Write(sr_state);
}

uint8_t BSP_ShiftReg_GetState(void)
{
    return sr_state;
}


/*************************** Board Power Management *************************/
__WEAK void BSP_PowerDownCustom(int coreid, bool is_deep_sleep)
{
    (void)coreid;
    (void)is_deep_sleep;
    // Disable I2C pull-ups, speaker amp, haptics, and GNSS during sleep;
    // Keep MCP2221AT UART bridge out of reset (SR_Q3 = 1) so debug console/flashing stays alive
    BSP_ShiftReg_Write(SR_Q3_DBG_RST_N);
}

__WEAK void BSP_PowerUpCustom(bool is_deep_sleep)
{
    (void)is_deep_sleep;
    // Default boot mask: Q3 (DBG_RST_N) = 1, all peripheral rails gated off (0b00001000)
    BSP_ShiftReg_Write(SR_Q3_DBG_RST_N);
}

void BSP_Power_Up(bool is_deep_sleep)
{
    BSP_PowerUpCustom(is_deep_sleep);
}

void BSP_IO_Power_Down(int coreid, bool is_deep_sleep)
{
    BSP_PowerDownCustom(coreid, is_deep_sleep);
}

void BSP_SDIO_Power_Up(void)
{
#ifdef RT_USING_SDIO
    // No SDIO peripheral on this board
#endif
}

void BSP_SDIO_Power_Down(void)
{
#ifdef RT_USING_SDIO
    // No SDIO peripheral on this board
#endif
}


/************************ (C) COPYRIGHT Sifli Technology *******END OF FILE****/
