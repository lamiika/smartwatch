#include <rtdevice.h>
#include <string.h>
#include "bsp_board.h"

// GLO132-D-M2003 V1.0 §1 p. 4, §4.4 p. 10. Only this shell command owns
// LCDC1 during the test. Opening the SDK lcd device would send DISPON early.
#if LCD_HOR_RES_MAX != 466 || LCD_VER_RES_MAX != 466 || !defined(BSP_LCDC_USING_QADSPI) || !defined(LCD_USING_CO5300)
#error The GLO132 diagnostic requires the 466 x 466 CO5300 QSPI configuration
#endif

#define STRIPE_ROWS         16
#define PATCH_START         216
#define PATCH_WIDTH         32
#define COLOR_HOLD_MS       350
#define PULSE_MS            600
#define COUNTDOWN_SECONDS   10
#define COLOR_BRIGHTNESS    (255U * 70 / 100)
#define PULSE_BRIGHTNESS    (255U * 15 / 100)
#define TEST_DEADLINE_MS    6000
#define PULSE_DEADLINE_MS   1800
#define WRITE_HZ            12000000U
#define READ_HZ             2000000U
#define SLOW_HZ             1000000U
#define TE_CAPTURE_MS       600
#define SQUARE_START        200
#define SQUARE_WIDTH        64
#define RED_RGB565          0xf800

// CO5300.pdf §5.2 pp. 20–28 and §7.5 pp. 127–216. The ID and bus mode
// follow SiFli customer/peripherals/co5300/co5300.c.
#define PANEL_ID            0x331100U
#define SPI_WRITE           0x02U
#define SPI_READ            0x03U
#define SPI_QUAD_PIXELS     0x32U
#define SPI_HEADER(op, reg) (((uint32_t)(op) << 24) | ((uint32_t)(reg) << 8))
enum {
    RDDID = 0x04, RDDPM = 0x0a, RDDCOLMOD = 0x0c, RDDIM = 0x0d, RDDSM = 0x0e,
    SLPIN = 0x10, SLPOUT = 0x11, NORON = 0x13, ALLPOFF = 0x22, ALLPON = 0x23,
    DISPOFF = 0x28, DISPON = 0x29, CASET = 0x2a, RASET = 0x2b,
    RAMWR = 0x2c, RAMRD = 0x2e, TEOFF = 0x34, TEON = 0x35, MADCTL = 0x36,
    COLMOD = 0x3a, WRDISBV = 0x51, RDDISBV = 0x52, WRCTRLD = 0x53,
    RDCTRLD = 0x54, SPI_MODE = 0xc4, CMD_PAGE = 0xfe,
};
#define TE_ENABLED          0x80
#define TE_HORIZONTAL       0x40
#define SPI_RAM_ENABLE      0x80
#define RGB565_MODE         0x55
#define BRIGHTNESS_ENABLE   0x20
#define AWAKE_NORMAL        0x98  // RDDPM booster on, sleep out and normal mode
#define DISPLAY_ENABLED     0x04
#define ALL_PIXELS_OFF      0x08
#define ALL_PIXELS_ON       0x10
#define SLEEP_DELAY_MS      120
#define DISPLAY_SETTLE_MS   70
#define OFF_TO_SLEEP_MS     1
#define RESET_HOLD_MS       20
#define RESET_MARGIN_MS     30

