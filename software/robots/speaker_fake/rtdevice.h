#pragma once
#include "rtthread.h"

/* Opaque fields needed by the SDK's real drivers/audio.h and audio_pipe.h. */
struct rt_data_queue { int unused; };
struct rt_mempool { int unused; };
struct rt_ringbuffer { int unused; };
typedef struct rt_device { const char *name; } *rt_device_t;
typedef rt_err_t (*tx_callback)(rt_device_t, void *);
#define RT_DEVICE_OFLAG_WRONLY 2
rt_device_t rt_device_find(const char *name);
rt_err_t rt_device_open(rt_device_t dev, int flags);
rt_err_t rt_device_close(rt_device_t dev);
rt_err_t rt_device_set_tx_complete(rt_device_t dev, tx_callback callback);
rt_err_t rt_device_control(rt_device_t dev, int cmd, void *arg);
rt_size_t rt_device_write(rt_device_t dev, int pos, const void *buf, rt_size_t bytes);
