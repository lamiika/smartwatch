#include "rtthread.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "sim_ui.h"

#if defined(PKG_USING_LITTLEVGL2RTT) || defined(PKG_USING_LVGL) || defined(BSP_USING_LVGL) || defined(LVGL_V7) || defined(LVGL_V8) || defined(LVGL_V9)

#if defined(LV_LVGL_H_INCLUDE_SIMPLE)
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

extern rt_err_t littlevgl2rtt_init(const char *name);

typedef struct
{
    const char *name;
    uint32_t    hex;
} screen_color_t;

static const screen_color_t g_colors[] = {
    { "RED",       0xD92B2B },
    { "GREEN",     0x1E9E52 },
    { "BLUE",      0x1F6FEB },
    { "DARK_GRAY", 0x181A1F },
};

#define COLOR_COUNT (sizeof(g_colors) / sizeof(g_colors[0]))

static volatile int g_color_idx   = 0;
static lv_obj_t    *g_scr_bg      = NULL;
static lv_obj_t    *g_lbl_color   = NULL;
static lv_obj_t    *g_lbl_sensors = NULL;

static void apply_screen_color(int idx)
{
    if (idx < 0 || idx >= (int)COLOR_COUNT)
    {
        idx = 0;
    }
    g_color_idx = idx;

    if (g_scr_bg != NULL)
    {
#if defined(LVGL_VERSION_MAJOR) && (LVGL_VERSION_MAJOR == 7)
        lv_obj_set_style_local_bg_color(g_scr_bg, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(g_colors[idx].hex));
#else
        lv_obj_set_style_bg_color(g_scr_bg, lv_color_hex(g_colors[idx].hex), LV_PART_MAIN);
#endif
    }
    if (g_lbl_color != NULL)
    {
        lv_label_set_text_fmt(g_lbl_color, "COLOR: %s", g_colors[idx].name);
    }
}

static void ui_build_screen(void)
{
    g_scr_bg = lv_scr_act();
#if defined(LVGL_VERSION_MAJOR) && (LVGL_VERSION_MAJOR == 7)
    lv_obj_set_style_local_bg_opa(g_scr_bg, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_COVER);
    lv_obj_set_style_local_bg_color(g_scr_bg, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(g_colors[0].hex));
    g_lbl_color = lv_label_create(g_scr_bg, NULL);
    lv_obj_set_style_local_text_color(g_lbl_color, LV_LABEL_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0xFFFFFF));
    lv_label_set_text_fmt(g_lbl_color, "COLOR: %s", g_colors[0].name);
    lv_obj_align(g_lbl_color, NULL, LV_ALIGN_IN_TOP_MID, 0, 65);

    g_lbl_sensors = lv_label_create(g_scr_bg, NULL);
    lv_obj_set_style_local_text_color(g_lbl_sensors, LV_LABEL_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0xFFFFFF));
    lv_label_set_align(g_lbl_sensors, LV_LABEL_ALIGN_CENTER);
    lv_label_set_text(g_lbl_sensors,
                      "IMU (LSM6DSV): 0.01, -0.02, 9.81 m/s2\n"
                      "BARO (BMP581): 1013.2 hPa | 22.4 C\n"
                      "MAG (BMM350):  Heading 000 deg");
    lv_obj_align(g_lbl_sensors, NULL, LV_ALIGN_CENTER, 0, 10);
#else
    lv_obj_set_style_bg_opa(g_scr_bg, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(g_scr_bg, lv_color_hex(g_colors[0].hex), LV_PART_MAIN);
    g_lbl_color = lv_label_create(g_scr_bg);
    lv_obj_set_style_text_color(g_lbl_color, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_label_set_text_fmt(g_lbl_color, "COLOR: %s", g_colors[0].name);
    lv_obj_align(g_lbl_color, LV_ALIGN_TOP_MID, 0, 65);

    g_lbl_sensors = lv_label_create(g_scr_bg);
    lv_obj_set_style_text_color(g_lbl_sensors, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_text_align(g_lbl_sensors, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_text(g_lbl_sensors,
                      "IMU (LSM6DSV): 0.01, -0.02, 9.81 m/s2\n"
                      "BARO (BMP581): 1013.2 hPa | 22.4 C\n"
                      "MAG (BMM350):  Heading 000 deg");
    lv_obj_align(g_lbl_sensors, LV_ALIGN_CENTER, 0, 10);
#endif
}

static void ui_update_simulated_sensors(uint32_t tick_sec)
{
    if (g_lbl_sensors == NULL)
    {
        return;
    }

    int az_frac   = 80 + (int)(tick_sec % 5);
    int press_dec = 1 + (int)(tick_sec % 8);
    int heading   = (int)((tick_sec * 15) % 360);

    lv_label_set_text_fmt(g_lbl_sensors,
                          "IMU (LSM6DSV): 0.01, -0.02, 9.%02d m/s2\n"
                          "BARO (BMP581): 1013.%d hPa | 22.4 C\n"
                          "MAG (BMM350):  Heading %03d deg",
                          az_frac, press_dec, heading);
}

static void ui_thread_entry(void *parameter)
{
    (void)parameter;

    littlevgl2rtt_init("lcd");

    ui_build_screen();

    uint32_t last_switch_ms = rt_tick_get_millisecond();
    uint32_t last_sensor_ms = last_switch_ms;

    while (1)
    {
        uint32_t now_ms = rt_tick_get_millisecond();

        if ((now_ms - last_switch_ms) >= 2000)
        {
            last_switch_ms = now_ms;
            int next_idx = (g_color_idx + 1) % (int)COLOR_COUNT;
            apply_screen_color(next_idx);
            rt_kprintf("[UI] Screen shifted to %s\n", g_colors[next_idx].name);
        }

        if ((now_ms - last_sensor_ms) >= 1000)
        {
            last_sensor_ms = now_ms;
            ui_update_simulated_sensors(now_ms / 1000);
        }

#if defined(LVGL_VERSION_MAJOR) && (LVGL_VERSION_MAJOR == 7)
        lv_task_handler();
#else
        lv_timer_handler();
#endif
        rt_thread_mdelay(10);
    }
}

static int cmd_screen_color(int argc, char **argv)
{
    if (argc >= 2)
    {
        int idx = atoi(argv[1]);
        if (idx < 0 || idx >= (int)COLOR_COUNT)
        {
            rt_kprintf("ERR: index must be 0..%d\n", (int)COLOR_COUNT - 1);
            return -1;
        }
        apply_screen_color(idx);
    }
    rt_kprintf("SCREEN_COLOR: %s (0x%06X) -> OK\n",
               g_colors[g_color_idx].name,
               (unsigned int)g_colors[g_color_idx].hex);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_screen_color, screen_color, Get or set simulated screen color index);

void sim_ui_start(void)
{
    rt_thread_t tid = rt_thread_create("lvgl_ui", ui_thread_entry, RT_NULL, 8192, 15, 10);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }
}

#else

void sim_ui_start(void)
{
    rt_kprintf("[UI] LVGL not enabled in rtconfig.h.\n");
}

#endif