enum test_mode {
    PROBE, PULSE, COLORS, MINIMAL, MINIMAL_SLOW, MINIMAL_MODE3, FRAME_TIMING,
    SINGLE_SQUARE, QUAD_SQUARE, MODE_COUNT
};
static const char *const mode_names[MODE_COUNT] = {
    [PROBE] = "probe", [PULSE] = "pulse", [COLORS] = "colors",
    [MINIMAL] = "minimal", [MINIMAL_SLOW] = "minimal-slow", [MINIMAL_MODE3] = "minimal-mode3",
    [FRAME_TIMING] = "te", [SINGLE_SQUARE] = "single", [QUAD_SQUARE] = "quad",
};
// The black frame always comes last, including in the dark memory test.
static const uint16_t colors[] = { RED_RGB565, 0x07e0, 0x001f, 0xffff, 0x0000 };
#define FRAME_COUNT (sizeof(colors) / sizeof(colors[0]))
static LCDC_HandleTypeDef lcd;
static uint16_t pixels[LCD_HOR_RES_MAX * STRIPE_ROWS] __attribute__((aligned(32)));
_Static_assert(SQUARE_WIDTH * SQUARE_WIDTH <= LCD_HOR_RES_MAX * STRIPE_ROWS, "square exceeds stripe buffer");
static struct rt_timer blank_timer;
static volatile bool expired;

static void blank_on_deadline(void *arg)
{
    (void)arg;
    expired = true;
    BSP_LCD_Blank();
}

static bool write_reg(uint8_t reg, uint8_t *data, uint32_t len)
{
    if (expired)
        return false;
    HAL_StatusTypeDef rc = HAL_LCDC_WriteU32Reg(&lcd, SPI_HEADER(SPI_WRITE, reg), data, len);
    if (rc != HAL_OK)
        rt_kprintf("OLED write %02x HAL error %d\n", reg, rc);
    return rc == HAL_OK && !expired;
}

static bool command(uint8_t reg)
{
    return write_reg(reg, RT_NULL, 0);
}

static bool write_byte(uint8_t reg, uint8_t data)
{
    return write_reg(reg, &data, 1);
}

static uint32_t read_frequency(uint32_t write_hz)
{
    return write_hz < READ_HZ ? write_hz : READ_HZ;
}

static bool read_reg(uint8_t reg, void *data, uint32_t len)
{
    if (expired)
        return false;
    // SetFreq also changes lcd.Init.freq. Preserve the active test profile.
    uint32_t write_hz = lcd.Init.freq;
    HAL_StatusTypeDef rc = HAL_LCDC_SetFreq(&lcd, read_frequency(write_hz));
    if (rc == HAL_OK)
        rc = HAL_LCDC_ReadU32Reg(&lcd, SPI_HEADER(SPI_READ, reg), (uint8_t *)data, len);
    HAL_StatusTypeDef restore = HAL_LCDC_SetFreq(&lcd, write_hz);
    if (rc != HAL_OK || restore != HAL_OK)
        rt_kprintf("OLED read %02x HAL error %d restore %d\n", reg, rc, restore);
    return rc == HAL_OK && restore == HAL_OK && !expired;
}

// CO5300.pdf pp. 131, 135, 137, 185, 188, 216. Read the panel itself.
static bool check_panel(const char *phase, bool on, uint8_t expected_mode, uint8_t brightness)
{
    uint8_t power, format, mode, dbv, ctrl, spi;
    if (!read_reg(RDDPM, &power, 1) || !read_reg(RDDCOLMOD, &format, 1) ||
        !read_reg(RDDIM, &mode, 1) || !read_reg(RDDISBV, &dbv, 1) ||
        !read_reg(RDCTRLD, &ctrl, 1) || !read_reg(SPI_MODE, &spi, 1))
        return false;

    rt_kprintf("OLED %s 0A=%02x 0C=%02x 0D=%02x 52=%02x (want %02x) 54=%02x C4=%02x\n",
               phase, power, format, mode, dbv, brightness, ctrl, spi);
    uint8_t expected = AWAKE_NORMAL | (on ? DISPLAY_ENABLED : 0);
    return (power & (AWAKE_NORMAL | DISPLAY_ENABLED)) == expected &&
           (mode & (ALL_PIXELS_OFF | ALL_PIXELS_ON)) == expected_mode && dbv == brightness &&
           (ctrl & BRIGHTNESS_ENABLE) && format == RGB565_MODE && (spi & SPI_RAM_ENABLE);
}

