"""Measure QMP key submission to a note becoming observable in the WAV file.

The sink writes in bursts. This is intentionally a file-visible latency
measurement, with no interpolation and no assumptions about host speakers.
"""
import argparse
import array
import hashlib
import json
import math
from pathlib import Path
import platform
from statistics import median
import subprocess
import tempfile
import time
import wave
from guest import Guest
from os_instrument import empty,poweroff,tone
from mkhome import volume

parser=argparse.ArgumentParser()
parser.add_argument('images',nargs='+',type=Path)
parser.add_argument('--trials',type=int,default=5)
parser.add_argument('--output',type=Path,default=Path('build/os/latency.json'))
args=parser.parse_args()
assert args.trials>=1
keys='16482573'
midi=[67,74,76,79,81,83,86,88]
hz=[440*2**((m-69)/12) for m in midi]
rate=48000
block=960
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def read(wav):
    with wave.open(str(wav)) as f:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(rate,2,2)
        return f.readframes(f.getnframes())

def ordinary(image,tmp):
    wav=tmp/'ordinary.wav'
    with Guest(image=image,ram=16,wav=wav) as g:
        time.sleep(3.43)
        g.cmd('music','underruns 0\n')
        poweroff(g)
    n=3*4*rate
    pcm=read(wav)
    assert len(pcm)>=n
    return hashlib.sha256(pcm[:n]).hexdigest()

def measure(image,tmp):
    wav=tmp/'keys.wav'
    disk=tmp/'home.img'
    disk.write_bytes(volume({'orbit.nxm':empty}))
    marks=[]
    with Guest(image=image,ram=16,disk=disk,wav=wav) as g:
        g.cmd('demo harp 0','STAGE first pid=')
        time.sleep(.53)
        for n,key in enumerate(keys):
            size=wav.stat().st_size
            events=[(size,0)]
            start=time.monotonic_ns()
            g.call('send-key',keys=[{'type':'qcode','data':key}],**{'hold-time':30})
            while (time.monotonic_ns()-start)<350000000:
                now=wav.stat().st_size
                if now!=events[-1][0]:
                    events.append((now,(time.monotonic_ns()-start)/1e6))
                time.sleep(.001)
            marks.append(events)
            time.sleep(.21+(n*23%71)/1000)
        g.cmd('pair',f'sent {len(keys)} / {len(keys)}\n')
        misses=int(g.cmd('music',r'underruns (\d+)\n')[1])
        poweroff(g)
    data=array.array('h',read(wav))
    mono=[(a+b)/2 for a,b in zip(data[::2],data[1::2])]
    lags=[]
    attacks=[]
    for key,events in zip(keys,marks):
        # The guest renders each onset at the start of a 20 ms DMA buffer.
        # Locate the first full block with energy at this string's fundamental.
        # A previous string and echoes may still be audible in other bands.
        lo=(events[0][0]-44)//4//block
        hi=(events[-1][0]-44)//4//block
        freq=hz[int(key)-1]
        powers=[tone(mono[i*block:(i+1)*block],freq) for i in range(lo,hi)]
        attack=next((i for i,v in enumerate(powers) if v>340),None)
        assert attack is not None and attack>0 and powers[attack-1]<190,(key,powers)
        at=(lo+attack)*block
        # The first 16 sample frames include the start of the attack ramp.
        visible=next(t for size,t in events if size>=44+(at+16)*4)
        lags.append(round(visible,3))
        attacks.append(round(powers[attack],2))
    sizes=sorted(set(b[0]-a[0] for events in marks for a,b in zip(events,events[1:])))
    return dict(lag_ms=lags,median_ms=round(median(lags),3),attack=attacks,
                write_increments=sizes,underruns=misses)

cpu=next((s.split(':',1)[1].strip() for s in Path('/proc/cpuinfo').read_text().splitlines()
          if s.startswith('model name')),platform.machine())
result=dict(cpu=cpu,platform=platform.platform(),
    qemu=subprocess.check_output(['qemu-system-x86_64','--version'],text=True).splitlines()[0],
    conditions='TCG, max, 16 MiB, 1024x768, AC97 48 kHz, silent 97 BPM score, demo harp 0',
    metric='QMP send-key to first observed WAV size containing first 16 stereo frames of onset; 1 ms polling sleep',
    keys=keys,order=[],variants=[])
with tempfile.TemporaryDirectory() as folder:
    tmp=Path(folder)
    for path in args.images:
        entry=dict(image=path.name,sha256=digest(path),ordinary_pcm_3s=ordinary(path,tmp),trials=[])
        result['variants'].append(entry)
    assert len({v['ordinary_pcm_3s'] for v in result['variants']})==1
    for i in range(args.trials):
        indices=list(range(len(args.images)))
        if i%2: indices.reverse()
        for idx in indices:
            path=args.images[idx]
            entry=result['variants'][idx]
            assert entry['sha256']==digest(path)
            observation=measure(path,tmp)
            print(i+1,path.name,observation['lag_ms'],'underruns',observation['underruns'],flush=True)
            result['order'].append(idx)
            entry['trials'].append(observation)
for v in result['variants']:
    values=sorted(x for r in v['trials'] for x in r['lag_ms'])
    v['median_ms']=round(median(values),3)
    v['p95_ms']=values[math.ceil(.95*len(values))-1]
    v['underruns']=sum(r['underruns'] for r in v['trials'])
    print(v['image'],'n',len(values),'median',v['median_ms'],'p95',v['p95_ms'],'underruns',v['underruns'])
args.output.write_text(json.dumps(result,indent=2)+'\n')
