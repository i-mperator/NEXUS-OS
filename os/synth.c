#include "tracks.h"
#include "oscillators.h"

/* Only the fixed, build-time NEX program can see this bank. User
 * programs contribute notes, never pointers or executable mixer code. */
extern uint32_t nex_dsp_size(void);
extern uint32_t nex_meter(uint8_t *p,uint32_t i);
extern uint32_t nex_strike(uint8_t *p,uint8_t *table,uint32_t mask,bool harp);
extern uint32_t nex_mix(uint8_t *p,uint8_t *table,uint8_t *out,uint32_t n,uint32_t percent);
_Static_assert(sizeof(Stereo)==4 && NOTES_N==8 && SAMPLE_RATE==48000,"dsp.nex format");
static uint8_t bank[66*KiB];
static unsigned remaining,next,position;
static int preset;
static bool started;
static int level=40;
static Meter meters[AUDIO_BUFFERS];
int music_level(void) {return level;}
void music_volume(int percent) {
    level=clamp(percent,0,100);
    logf("MUSIC volume=%u\n",(unsigned)level);
}
Meter music_meter(void) {return playing || audio_paused()?meters[audio_current()]:(Meter){0};}
unsigned music_lights(void) {
    if (!playing || !level) return 0;
    Meter m=music_meter();
    unsigned packed=(m.position&15)<<24;
    for (unsigned i=0;i<NOTES_N;i++) packed|=((m.level[i]+2u)/4u)<<(i*3);
    return packed;
}

bool synth_chime(unsigned mask) {
    if (!mask || mask>=1u<<NOTES_N || !audio_ready() || !playing || !level) return false;
    return nex_strike(bank,oscillators,mask,true)!=0;
}
static void trigger(void) {
    if (playlist && started && !next) {
        do {preset=(preset+1)%TRACKS;} while (!album[preset].score.bars);
    }
    if (!playlist || preset<0) preset=tune.preset;
    const Score *song=playlist?&album[preset].score:&tune.score;
    started=true;
    position=next;
    next=(position+1)%(song->bars*COLUMNS);
    remaining=SAMPLE_RATE*15/song->bpm;
    nex_strike(bank,oscillators,song->pattern[position],false);
}
static void mix(Stereo *out,unsigned frames,unsigned id) {
    // Split exactly at score boundaries. Keep the fractional last block
    // of each note, even if a different song follows it.
    while (frames) {
        if (!remaining) trigger();
        unsigned n=min(960,min(frames,remaining));
        nex_mix(bank,oscillators,(uint8_t *)out,n,level);
        out+=n;
        frames-=n;
        remaining-=n;
    }
    Meter m={.position=position,.preset=preset};
    for (unsigned j=0;j<NOTES_N;j++) m.level[j]=nex_meter(bank,j);
    meters[id]=m;
}
void synth_start(void) {
    if (nex_dsp_size()>sizeof(bank)) panic("audio bank size");
    memset(bank,0,sizeof(bank));
    remaining=next=0;
    started=false;
    preset=tune.preset;
    audio_start(mix);
}