// CO5300.pdf pp. 159–164. CASET/RASET endpoints are inclusive.
static bool window(int x, int y, int width, int rows)
{
    int right = x + width - 1, bottom = y + rows - 1;
    uint8_t columns[] = { x >> 8, x, right >> 8, right };
    uint8_t lines[] = { y >> 8, y, bottom >> 8, bottom };
    return write_reg(CASET, columns, sizeof(columns)) && write_reg(RASET, lines, sizeof(lines));
}

static bool send_quad(int x, int y, int width, int rows)
{
    int right = x + width - 1, bottom = y + rows - 1;
    return window(x, y, width, rows) &&
           HAL_LCDC_SetROIArea(&lcd, x, y, right, bottom) == HAL_OK &&
           HAL_LCDC_LayerSetData(&lcd, HAL_LCDC_LAYER_DEFAULT, (uint8_t *)pixels,
                                 x, y, right, bottom) == HAL_OK &&
           HAL_LCDC_SendLayerData2Reg(&lcd, SPI_HEADER(SPI_QUAD_PIXELS, RAMWR), 4) == HAL_OK &&
           !expired;
}

// Match the SiFli CO5300 pixel transfer (32h + 002C00h). Blocking HAL
// calls complete before the stripe is reused, and report transfer errors.
static bool fill(int x, int y, int width, int height, uint16_t rgb565)
{
    for (size_t i = 0; i < sizeof(pixels) / sizeof(pixels[0]); ++i)
        pixels[i] = rgb565;

    for (int end = y + height; y < end; y += STRIPE_ROWS)
    {
        int rows = end - y < STRIPE_ROWS ? end - y : STRIPE_ROWS;
        if (!send_quad(x, y, width, rows))
        {
            rt_kprintf("OLED pixel transfer failed at row %d\n", y);
            return false;
        }
    }
    return true;
}

static bool fill_panel(uint16_t rgb565)
{
    return fill(0, 0, LCD_HOR_RES_MAX, LCD_VER_RES_MAX, rgb565);
}

static bool read_center(uint32_t *sample)
{
    return window(PATCH_START, PATCH_START, 2, 2) && read_reg(RAMRD, sample, sizeof(*sample));
}

static bool write_reference(uint16_t color)
{
    // CO5300.pdf p. 24. Write a 2 x 2 block on SIO0 only, high byte first.
    uint8_t block[8];
    for (size_t i = 0; i < sizeof(block); i += 2)
    {
        block[i] = color >> 8;
        block[i + 1] = color;
    }
    return window(PATCH_START, PATCH_START, 2, 2) && write_reg(RAMWR, block, sizeof(block));
}

static bool probe_pixels(void)
{
    // SiFli LCD_ReadPixel discards the upper byte of the four-byte RAMRD.
    // Compare each full quad frame with an independent single-wire sample.
    // Overwrite the reference first so an ignored quad write cannot pass.
    const uint32_t mask = 0x00ffffff;
    uint32_t samples[FRAME_COUNT];
    bool ok = true;
    for (size_t i = 0; i < FRAME_COUNT; ++i)
    {
        uint16_t color = colors[i];
        uint32_t reference, actual;
        if (!write_reference(color) || !read_center(&reference) ||
            !write_reference((uint16_t)~color) || !fill_panel(color) || !read_center(&actual))
            return false;
        samples[i] = actual & mask;
        bool match = samples[i] == (reference & mask);
        rt_kprintf("OLED RGB565=%04x single=%08x quad=%08x %s\n",
                   color, reference, actual, match ? "match" : "MISMATCH");
        for (size_t j = 0; j < i; ++j)
        {
            if (samples[i] == samples[j])
                rt_kprintf("OLED RAMRD cannot distinguish %04x and %04x\n", colors[j], color);
        }
        ok = ok && match;
    }
    // Both paths must agree, and the final white-to-black transition must
    // be observable. Only inspection of the lit OLED can verify the colors.
    return ok && samples[FRAME_COUNT - 2] != samples[FRAME_COUNT - 1];
}

