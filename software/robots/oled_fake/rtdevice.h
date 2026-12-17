// Minimal RT-Thread surface for the native Robot command harness.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define RT_NULL NULL
#define RT_EOK 0
#define RT_ERROR 1
#define RT_EINVAL 2
#define RT_EBUSY 3
#define RT_TIMER_FLAG_HARD_TIMER 1
#define RT_TIMER_FLAG_ONE_SHOT 2
#define MSH_CMD_EXPORT(fn, desc)
#define rt_kprintf printf
#define rt_tick_from_millisecond(ms) (ms)
typedef struct { int ref_count; } *rt_device_t;
#define rt_device_find(name) NULL
struct rt_timer { void (*callback)(void *); unsigned limit; };
#define rt_timer_init(t, name, cb, arg, ms, flags) (*(t) = (struct rt_timer){cb, ms})
#define rt_timer_start(t) (fprintf(stderr, "limit %u\n", (t)->limit), RT_EOK)
#define rt_timer_detach(t) ((t)->callback = NULL)
void rt_thread_mdelay(unsigned ms);
