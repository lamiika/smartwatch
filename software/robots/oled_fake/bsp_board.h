// Only the interface used by display_test.c. No SDK, UART or GPIO access.
#pragma once
#define LCD_HOR_RES_MAX 466
#define LCD_VER_RES_MAX 466
#define BSP_LCDC_USING_QADSPI
#define LCD_USING_CO5300
#define HAL_OK 0
typedef int HAL_StatusTypeDef;
#define LCDC_INTF_SPI_DCX_1DATA 1
#define LCDC_INTF_SPI_DCX_4DATA 4
#define LCDC_PIXEL_FORMAT_RGB565 1
#define HAL_LCDC_SYNC_DISABLE 0
#define HAL_LCDC_LAYER_DEFAULT 0
#define LCD_IF_SPI_IF_CONF_CLK_DIV_Pos 6
#define LCD_IF_SPI_IF_CONF_CLK_DIV_Msk (255u << 6)
#define LCD_IF_SPI_IF_CONF_SPI_CLK_INIT (1u << 30)
#define LCD_IF_SPI_IF_CONF_SPI_CLK_POL (1u << 29)
#define HAL_RCC_GetHCLKFreq(core) 144000000u
static struct { uint32_t SPI_IF_CONF; } controller;
#define LCDC1 (&controller)
typedef struct {
    struct {
        unsigned lcd_itf, freq, color_mode;
        struct {
            struct { unsigned clk_polarity, clk_phase, syn_mode, vsyn_polarity; } spi;
        } cfg;
    } Init;
    typeof(LCDC1) Instance;
} LCDC_HandleTypeDef;

#define BSP_LCD_PowerUp() fprintf(stderr, "power up\n")
#define BSP_LCD_Reset(high) fprintf(stderr, "reset %d\n", high)
#define BSP_LCD_Blank() fprintf(stderr, "blank\n")
#define BSP_LCD_PowerDown() fprintf(stderr, "reset held\n")
#define HAL_LCDC_DeInit(l) HAL_OK
#define HAL_LCDC_LayerReset(l, layer) HAL_OK
#define HAL_LCDC_LayerSetFormat(l, layer, fmt) HAL_OK
#define HAL_LCDC_SetBgColor(l, r, g, b) HAL_OK
#define HAL_LCDC_SetROIArea(l, x, y, right, bottom) HAL_OK
#define HAL_LCDC_SetFreq(l, hz) ((l)->Init.freq = (hz), HAL_OK)
int HAL_LCDC_Init(LCDC_HandleTypeDef *l);
int HAL_LCDC_WriteU32Reg(LCDC_HandleTypeDef *l, uint32_t header, uint8_t *data, unsigned len);
int HAL_LCDC_ReadU32Reg(LCDC_HandleTypeDef *l, uint32_t header, uint8_t *data, unsigned len);
int HAL_LCDC_LayerSetData(LCDC_HandleTypeDef *l, int layer, uint8_t *data, int x, int y, int right, int bottom);
int HAL_LCDC_SendLayerData2Reg(LCDC_HandleTypeDef *l, uint32_t header, unsigned len);