static bool check_id(void)
{
    uint32_t id = 0;
    if (!read_reg(RDDID, &id, 3))
        return false;
    rt_kprintf("OLED ID=%06x\n", id);
    return id == PANEL_ID;
}

static bool prepare_panel(void)
{
    uint8_t before, after;
    BSP_LCD_Reset(1); // The board waits for reset recovery before returning.
    if (!check_id())
        return false;

    // CMD1 is the hardware reset default (CO5300.pdf p. 117). Measure
    // whether SLPOUT reloads the SPI memory-write setting (pp. 145, 216).
    if (!write_byte(SPI_MODE, SPI_RAM_ENABLE) || !read_reg(SPI_MODE, &before, 1) ||
        !command(SLPOUT))
        return false;
    rt_thread_mdelay(SLEEP_DELAY_MS);
    if (!read_reg(SPI_MODE, &after, 1))
        return false;
    rt_kprintf("OLED C4 before sleep-out=%02x after=%02x\n", before, after);
    if (!(after & SPI_RAM_ENABLE) && !write_byte(SPI_MODE, SPI_RAM_ENABLE))
        return false;

    // Establish a known normal, dark state before the first image.
    return command(NORON) && write_byte(WRDISBV, 0) &&
           write_byte(WRCTRLD, BRIGHTNESS_ENABLE) && write_byte(COLMOD, RGB565_MODE);
}

// CO5300 pp. 137, 148, 151, 153. NORON exposes RAM, so only use it
// when the caller has written a black frame. Otherwise force black again.
static bool white_pulse(uint8_t restore_cmd)
{
    uint8_t forced, restored;
    const uint8_t expected = restore_cmd == ALLPOFF ? ALL_PIXELS_OFF : 0;
    const uint8_t mask = ALL_PIXELS_ON | ALL_PIXELS_OFF;
    rt_kprintf("OLED LOOK NOW - dim white for %d ms\n", PULSE_MS);
    if (!command(ALLPON))
        return false;
    rt_thread_mdelay(PULSE_MS);
    if (!read_reg(RDDIM, &forced, 1) || !command(restore_cmd) || !write_byte(WRDISBV, 0))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    if (!read_reg(RDDIM, &restored, 1))
        return false;
    rt_kprintf("OLED 0D forced=%02x %s=%02x\n", forced, expected ? "black" : "normal", restored);
    return (forced & mask) == ALL_PIXELS_ON && (restored & mask) == expected;
}

// SF32LB52x User Manual V0.8.4 table 10-1, SPI_IF_CONF. Check the programmed
// divider and clock fields. Only a scope can confirm timing at the connector.
static bool check_spi(void)
{
    uint32_t cfg = lcd.Instance->SPI_IF_CONF;
    uint32_t div = (cfg & LCD_IF_SPI_IF_CONF_CLK_DIV_Msk) >> LCD_IF_SPI_IF_CONF_CLK_DIV_Pos;
    uint32_t hz = lcd.Init.freq;
    uint32_t hclk = HAL_RCC_GetHCLKFreq(CORE_ID_HCPU);
    bool high = !(cfg & LCD_IF_SPI_IF_CONF_SPI_CLK_INIT);
    bool phase = (cfg & LCD_IF_SPI_IF_CONF_SPI_CLK_POL) != 0;
    rt_kprintf("OLED SPI mode=%d write=%u read=%u\n", 2 * high + phase, hz, read_frequency(hz));
    return high == lcd.Init.cfg.spi.clk_polarity && phase == lcd.Init.cfg.spi.clk_phase &&
           div >= 2 && div == (hclk + hz - 1) / hz;
}

