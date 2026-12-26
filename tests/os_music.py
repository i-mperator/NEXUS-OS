"""Record guest DMA output into QEMU's offline WAV backend only."""
import array
import subprocess
import tempfile
import time
import wave
from pathlib import Path
from guest import Guest

wav=Path('build/os/orbit.wav')
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'song.img'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path,ram=16,wav=wav) as g:
        assert 'AC97 ready' in g.log
        assert 'MUSIC playing bpm=104' in g.log
        g.cmd('music','music on  volume 40')
        g.move(-401,194)
        g.screenshot('build/os/background.png')
        g.key('f8')
        time.sleep(1.38)
        g.screenshot('build/os/music.png')
        g.key('esc')
        g.cmd('build fib.nex 31','HOME commit=2\n')
        g.expect('result = 1346269')
        time.sleep(3.2)
        g.key('f8')
        g.key('spc')
        g.expect('MUSIC stopped')
        g.key('c')
        g.key('ret')
        g.key('equal')
        # QMP acknowledges key injection before the PS/2 queue is drained.
        # Wait for the guest to see the tempo edit before sending the chord.
        for _ in range(10):
            tempo=g.cmd('music',r'music off  volume 40  bpm (\d+)  underruns \d+')
            if tempo[1]=='108':
                break
            time.sleep(.04)
        assert tempo[1]=='108', tempo[0]
        g.key('ctrl+s',hold=90)
        g.expect('HOME commit=3\n')
        g.cmd('cat orbit.nxm','01'+'00'*15)
        g.cmd('off','POWER OFF')
        assert g.p.wait(timeout=4)==0
    with wave.open(str(wav)) as f:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(48000,2,2)
        data=array.array('h',f.readframes(f.getnframes()))
        assert len(data)>4*96000 and max(map(abs,data))<31000
        assert sum(a!=b for a,b in zip(data[::2],data[1::2]))>len(data)//3
        # The opening pair in this score is G3 + G4. Detect both tones
        # independently over 100 ms and reject equally loud off-key signals.
        from math import cos,sin,pi,hypot
        start=next(i for i,s in enumerate(data[::2]) if abs(s)>50)
        def tone(freq):
            step=2*pi*freq/48000
            samples=data[start*2:start*2+9600:2]
            return hypot(*(sum(a*func(i*step) for i,a in enumerate(samples))
                           for func in (cos,sin)))/len(samples)
        assert min(tone(196),tone(392))>4*max(tone(256),tone(343),20)
        print(f'PASS AC97: {len(data)//2} stereo frames from guest DMA, peak {max(map(abs,data))}')
    with Guest(disk=path) as g:
        assert 'MUSIC loaded bpm=108 r3' in g.log
        g.cmd('cat orbit.nxm','01'+'00'*15)
        print('PASS music: background playback, editing, disk persistence without sound card')
