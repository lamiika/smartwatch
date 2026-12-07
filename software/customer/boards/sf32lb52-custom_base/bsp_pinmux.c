/**
  ******************************************************************************
  * @file   bsp_pinmux.c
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


#ifdef BSP_USING_PSRAM1
/* APS 128p */
static void board_pinmux_psram_func0(void)
{
    HAL_PIN_Set(PAD_SA01, MPI1_DIO0, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA02, MPI1_DIO1, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA03, MPI1_DIO2, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA04, MPI1_DIO3, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA05, MPI1_DIO4, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA06, MPI1_DIO5, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA07, MPI1_DIO6, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA08, MPI1_DIO7, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA09, MPI1_DQSDM, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA10, MPI1_CLK,  PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_SA11, MPI1_CS,   PIN_NOPULL, 1);

    HAL_PIN_Set_Analog(PAD_SA00, 1);
    HAL_PIN_Set_Analog(PAD_SA12, 1);
}

/* APS 1:64p, 2:32p, 4:Winbond 32/64/128p */
static void board_pinmux_psram_func1_2_4(int func)
{
    HAL_PIN_Set(PAD_SA01, MPI1_DIO0, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA02, MPI1_DIO1, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA03, MPI1_DIO2, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA04, MPI1_DIO3, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA08, MPI1_DIO4, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA09, MPI1_DIO5, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA10, MPI1_DIO6, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA11, MPI1_DIO7, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA07, MPI1_CLK,  PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_SA05, MPI1_CS,   PIN_NOPULL, 1);

#ifdef FPGA
    HAL_PIN_Set(PAD_SA00, MPI1_DM, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA06, MPI1_CLKB, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_SA12, MPI1_DQSDM, PIN_PULLDOWN, 1);
#else
    switch (func)
    {
    case 1:             // APS 64P XCELLA
        HAL_PIN_Set(PAD_SA12, MPI1_DQSDM, PIN_PULLDOWN, 1);
        HAL_PIN_Set_Analog(PAD_SA00, 1);
        HAL_PIN_Set_Analog(PAD_SA06, 1);
        break;
    case 2:             // APS 32P LEGACY
        HAL_PIN_Set(PAD_SA00, MPI1_DM, PIN_PULLDOWN, 1);
        HAL_PIN_Set(PAD_SA12, MPI1_DQS, PIN_PULLDOWN, 1);
        HAL_PIN_Set(PAD_SA06, MPI1_CLKB, PIN_NOPULL, 1);
        break;
    case 4:             // Winbond 32/64/128p
        HAL_PIN_Set(PAD_SA12, MPI1_DQSDM, PIN_NOPULL, 1);
        HAL_PIN_Set_Analog(PAD_SA00, 1);
        HAL_PIN_Set_Analog(PAD_SA06, 1);
        break;
    }
#endif
}

/* APS 16p */
static void board_pinmux_psram_func3(void)
{
    HAL_PIN_Set(PAD_SA09, MPI1_CLK, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_SA08, MPI1_CS,  PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_SA05, MPI1_DIO0, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA07, MPI1_DIO1, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_SA06, MPI1_DIO2, PIN_PULLUP, 1);
    HAL_PIN_Set(PAD_SA10, MPI1_DIO3, PIN_PULLUP, 1);

    HAL_PIN_Set_Analog(PAD_SA00, 1);
    HAL_PIN_Set_Analog(PAD_SA01, 1);
    HAL_PIN_Set_Analog(PAD_SA02, 1);
    HAL_PIN_Set_Analog(PAD_SA03, 1);
    HAL_PIN_Set_Analog(PAD_SA04, 1);
    HAL_PIN_Set_Analog(PAD_SA11, 1);
    HAL_PIN_Set_Analog(PAD_SA12, 1);
}

static void board_pinmux_mpi1_none(void)
{
    for (uint32_t i = 0; i <= 12; i++)
    {
        HAL_PIN_Set_Analog(PAD_SA00 + i, 1);
    }
}
#endif /* BSP_USING_PSRAM1 */

