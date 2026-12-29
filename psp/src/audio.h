/* audio.h */
#ifndef OK_AUDIO_H
#define OK_AUDIO_H
#include "common.h"

void audio_init(void);
void audio_shutdown(void);
void audio_bgm_play(const char *name, f32 vol, int loop);
void audio_bgm_stop(void);
void audio_bgm_fadeout(f32 seconds);
void audio_bgm_pause(void);
void audio_bgm_resume(void);
void audio_bgs_play(const char *name, f32 vol);
void audio_bgs_stop(void);
void audio_se_play(const char *name, f32 vol, f32 pan);
void audio_se_stop(void);
void audio_me_play(const char *name, f32 vol);

/* global volume settings (0..100) */
void audio_set_bgm_volume(int pct);
void audio_set_bgs_volume(int pct);
void audio_set_se_volume(int pct);

#endif