// GLO132_CO5300_bringup.pdf p. 2, CO5300 pp. 116, 145, 172, 216, 220.
// Keep the ID safety check. Sleep Out is the first write. All subsequent
// configuration uses CMD1, without touching factory programming or gamma.
static bool prepare_isolated(void)
{
    if (!check_spi())
        return false;
    rt_thread_mdelay(RESET_HOLD_MS);
    BSP_LCD_Reset(1);
    rt_thread_mdelay(RESET_MARGIN_MS); // 150 ms including the BSP's 120 ms recovery.
    if (!check_id() || !command(SLPOUT))
        return false;
    rt_thread_mdelay(SLEEP_DELAY_MS);
    return write_byte(CMD_PAGE, 0) && write_byte(SPI_MODE, SPI_RAM_ENABLE) &&
           write_byte(COLMOD, RGB565_MODE) && write_byte(MADCTL, 0) &&
           write_byte(WRCTRLD, BRIGHTNESS_ENABLE) && write_byte(WRDISBV, 0);
}

// CO5300 pp. 137, 151. Confirm forced black before enabling scanning.
static bool scan_black(void)
{
    if (!command(ALLPOFF))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    if (!check_panel("forced-black", false, ALL_PIXELS_OFF, 0) || !command(DISPON))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    return check_panel("scanning", true, ALL_PIXELS_OFF, 0);
}

// On this board 52 read zero after a nonzero 51 write before DISPON.
// Use the dark probe's verified order and check brightness before emission.
static bool scan_black_at_pulse_brightness(void)
{
    if (!scan_black() || !write_byte(WRDISBV, PULSE_BRIGHTNESS))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    return check_panel("dim", true, ALL_PIXELS_OFF, PULSE_BRIGHTNESS);
}

// CO5300 pp. 31–33, 139, 169–170. Enable vertical blanking output only.
// Keep the panel forced black. Never gate LCDC transfers on the TE input.
static bool capture_te(void)
{
    uint8_t before, active, after;
    if (!scan_black() || !read_reg(RDDSM, &before, 1) || !write_byte(TEON, 0))
        return false;
    rt_thread_mdelay(TE_CAPTURE_MS);
    if (!read_reg(RDDSM, &active, 1) || !command(TEOFF))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    if (!read_reg(RDDSM, &after, 1))
        return false;
    rt_kprintf("OLED TE 0E before=%02x active=%02x after=%02x hold=%dms\n",
               before, active, after, TE_CAPTURE_MS);
    return !(before & TE_ENABLED) && (active & (TE_ENABLED | TE_HORIZONTAL)) == TE_ENABLED &&
           !(after & TE_ENABLED);
}

// CO5300 pp. 24, 159–164. RAM survives reset, so clear the same background
// on IO0 in both trials. The 1 MHz clear takes at least 3.47 s with DISPON off.
static bool draw_square(bool quad)
{
    uint8_t *wire = (uint8_t *)pixels;
    memset(pixels, 0, sizeof(pixels));
    rt_kprintf("OLED clearing background on IO0, keep watching\n");
    for (int y = 0; y < LCD_VER_RES_MAX; y += STRIPE_ROWS)
    {
        int rows = LCD_VER_RES_MAX - y;
        if (rows > STRIPE_ROWS)
            rows = STRIPE_ROWS;
        if (!window(0, y, LCD_HOR_RES_MAX, rows) ||
            !write_reg(RAMWR, wire, LCD_HOR_RES_MAX * rows * sizeof(*pixels)))
            return false;
    }

    // One inclusive 200..263 window, one RAMWR header and 8192 payload bytes.
    const int count = SQUARE_WIDTH * SQUARE_WIDTH;
    if (quad)
    {
        for (int i = 0; i < count; ++i)
            pixels[i] = RED_RGB565;
        if (!send_quad(SQUARE_START, SQUARE_START, SQUARE_WIDTH, SQUARE_WIDTH))
            return false;
    }
    else
    {
        for (int i = 0; i < count; ++i)
        {
            wire[2 * i] = RED_RGB565 >> 8;
            wire[2 * i + 1] = RED_RGB565 & 0xff;
        }
        if (!window(SQUARE_START, SQUARE_START, SQUARE_WIDTH, SQUARE_WIDTH) ||
            !write_reg(RAMWR, wire, count * sizeof(*pixels)))
            return false;
    }
    rt_kprintf("OLED square lanes=%d opcode=%02x origin=%d,%d size=%dx%d rgb565=%04x\n",
               quad ? 4 : 1, quad ? SPI_QUAD_PIXELS : SPI_WRITE,
               SQUARE_START, SQUARE_START, SQUARE_WIDTH, SQUARE_WIDTH, RED_RGB565);
    if (!write_byte(WRDISBV, PULSE_BRIGHTNESS) ||
        !check_panel("before-on", false, 0, PULSE_BRIGHTNESS))
        return false;
    rt_kprintf("OLED LOOK NOW - red square for %d ms\n", PULSE_MS);
    if (!command(DISPON))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    if (!check_panel("display-on", true, 0, PULSE_BRIGHTNESS))
        return false;
    rt_thread_mdelay(PULSE_MS - DISPLAY_SETTLE_MS);
    return command(ALLPOFF);
}

