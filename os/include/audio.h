#pragma once
#include "base.h"
enum { SAMPLE_RATE=48000, CHANNELS=2, AUDIO_BUFFERS=32 };
typedef struct {int16_t left,right;} Stereo;
typedef void (*AudioFill)(Stereo *out,unsigned frames,unsigned id);
void audio_init(void);
bool audio_ready(void);
void audio_start(AudioFill fill);
void audio_stop(void);
void audio_pause(void);
bool audio_paused(void);
bool audio_resume(void);
void audio_service(void);
void audio_interactive(void);
unsigned audio_target(void);
unsigned audio_queued(void);
unsigned audio_current(void);
unsigned audio_underruns(void);
