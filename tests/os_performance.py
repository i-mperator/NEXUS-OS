"""Play Perseids by pressing actual keys over the guest's Polar score.

Use only the WAV sink. Timing follows the growth of the recording rather
than the host clock. Only the length is trimmed to sixteen bars.
"""
import array
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import time
import wave
from guest import Guest
from os_instrument import poweroff
from mkhome import volume

score=Path('examples/perseids.txt')
rows=[s.replace(' ','') for s in score.read_text().splitlines()]
assert len(rows)==16 and all(len(row)==16 and set(row)<=set('.+12345678') for row in rows)
notes=sum(c.isdigit() for row in rows for c in row)
rate=48000
bpm=76
frames_per_step=rate*15//bpm
length=frames_per_step*256
advance=rate*78//1000
target=Path('build/NEXUS-Perseids.wav')
with tempfile.TemporaryDirectory() as tmp:
    wav=Path(tmp)/'harp.wav'
    disk=Path(tmp)/'home.img'
    image=Path(tmp)/'boot.img'
    shutil.copyfile('build/os.img',image)
    initial=volume({'desktop.cfg':'NXP2 0 0 1 40 1 polar 0'})
    disk.write_bytes(initial)
    with Guest(image=image,ram=16,disk=disk,wav=wav) as g:
        assert 'TRACK boot polar.nxm album=0' in g.log
        g.cmd('demo harp 0','STAGE first pid=')
        deadline=time.monotonic()+80
        def wait_for(frame):
            while (wav.stat().st_size-44)//4<frame:
                if time.monotonic()>=deadline or g.p.poll() is not None:
                    raise RuntimeError('recording stalled')
                time.sleep(.002)
        for step,action in enumerate(''.join(rows)):
            if step%64==0: print('Perseids, bar',step//16+1,flush=True)
            if action=='.': continue
            wait_for(step*frames_per_step-advance)
            g.key('ret' if action=='+' else action)
        wait_for(length)
        g.cmd('pair',f'sent {notes} / {notes}\n')
        g.cmd('music',r'volume 40  bpm 76  underruns 0\n')
        g.key('q')
        g.expect(f'result = {notes}\n')
        poweroff(g)
    assert disk.read_bytes()==initial
    with wave.open(str(wav)) as f:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(rate,2,2)
        assert f.getnframes()>=length
        pcm=f.readframes(length)
    data=array.array('h',pcm)
    assert len(data)==length*2
    peak=max(map(abs,data))
    assert 500<peak<12400
    assert max(map(abs,data[-rate//4:]))<300
    with wave.open(str(target.with_suffix('.tmp')),'wb') as out:
        out.setparams((2,2,rate,length,'NONE','not compressed'))
        out.writeframes(pcm)
    target.with_suffix('.tmp').replace(target)
    result=dict(track='Perseids',backing='polar',performance=str(score),gestures=notes,
                guest_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),underruns=0,
                rate=rate,bpm=bpm,stereo_frames=length,peak=peak,volume=40,
                wav_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
    Path('build/os/perseids.json').write_text(json.dumps(result,indent=2)+'\n')
    print(target,round(length/rate,3),'seconds, peak',peak,'gestures',notes,flush=True)