static bool run_isolated(enum test_mode mode)
{
    if (!prepare_isolated())
        return false;
    if (mode == FRAME_TIMING)
        return capture_te();
    if (mode == SINGLE_SQUARE || mode == QUAD_SQUARE)
        return draw_square(mode == QUAD_SQUARE);

    // No address window, RAM read/write or layer transfer.
    return scan_black_at_pulse_brightness() && white_pulse(ALLPOFF);
}

static bool run_test(enum test_mode mode)
{
    if (mode != PROBE && mode != PULSE && mode != COLORS)
        return run_isolated(mode);
    if (!prepare_panel())
        return false;

    if (mode == PROBE)
    {
        if (!check_panel("display-off", false, 0, 0) ||
            !probe_pixels())
            return false;

        if (!scan_black_at_pulse_brightness() || !write_byte(WRDISBV, COLOR_BRIGHTNESS))
            return false;
        rt_thread_mdelay(DISPLAY_SETTLE_MS);
        return check_panel("color-level", true, ALL_PIXELS_OFF, COLOR_BRIGHTNESS);
    }

    // CO5300.pdf §5.6.2 p. 100. Write the initial black image before DISPON.
    uint8_t brightness = mode == PULSE ? PULSE_BRIGHTNESS : COLOR_BRIGHTNESS;
    if (!fill_panel(0) || !check_panel("before-on", false, 0, 0) || !command(DISPON))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    if (!write_byte(WRDISBV, brightness))
        return false;
    rt_thread_mdelay(DISPLAY_SETTLE_MS);
    if (!check_panel("display-on", true, 0, brightness))
        return false;

    if (mode == PULSE)
        return white_pulse(NORON);

    rt_kprintf("OLED LOOK NOW - red patch, red, green, blue, white\n");
    if (!fill(PATCH_START, PATCH_START, PATCH_WIDTH, PATCH_WIDTH, colors[0]))
        return false;
    rt_thread_mdelay(COLOR_HOLD_MS);
    for (size_t i = 0; i < FRAME_COUNT; ++i)
    {
        rt_kprintf("OLED color %04x\n", colors[i]);
        if (!fill_panel(colors[i]))
            return false;
        if (colors[i] != 0)
            rt_thread_mdelay(COLOR_HOLD_MS);
    }
    return true;
}

static bool sleep_panel(void)
{
    // CO5300.pdf §5.6.3 p. 101. Rails remain available on this board.
    if (!write_byte(WRDISBV, 0) || !command(DISPOFF))
        return false;
    rt_thread_mdelay(OFF_TO_SLEEP_MS);
    if (!command(SLPIN))
        return false;
    rt_thread_mdelay(SLEEP_DELAY_MS);
    return !expired;
}