static void BSP_PIN_Common(void)
{
#ifdef SOC_BF0_HCPU
    uint32_t pid = (hwp_hpsys_cfg->IDR & HPSYS_CFG_IDR_PID_Msk) >> HPSYS_CFG_IDR_PID_Pos;
    pid &= 7;

#ifdef BSP_USING_PSRAM1
    switch (pid)
    {
    case 5: // BOOT_PSRAM_APS_16P
        board_pinmux_psram_func3();
        break;
    case 4: // BOOT_PSRAM_APS_32P
        board_pinmux_psram_func1_2_4(2);
        break;
    case 6: // BOOT_PSRAM_WINBOND
        board_pinmux_psram_func1_2_4(4);
        break;
    case 3: // BOOT_PSRAM_APS_64P
        board_pinmux_psram_func1_2_4(1);
        break;
    case 2: // BOOT_PSRAM_APS_128P
        board_pinmux_psram_func0();
        break;
    default:
        board_pinmux_mpi1_none();
        break;
    }
#endif /* BSP_USING_PSRAM1 */

#ifdef BSP_ENABLE_MPI2
    // External QSPI NOR Flash (XT25F128FWOIGT-W)
    HAL_PIN_Set(PAD_PA16, MPI2_CLK,  PIN_NOPULL,   1);
    HAL_PIN_Set(PAD_PA12, MPI2_CS,   PIN_NOPULL,   1);
    HAL_PIN_Set(PAD_PA15, MPI2_DIO0, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_PA13, MPI2_DIO1, PIN_PULLDOWN, 1);
    HAL_PIN_Set(PAD_PA14, MPI2_DIO2, PIN_PULLUP,   1);
    HAL_PIN_Set(PAD_PA17, MPI2_DIO3, PIN_PULLUP,   1);
#endif

    // Display Control & Load Switch (GLO132-D-M2003 / CO5300)
    HAL_PIN_Set(PAD_PA00, GPIO_A0,  PIN_PULLDOWN, 1);   // LCD_RESET
    HAL_PIN_Set(PAD_PA01, GPIO_A1,  PIN_PULLDOWN, 1);   // LCD_VCI_EN
    HAL_PIN_Set(PAD_PA09, GPIO_A9,  PIN_PULLDOWN, 1);   // LOAD_SWITCH_DISPLAY_TOUCH

    // PDM Microphone (IM68D121JV01XTMA1)
    HAL_PIN_Set(PAD_PA10, PDM1_CLK,  PIN_NOPULL,   1);
    HAL_PIN_Set(PAD_PA11, PDM1_DATA, PIN_PULLDOWN, 1);

    // UART1 - Debug Bridge (MCP2221AT-I/ML)
    HAL_PIN_Set(PAD_PA18, USART1_RXD, PIN_PULLUP, 1);   // MCU RX - Bridge TX
    HAL_PIN_Set(PAD_PA19, USART1_TXD, PIN_PULLUP, 1);   // MCU TX - Bridge RX

    // Haptics LRA PWM (DRV8601DRBR)
    // Verify exact timer channel macro (e.g., GPTIM1_CH2 vs GPTIM2_CH1) in bf0_pin_const.h
    HAL_PIN_Set(PAD_PA20, GPTIM1_CH2, PIN_NOPULL, 1);

    // PA22 (XTAL32K_XI) & PA23 (XTAL32K_XO) handled automatically by PMU

    // Sensor I2C Bus (BMM350, BMP581, LSM6DSV, MAX30101)
    // External pull-ups are switched via SR_Q1 (LOAD_I2C_S)
    HAL_PIN_Set(PAD_PA29, I2C1_SCL, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA30, I2C1_SDA, PIN_NOPULL, 1);

    // Sensor Interrupts
    HAL_PIN_Set(PAD_PA24, GPIO_A24, PIN_NOPULL, 1);     // BMM350 INT
    HAL_PIN_Set(PAD_PA25, GPIO_A25, PIN_NOPULL, 1);     // BMP581 INT
    HAL_PIN_Set(PAD_PA39, GPIO_A39, PIN_NOPULL, 1);     // LSM6DSV INT
    HAL_PIN_Set(PAD_PA40, GPIO_A40, PIN_NOPULL, 1);     // MAX30101 INT (unused in firmware)

    // GNSS UART & Timepulse (MAX-M10M-20B)
    HAL_PIN_Set(PAD_PA26, USART2_RXD, PIN_PULLUP, 1);   // MCU RX <- GNSS TX
    HAL_PIN_Set(PAD_PA27, GPIO_A27,   PIN_NOPULL, 1);   // GNSS TIMEPULSE
    HAL_PIN_Set(PAD_PA28, USART2_TXD, PIN_PULLUP, 1);   // MCU TX -> GNSS RX

    // 74HC595 Shift Register
    HAL_PIN_Set(PAD_PA31, GPIO_A31, PIN_PULLDOWN, 1);   // DS (Serial Data)
    HAL_PIN_Set(PAD_PA32, GPIO_A32, PIN_PULLDOWN, 1);   // STCP (Storage/Latch Clock)
    HAL_PIN_Set(PAD_PA33, GPIO_A33, PIN_PULLDOWN, 1);   // SHCP (Shift Clock)

    // User Buttons (SW1 - SW5)
    // Note: Keep PA34 pull-down compatible with UART boot/download mode if used
    HAL_PIN_Set(PAD_PA34, GPIO_A34, PIN_PULLDOWN, 1);   // SW1
    HAL_PIN_Set(PAD_PA35, GPIO_A35, PIN_PULLUP,   1);   // SW2
    HAL_PIN_Set(PAD_PA36, GPIO_A36, PIN_PULLUP,   1);   // SW3
    HAL_PIN_Set(PAD_PA37, GPIO_A37, PIN_PULLUP,   1);   // SW4
    HAL_PIN_Set(PAD_PA38, GPIO_A38, PIN_PULLUP,   1);   // SW5
#endif /* SOC_BF0_HCPU */
}

void BSP_PIN_Touch(void)
{
    // Touch Controller (CST820)
    HAL_PIN_Set(PAD_PA41, I2C2_SDA, PIN_PULLUP, 1);
    HAL_PIN_Set(PAD_PA42, I2C2_SCL, PIN_PULLUP, 1);
    HAL_PIN_Set(PAD_PA43, GPIO_A43, PIN_NOPULL, 1);     // TP_INT
    HAL_PIN_Set(PAD_PA44, GPIO_A44, PIN_NOPULL, 1);     // TP_RESET
}

void BSP_PIN_LCD(void)
{
#ifdef BSP_LCDC_USING_QADSPI
    // LCDC1 - QSPI (CO5300)
    HAL_PIN_Set(PAD_PA02, LCDC1_SPI_TE,   PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA03, LCDC1_SPI_CS,   PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA04, LCDC1_SPI_CLK,  PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA05, LCDC1_SPI_DIO0, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA06, LCDC1_SPI_DIO1, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA07, LCDC1_SPI_DIO2, PIN_NOPULL, 1);
    HAL_PIN_Set(PAD_PA08, LCDC1_SPI_DIO3, PIN_NOPULL, 1);

    BSP_PIN_Touch();
#endif /* BSP_LCDC_USING_QADSPI */
}

void BSP_PIN_Init(void)
{
    BSP_PIN_Common();
    BSP_PIN_LCD();
}


/************************ (C) COPYRIGHT Sifli Technology *******END OF FILE****/
