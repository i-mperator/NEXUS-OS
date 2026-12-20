/* Run the kernel objects unmodified with a synchronous in-memory audio sink.
 * A record contains the 28 light bits and a normal 20 ms stereo DMA block. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "tracks.h"

Preset album[TRACKS];
Tune tune;
bool playlist,playing=true;
static AudioFill render;
static unsigned current;
bool audio_ready(void) {return true;}
bool audio_paused(void) {return false;}
unsigned audio_current(void) {return current;}
void audio_start(AudioFill fill) {render=fill;}
void logf(const char *spec,...) {(void)spec;}
void panic(const char *message) {fprintf(stderr,"%s\n",message);exit(2);}

enum { FRAMES=SAMPLE_RATE/50, BLOCKS=400 };
typedef struct {uint32_t lights;Stereo pcm[FRAMES];} Block;
_Static_assert(sizeof(Block)==3844,"block layout");
static Block out[BLOCKS];

static uint64_t nanoseconds(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)) abort();
    return t.tv_sec*1000000000ull+t.tv_nsec;
}
static void play(unsigned profile) {
    music_volume(40);
    synth_start();
    for (unsigned i=0;i<BLOCKS;i++) {
        current=i%AUDIO_BUFFERS;
        if (profile==1) {
            if (i%69==7) music_volume((17*i)%101);
            if (i%7==3) synth_chime(1<<(i%8));
            if (i%47==11) synth_chime(0x49);
            if (i==264) music_volume(0);
            if (i==296) music_volume(100);
        }
        if (profile==2 && !(i%3)) synth_chime(255);
        render(out[i].pcm,FRAMES,current);
        out[i].lights=music_lights();
    }
}
int main(int argc,char **argv) {
    if (argc!=3) return 1;
    unsigned profile=atoi(argv[1]),repeat=atoi(argv[2]);
    if (profile>3 || repeat>64) return 1;
    tune.score.bpm=profile==1?76:profile==2?180:104;
    tune.score.bars=BARS;
    if (fread(tune.score.pattern,1,SCORE_STEPS,stdin)!=SCORE_STEPS) return 1;
    if (profile==2 || profile==3)
        memset(tune.score.pattern,profile==2?255:0,SCORE_STEPS);
    play(profile);
    if (!repeat) return fwrite(out,sizeof(out),1,stdout)!=1;
    uint64_t start=nanoseconds();
    for (unsigned i=0;i<repeat;i++) play(profile);
    printf("%llu\n",(unsigned long long)(nanoseconds()-start));
    return 0;
}
