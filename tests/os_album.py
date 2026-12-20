"""Capture one complete turn of the default score with QEMU's WAV output."""
from pathlib import Path
import tempfile
import array
import wave
import time
import json
from guest import Guest

dest=Path('build/Orbit.wav')
frames=256*(48000*15//104)
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'out.wav'
    with Guest(ram=16,vga='none',wav=path) as g:
        assert 'MUSIC playing bpm=104' in g.log
        end=time.monotonic()+60
        while path.stat().st_size<44+4*(frames+2048):
            if time.monotonic()>end: raise TimeoutError('no audio')
            time.sleep(.5)
        misses=g.cmd('music',r'underruns (\d+)\n').group(1)
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    with wave.open(str(path)) as f:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(48000,2,2)
        data=array.array('h',f.readframes(frames))
    assert len(data)==2*frames and int(misses)==0
    peak=max(map(abs,data))
    assert 500<peak<31000 and any(data[:9600])
    with wave.open(str(dest),'wb') as f:
        f.setparams((2,2,48000,frames,'NONE','not compressed'))
        f.writeframes(data.tobytes())
    stats=dict(rate=48000,frames=frames,peak=peak,underruns=int(misses),bpm=104,bars=16)
    Path('build/os/album.json').write_text(json.dumps(stats,indent=2)+'\n')
    print(dest,stats)
