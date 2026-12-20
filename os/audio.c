#include "audio.h"

/* PC QEMU AC97. PCI function zero, I/O BARs, 48 kHz stereo PCM output only.
 * Each descriptor covers 20 ms of interleaved, signed 16-bit samples. */
enum { N=AUDIO_BUFFERS, FRAMES=SAMPLE_RATE/50, AHEAD=5, LIVE_AHEAD=2,
       DATA_PAGES=(N*FRAMES*sizeof(Stereo)+PAGE-1)/PAGE };
typedef struct {uint32_t address,samples;} Descriptor;
static Descriptor ring[N] __attribute__((aligned(16)));
static Stereo (*buffers)[FRAMES];
static unsigned dma,last;
static AudioFill render;
static bool paused,quiet;
static unsigned marker[N],note;
static unsigned missed;
static uint64_t serviced,live_until,recover_until;
unsigned audio_underruns(void) {return missed;}
static unsigned head(void) {return in8(dma+4)%N;}
unsigned audio_current(void) {return render ? (paused?note:marker[head()]):0;}

bool audio_ready(void) {return dma!=0;}
void audio_init(void) {
    for (unsigned slot=0;slot<32;slot++) {
        unsigned pci=0x80000000u|(slot<<11);
        out32(0xcf8,pci);
        if (in32(0xcfc)!=0x24158086) continue;
        out32(0xcf8,pci+16);
        unsigned nam=in32(0xcfc);
        out32(0xcf8,pci+20);
        unsigned bus=in32(0xcfc);
        if (!(nam&1) || !(bus&1) || nam<0x1000 || bus<0x1000 || nam>0xff01 || bus>0xffc1) break;
        nam&=~3u;bus&=~3u;
        buffers=pages(DATA_PAGES);
        if (!buffers) break;
        for (unsigned i=0;i<N;i++) {
            ring[i].address=(uintptr_t)buffers[i];
            ring[i].samples=FRAMES*CHANNELS;
        }
        out32(0xcf8,pci+4);
        out16(0xcfc,in16(0xcfc)|5);
        out32(bus+0x2c,2);
        out16(nam,0);
        out16(nam+2,0);
        out16(nam+0x18,0x0808);
        dma=bus+0x10;
        logf("AC97 ready %x %x\n",nam,bus);
        return;
    }
}
static void submit(unsigned id) {
    /* A stopped AC97 stream may skip the tail of its current descriptor
     * when resumed. Keep the hardware clock running on silence and freeze
     * the synthesizer instead. Decouple visual markers from DMA indices. */
    enum { RAMP=SAMPLE_RATE/250 };
    Stereo *out=buffers[id];
    if (paused) {
        memset(out,0,sizeof(*buffers));
        if (!quiet) {
            Stereo tail=buffers[last][FRAMES-1];
            for (int i=0;i<RAMP;i++) {
                out[i].left=tail.left*(RAMP-i)/RAMP;
                out[i].right=tail.right*(RAMP-i)/RAMP;
            }
        }
    } else {
        note=(note+1)%N;
        render(out,FRAMES,note);
        if (quiet) for (int i=0;i<RAMP;i++) {
            out[i].left=out[i].left*i/RAMP;
            out[i].right=out[i].right*i/RAMP;
        }
    }
    marker[id]=note;
    quiet=paused;
    __asm__ volatile("":::"memory");
    last=id;
    out8(dma+5,id);
}
void audio_stop(void) {
    if (!dma) return;
    render=NULL;
    paused=quiet=false;
    out8(dma+11,0);
    out8(dma+11,2);
}
bool audio_paused(void) {return paused;}
void audio_pause(void) {
    if (!render || paused) return;
    paused=true;
}
bool audio_resume(void) {
    if (!paused) return false;
    paused=false;
    return true;
}
void audio_start(AudioFill fill) {
    if (!dma) return;
    audio_stop();
    render=fill;
    note=N-1;
    out32(dma,(uintptr_t)ring);
    for (unsigned i=0;i<=AHEAD;i++) submit(i);
    out8(dma+11,1);
    serviced=ticks;
}
/* A renewable hint, never a permanent mode. Queued audio drains normally.
 * The controller retains ownership of every submitted descriptor. */
void audio_interactive(void) {live_until=ticks+HZ/8;}
unsigned audio_target(void) {
    if (!render) return 0;
    return ticks<live_until && ticks>=recover_until && !paused?LIVE_AHEAD:AHEAD;
}
unsigned audio_queued(void) {return render?(last+N-head())%N:0;}
void audio_service(void) {
    if (!render || serviced==ticks) return;
    serviced=ticks;
    unsigned current=head();
    if (current==last && (in16(dma+6)&1)) {
        missed++;
        recover_until=serviced+5*HZ;
    }
    unsigned ahead=audio_target();
    while ((last+N-current)%N<ahead) submit((last+1)%N);
}
