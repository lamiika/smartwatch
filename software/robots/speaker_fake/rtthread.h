#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef int rt_err_t;
typedef int rt_bool_t;
typedef size_t rt_size_t;
typedef uint32_t rt_uint32_t;
typedef uint8_t rt_uint8_t;
typedef int32_t rt_int32_t;
#define RT_NULL NULL
#define RT_FALSE 0
#define RT_TRUE 1
#define RT_EOK 0
#define RT_ETIMEOUT 2
#define RT_ENOSYS 6
#define RT_EBUSY 7
#define RT_EIO 8
#define RT_IPC_FLAG_FIFO 0
#define RT_IPC_CMD_RESET 0
#define rt_tick_from_millisecond(ms) (ms)
#define rt_kprintf printf
#define MSH_CMD_EXPORT_ALIAS(fn, name, desc) \
    int name(int argc, char **argv) { return fn(argc, argv); }

struct rt_semaphore { unsigned value; };
#define rt_sem_init(sem, name, count, flags) ((sem)->value = (count), RT_EOK)
#define rt_sem_control(sem, cmd, arg) ((sem)->value = 0)
#define rt_sem_release(sem) ((sem)->value++, RT_EOK)
rt_err_t rt_sem_take(struct rt_semaphore *sem, int timeout);
void rt_thread_mdelay(int ms);
typedef uint32_t rt_tick_t;
rt_tick_t rt_tick_get(void);
void rt_thread_delay(rt_tick_t ticks);
void *rt_malloc(size_t size);
void rt_free(void *ptr);
