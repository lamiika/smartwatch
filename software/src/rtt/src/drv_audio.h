#ifndef DRV_AUDIO_H
#define DRV_AUDIO_H

#include <rtthread.h>
#include <stdint.h>
#include <stddef.h>

/* Audio Subsystem Constants (Board Rev SF32LB525_UC6) */
#define AUDIO_SAMPLE_RATE_HZ     16000U
#define AUDIO_HPF_CUTOFF_HZ      300U    /* Mandatory >= 300 Hz HPF for CMS-151125-18S-X8 */
#define AUDIO_BLOCK_SAMPLES      (AUDIO_SAMPLE_RATE_HZ / 100U) /* 10 ms, one DMA half */

rt_err_t  drv_audio_init(void);
rt_err_t  drv_audio_speaker_enable(void);
/* Same filtered output path, with the external amplifier held in shutdown. */
rt_err_t  drv_audio_dac_only_enable(void);
rt_err_t  drv_audio_speaker_disable(void);
void      drv_audio_hpf_reset(void);
void      drv_audio_hpf_process_s16(int16_t *samples, size_t count);
/* One signed mono block at a time. Filtering modifies the buffer in place. */
rt_size_t drv_audio_spk_write_s16(int16_t *samples, size_t count);

#endif /* DRV_AUDIO_H */
