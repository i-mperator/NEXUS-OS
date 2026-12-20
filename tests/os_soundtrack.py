"""Record a complete three-track cycle produced by the QEMU guest."""
import array
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import wave
from guest import Guest
sys.path.insert(0,'tools')
from mkhome import volume

songs=[('orbit',104),('polar',76),('rain',128)]
rate=48000
lengths=[256*(rate*15//bpm) for _,bpm in songs]
with tempfile.TemporaryDirectory() as tmp:
    wav=Path(tmp,'mix.wav')
    disk=Path(tmp,'home.img')
    boot=Path(tmp,'os.img')
    shutil.copyfile('build/os.img',boot)
    image=volume({'desktop.cfg':'NXP2 0 0 1 40 1 orbit 1'})
    disk.write_bytes(image)
    with Guest(image=boot,disk=disk,ram=16,vga='none',wav=wav) as g:
        assert 'TRACK boot orbit.nxm album=1' in g.log
        for key,bpm in songs[1:]+songs[:1]:
            g.expect('TRACK auto '+key+'\n',timeout=84)
            print('automatic transition to',key,flush=True)
            g.cmd('music',f'volume 40  bpm {bpm}  underruns 0\\n')
            g.cmd('music now',f'track {key}.nxm  album on')
        g.cmd('off','POWER OFF')
        g.p.wait(timeout=4)
    assert image==disk.read_bytes()
    target=Path('build/NEXUS-OST.wav')
    stats=dict(guest_sha256=hashlib.sha256(boot.read_bytes()).hexdigest(),
               rate=rate,volume=40,underruns=0,stereo_frames=sum(lengths),tracks=[])
    with wave.open(str(wav)) as f, wave.open(str(target.with_suffix('.tmp')),'wb') as out:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(rate,2,2)
        assert f.getnframes()>=sum(lengths)
        out.setparams((2,2,rate,sum(lengths),'NONE','not compressed'))
        for (key,bpm),n in zip(songs,lengths):
            data=f.readframes(n)
            raw=array.array('h',data)
            assert len(raw)==n*2
            peak=max(map(abs,raw))
            assert 500<peak<31000 and any(raw[::128])
            stats['tracks'].append(dict(name=key,bpm=bpm,frames=n,peak=peak))
            out.writeframesraw(data)
    target.with_suffix('.tmp').replace(target)
    stats['wav_sha256']=hashlib.sha256(target.read_bytes()).hexdigest()
    Path('build/os/soundtrack.json').write_text(json.dumps(stats,indent=2)+'\n')
    print(target,round(sum(lengths)/rate,3),'seconds')
