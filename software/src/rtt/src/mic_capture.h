#ifndef MIC_CAPTURE_H
#define MIC_CAPTURE_H
#include "drv_audio.h"

#define MIC_OSR 50U
#define MIC_HALF_SAMPLES (AUDIO_BLOCK_SAMPLES / 2U)
#define MIC_HALF_WORDS (MIC_HALF_SAMPLES * MIC_OSR)
#define MIC_DATA_MASK (1U << 11) /* PA11, MK1 pad 1 */
#define MIC_SAMPLES (3U * AUDIO_SAMPLE_RATE_HZ)

int speaker_cue(rt_tick_t *ended);
rt_err_t mic_start(rt_tick_t start);
rt_err_t mic_next(const uint32_t **words);
rt_err_t mic_stop(void);
#endif