static int oled(int argc, char **argv)
{
    enum test_mode mode = MODE_COUNT;
    if (argc == 2)
    {
        for (mode = PROBE; mode < MODE_COUNT; ++mode)
            if (!strcmp(argv[1], mode_names[mode]))
                break;
    }
    if (mode == MODE_COUNT)
    {
        rt_kprintf("Usage: oled probe|pulse|colors|minimal|minimal-slow|minimal-mode3|te|single|quad\n");
        return -RT_EINVAL;
    }

    // The MSH thread serializes commands. Never open the RT display driver
    // concurrently with this test-only, synchronous HAL path.
    rt_device_t device = rt_device_find("lcd");
    if (device && device->ref_count)
    {
        rt_kprintf("OLED lcd device already in use\n");
        return -RT_EBUSY;
    }
    if (mode != PROBE)
    {
        for (int i = COUNTDOWN_SECONDS; i > 0; --i)
        {
            rt_kprintf("OLED starts in %d\n", i);
            rt_thread_mdelay(1000);
        }
    }

    memset(&lcd, 0, sizeof(lcd));
    lcd.Instance = LCDC1;
    bool square = mode == SINGLE_SQUARE || mode == QUAD_SQUARE;
    bool slow = mode == MINIMAL_SLOW || mode == MINIMAL_MODE3 || square;
    bool use_layer = mode == PROBE || mode == PULSE || mode == COLORS || mode == QUAD_SQUARE;
    lcd.Init.lcd_itf = mode == SINGLE_SQUARE ? LCDC_INTF_SPI_DCX_1DATA : LCDC_INTF_SPI_DCX_4DATA;
    lcd.Init.freq = slow ? SLOW_HZ : WRITE_HZ;
    lcd.Init.color_mode = LCDC_PIXEL_FORMAT_RGB565;
    lcd.Init.cfg.spi.clk_polarity = mode == MINIMAL_MODE3;
    lcd.Init.cfg.spi.clk_phase = mode == MINIMAL_MODE3;
    lcd.Init.cfg.spi.syn_mode = HAL_LCDC_SYNC_DISABLE;
    lcd.Init.cfg.spi.vsyn_polarity = 1;

    bool ok = false;
    expired = false;
    BSP_LCD_PowerUp();
    uint32_t deadline = mode == PROBE || mode == COLORS || square ? TEST_DEADLINE_MS : PULSE_DEADLINE_MS;
    rt_timer_init(&blank_timer, "oledlim", blank_on_deadline, RT_NULL,
                  rt_tick_from_millisecond(deadline), RT_TIMER_FLAG_HARD_TIMER | RT_TIMER_FLAG_ONE_SHOT);
    if (rt_timer_start(&blank_timer) == RT_EOK && HAL_LCDC_Init(&lcd) == HAL_OK)
    {
        // Match the RT-Thread SDK's layer defaults before choosing the input format.
        if (!use_layer ||
            (HAL_LCDC_LayerReset(&lcd, HAL_LCDC_LAYER_DEFAULT) == HAL_OK &&
             HAL_LCDC_LayerSetFormat(&lcd, HAL_LCDC_LAYER_DEFAULT, LCDC_PIXEL_FORMAT_RGB565) == HAL_OK &&
             HAL_LCDC_SetBgColor(&lcd, 0, 0, 0) == HAL_OK))
            ok = run_test(mode) && sleep_panel();

        // On any failure assert reset immediately, even if an SPI command failed.
        BSP_LCD_PowerDown();
        if (HAL_LCDC_DeInit(&lcd) != HAL_OK)
            ok = false;
    }
    else
        BSP_LCD_PowerDown();

    rt_timer_detach(&blank_timer);
    rt_kprintf("OLED %s %s, reset held\n", argv[1], expired ? "TIMEOUT" : ok ? "complete" : "FAILED");
    return ok && !expired ? RT_EOK : -RT_ERROR;
}
MSH_CMD_EXPORT(oled, CO5300 diagnostics - probe pulse colors minimal minimal-slow minimal-mode3 te single quad);

int main(void)
{
    BSP_LCD_Blank();
    rt_kprintf("OLED idle, reset held. Type oled for diagnostics\n");
    return RT_EOK;
}

void __real_HAL_AssertFailed(char *file, uint32_t line);

void __wrap_HAL_AssertFailed(char *file, uint32_t line)
{
    BSP_LCD_Blank();
    __real_HAL_AssertFailed(file, line);
}
