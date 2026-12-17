// Execute the production FinSH command with a simulated LCDC and CO5300.
// stdout is the UART transcript. stderr is the independent HAL trace.
#include <assert.h>
#include <stdlib.h>
#define main oled_boot
#include "../../src/rtt/src/display_test.c"
#undef main

static const char *fault;
static uint8_t regs[256];
static unsigned write_hz, cleared;
static uint16_t *layer_data;

void __real_HAL_AssertFailed(char *file, uint32_t line)
{
    fprintf(stderr, "assert %s %u\n", file, line);
    abort();
}

void rt_thread_mdelay(unsigned ms)
{
    fprintf(stderr, "wait %u\n", ms);
    if (ms == 600 && !strcmp(fault, "deadline"))
        blank_timer.callback(NULL);
}

int HAL_LCDC_Init(LCDC_HandleTypeDef *l)
{
    write_hz = l->Init.freq;
    l->Instance->SPI_IF_CONF = ((144000000u / write_hz) << 6) |
        (!l->Init.cfg.spi.clk_polarity << 30) | (l->Init.cfg.spi.clk_phase << 29);
    fprintf(stderr, "init %u %u %u %u\n", write_hz, l->Init.cfg.spi.clk_polarity,
            l->Init.cfg.spi.clk_phase, l->Init.lcd_itf);
    return HAL_OK;
}

int HAL_LCDC_WriteU32Reg(LCDC_HandleTypeDef *l, uint32_t header, uint8_t *data, unsigned len)
{
    assert((header & 0xffff00ff) == 0x02000000 && l->Init.freq == write_hz);
    uint8_t reg = header >> 8;
    if (reg == 0x2c)
    {
        assert(len && !(len % 2) && len <= sizeof(pixels));
        for (unsigned i = 0; i < len; i += 2)
            assert(data[i] == data[0] && data[i + 1] == 0);
        if (data[0] == 0)
            cleared += len;
        fprintf(stderr, "single %u %02x%02x\n", len, data[0], data[1]);
        return !strcmp(fault, "ram");
    }
    fprintf(stderr, "W %02x", reg);
    for (unsigned i = 0; i < len; ++i)
        fprintf(stderr, " %02x", data[i]);
    fprintf(stderr, "\n");
    switch (reg)
    {
    case 0x11: regs[0x0a] = 0x98; break;
    case 0x29: regs[0x0a] |= 4; break;
    case 0x22: regs[0x0d] = 8; break;
    case 0x23: regs[0x0d] = 16; break;
    case 0x13: regs[0x0d] = 0; break;
    case 0x35: regs[0x0e] = !strcmp(fault, "te") ? 0 : 0x80; break;
    case 0x34: regs[0x0e] = 0; break;
    case 0x3a: regs[0x0c] = data[0]; break;
    case 0x51:
        if (strcmp(fault, "brightness"))
            regs[0x52] = data[0];
        break;
    case 0x53: regs[0x54] = data[0]; break;
    case 0xc4: regs[reg] = data[0]; break;
    }
    return HAL_OK;
}

int HAL_LCDC_ReadU32Reg(LCDC_HandleTypeDef *l, uint32_t header, uint8_t *data, unsigned len)
{
    assert((header & 0xffff00ff) == 0x03000000);
    assert(l->Init.freq == (write_hz == 1000000 ? 1000000 : 2000000));
    uint8_t reg = header >> 8;
    fprintf(stderr, "R %02x\n", reg);
    if (reg == 4 && len == 3)
        memcpy(data, !strcmp(fault, "id") ? "\x00\x00\x00" : "\x00\x11\x33", 3);
    else
    {
        assert(len == 1);
        *data = regs[reg];
    }
    return HAL_OK;
}

int HAL_LCDC_LayerSetData(LCDC_HandleTypeDef *l, int layer, uint8_t *data, int x, int y, int right, int bottom)
{
    assert(l->Init.lcd_itf == 4 && layer == 0);
    assert(x == 200 && y == 200 && right == 263 && bottom == 263);
    layer_data = (uint16_t *)data;
    return HAL_OK;
}

int HAL_LCDC_SendLayerData2Reg(LCDC_HandleTypeDef *l, uint32_t header, unsigned len)
{
    assert(header == 0x32002c00 && len == 4 && l->Init.freq == write_hz);
    for (int i = 0; i < 4096; ++i)
        assert(layer_data[i] == 0xf800);
    fprintf(stderr, "quad 8192 f800\n");
    return !strcmp(fault, "layer");
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    fault = argv[2];
    int rc = oled(2, argv);
    fprintf(stderr, "black bytes %u\n", cleared);
    return rc == RT_EOK ? 0 : 1;
}
