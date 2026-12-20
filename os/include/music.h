#pragma once
#include "audio.h"
#include "abi.h"
enum { NOTES_N=8,COLUMNS=PHRASE_STEPS,BARS=SCORE_STEPS/COLUMNS };
typedef struct {unsigned position; int preset; uint8_t level[NOTES_N];} Meter;
typedef struct {unsigned bpm,bars;uint8_t pattern[SCORE_STEPS];} Score;
extern bool playing;
void music_init(void);
void music_toggle(void);
void music_volume(int percent);
int music_level(void);
Meter music_meter(void);
unsigned music_lights(void);
bool music_tick(void);
void synth_start(void);
bool synth_chime(unsigned mask);
void music_phrase(const uint8_t *steps);
bool music_command(const char *cmd,const char *args);
bool music_receive(const uint8_t *steps,unsigned tempo,const char *program);
bool music_file(const char *name);
const char *music_caption(void);
const char *music_choice(void);
void music_skip(int direction);
