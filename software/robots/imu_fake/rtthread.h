#pragma once
#include <stdio.h>

typedef int rt_err_t;
typedef unsigned rt_tick_t;
#define RT_TICK_PER_SECOND 1000
#define rt_tick_from_millisecond(ms) (ms)
rt_tick_t rt_tick_get(void);
void rt_thread_delay(rt_tick_t ticks);
#define RT_NULL NULL
#define RT_EOK 0
#define RT_ERROR 1
#define RT_ETIMEOUT 2
#define RT_ENOSYS 6
#define RT_EIO 8
#define RT_EINVAL 10
int rt_kprintf(const char *format, ...) __attribute__((format(printf, 1, 2)));
#define MSH_CMD_EXPORT_ALIAS(fn, name, desc) \
    int name(int argc, char **argv) { return fn(argc, argv); }
