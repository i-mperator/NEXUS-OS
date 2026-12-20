"""Compare the waveform either side of an F9 pause with uninterrupted PCM."""
from pathlib import Path
import tempfile
import time
import wave
from guest import Guest

def record(wav,pause):
    with Guest(ram=16,wav=wav) as g:
        if pause:
            time.sleep(1.05)
            g.key('f9')
            def position(state):
                return int(g.cmd('music now',rf'position (\d+)  bar \d+  {state}')[1])
            at=position('paused')
            time.sleep(.85)  # more than one trip around the 32-entry DMA ring
            assert position('paused')==at and at>3
            g.key('f9')
            time.sleep(1.1)
            assert position('playing')>at
        else:
            time.sleep(3.75)
        g.cmd('music',r'underruns 0\n')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    with wave.open(str(wav)) as f:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(48000,2,2)
        return f.readframes(f.getnframes())

with tempfile.TemporaryDirectory() as tmp:
    ref=record(Path(tmp,'continuous.wav'),False)
    paused=record(Path(tmp,'with-pause.wav'),True)
    block=960*4
    silence=[i for i in range(0,len(paused)-block,block) if not any(paused[i:i+block])]
    assert len(silence)>25
    cut=silence[0]-block
    resume=silence[-1]+block
    ramp=192*4
    assert cut>40*block and paused[:cut]==ref[:cut]
    assert not any(paused[cut+ramp:resume])
    assert len(paused)>=resume+30*block
    assert paused[resume+ramp:resume+30*block]==ref[cut+ramp:cut+30*block]
    print('PASS F9: frozen step, silent ring wrap and sample-accurate phase after the 4 ms gain ramp')
